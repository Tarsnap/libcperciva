#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>

#include <netinet/in.h>

#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "events.h"
#include "http.h"
#include "sock.h"
#include "warnp.h"

/*
 * The 1xx headers are longer than the final response's headers, so a stale
 * header search position cannot find the end of the final headers.
 */
static const char early_hints[] =
    "HTTP/1.1 103 Early Hints\r\n"
    "X-Pad: 0123456789012345678901234567890123456789"
           "0123456789012345678901234567890123456789\r\n"
    "\r\n"
    "HTTP/1.1 200 OK\r\n"
    "Content-Length: 0\r\n"
    "\r\n";

/* Lowercase field names are legal and must be matched case-insensitively. */
static const char lowercase_length[] =
    "HTTP/1.1 200 OK\r\n"
    "content-length: 5\r\n"
    "\r\n"
    "hello";

static const char * responses[] = { early_hints, lowercase_length };

struct result {
	int done;
	int ok;
};

static int
write_all(int fd, const char * buf, size_t len)
{
	ssize_t written;

	while (len > 0) {
		written = write(fd, buf, len);
		if (written == -1) {
			if (errno == EINTR)
				continue;
			return (-1);
		}
		if (written == 0)
			return (-1);
		buf += written;
		len -= (size_t)written;
	}

	return (0);
}

static int
read_request(int fd)
{
	char buf[4096];
	size_t len = 0;
	ssize_t nread;

	do {
		if (len + 1 >= sizeof(buf))
			return (-1);
		nread = read(fd, &buf[len], sizeof(buf) - len - 1);
		if (nread == -1) {
			if (errno == EINTR)
				continue;
			return (-1);
		}
		if (nread == 0)
			return (-1);
		len += (size_t)nread;
		buf[len] = '\0';
	} while (strstr(buf, "\r\n\r\n") == NULL);

	return (0);
}

static int
server(int ctlfd, int portfd)
{
	struct sockaddr_in sin;
	socklen_t sinlen;
	char port[16];
	char ch;
	int listenfd;
	int fd;
	size_t i;
	ssize_t nread;

	listenfd = socket(AF_INET, SOCK_STREAM, 0);
	if (listenfd == -1)
		goto err0;
	memset(&sin, 0, sizeof(sin));
	sin.sin_family = AF_INET;
	sin.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	sin.sin_port = 0;
	if (bind(listenfd, (const struct sockaddr *)&sin, sizeof(sin)))
		goto err1;
	if (listen(listenfd, 1))
		goto err1;
	sinlen = sizeof(sin);
	if (getsockname(listenfd, (struct sockaddr *)&sin, &sinlen))
		goto err1;
	snprintf(port, sizeof(port), "%u", (unsigned int)ntohs(sin.sin_port));
	if (write_all(portfd, port, strlen(port) + 1))
		goto err1;

	/* Serve the two responses, keeping each connection open. */
	for (i = 0; i < sizeof(responses) / sizeof(responses[0]); i++) {
		fd = accept(listenfd, NULL, NULL);
		if (fd == -1) {
			if (errno == EINTR) {
				i--;
				continue;
			}
			goto err1;
		}
		if (read_request(fd) ||
		    write_all(fd, responses[i], strlen(responses[i]))) {
			close(fd);
			goto err1;
		}
		close(fd);
	}

	/* Wait for the parent to finish both requests. */
	do {
		nread = read(ctlfd, &ch, 1);
	} while ((nread == -1) && (errno == EINTR));

	close(listenfd);
	return (0);

err1:
	close(listenfd);
err0:
	return (-1);
}

static int
got_early(void * cookie, struct http_response * R)
{
	struct result * res = cookie;

	res->done = 1;
	if (R == NULL)
		return (-1);
	if ((R->status != 200) || (R->bodylen != 0) || (R->body != NULL))
		return (-1);
	res->ok = 1;
	return (0);
}

static int
got_lowercase(void * cookie, struct http_response * R)
{
	struct result * res = cookie;
	const char * clen;

	res->done = 1;
	if (R == NULL)
		return (-1);
	if ((R->status != 200) || (R->bodylen != 5) || (R->body == NULL) ||
	    memcmp(R->body, "hello", 5)) {
		free(R->body);
		return (-1);
	}
	clen = http_findheader(R->headers, R->nheaders, "content-length");
	if ((clen == NULL) || strcmp(clen, "5")) {
		free(R->body);
		return (-1);
	}
	res->ok = 1;
	free(R->body);
	return (0);
}

static int
check_findheader(void)
{
	struct http_header headers[2];
	const char * value;

	headers[0].header = "Content-Length";
	headers[0].value = "5";
	headers[1].header = "x-Custom";
	headers[1].value = "yes";

	value = http_findheader(headers, 2, "content-length");
	if ((value == NULL) || strcmp(value, "5"))
		return (-1);
	value = http_findheader(headers, 2, "CONTENT-LENGTH");
	if ((value == NULL) || strcmp(value, "5"))
		return (-1);
	value = http_findheader(headers, 2, "X-CUSTOM");
	if ((value == NULL) || strcmp(value, "yes"))
		return (-1);
	if (http_findheader(headers, 2, "Transfer-Encoding") != NULL)
		return (-1);

	return (0);
}

static int
test_requests(void)
{
	struct sock_addr ** sas = NULL;
	struct http_header headers[1];
	struct http_request request;
	struct result res1;
	struct result res2;
	char target[64];
	char port[16];
	int portfd[2];
	int ctlfd[2];
	pid_t child = -1;
	int status;
	int rc = -1;
	size_t len = 0;
	ssize_t nread;
	int i;

	portfd[0] = portfd[1] = -1;
	ctlfd[0] = ctlfd[1] = -1;
	if (pipe(portfd))
		goto cleanup;
	if (pipe(ctlfd))
		goto cleanup;
	child = fork();
	if (child == -1)
		goto cleanup;
	if (child == 0) {
		close(portfd[0]);
		close(ctlfd[1]);
		if (server(ctlfd[0], portfd[1]))
			_exit(1);
		_exit(0);
	}
	close(portfd[1]);
	portfd[1] = -1;
	close(ctlfd[0]);
	ctlfd[0] = -1;

	/* Read the TCP port chosen by the child. */
	while (memchr(port, '\0', len) == NULL) {
		if (len == sizeof(port))
			goto cleanup;
		nread = read(portfd[0], &port[len], 1);
		if (nread == -1) {
			if (errno == EINTR)
				continue;
			goto cleanup;
		}
		if (nread == 0)
			goto cleanup;
		len += (size_t)nread;
	}
	snprintf(target, sizeof(target), "127.0.0.1:%s", port);

	if ((sas = sock_resolve(target)) == NULL)
		goto cleanup;
	headers[0].header = "Host";
	headers[0].value = "localhost";
	request.method = "GET";
	request.path = "/";
	request.nheaders = 1;
	request.headers = headers;
	request.bodylen = 0;
	request.body = NULL;

	/* A long 1xx response followed by short final headers. */
	res1.done = 0;
	res1.ok = 0;
	if (http_request(sas, &request, 1024, got_early, &res1) == NULL)
		goto cleanup;
	alarm(10);
	if (events_spin(&res1.done) || (res1.ok == 0))
		goto cleanup;

	/* Lowercase Content-Length with a body and a live connection. */
	res2.done = 0;
	res2.ok = 0;
	if (http_request(sas, &request, 1024, got_lowercase, &res2) == NULL)
		goto cleanup;
	if (events_spin(&res2.done) || (res2.ok == 0))
		goto cleanup;

	if (write_all(ctlfd[1], "x", 1))
		goto cleanup;
	if (waitpid(child, &status, 0) != child)
		goto cleanup;
	if (!WIFEXITED(status) || (WEXITSTATUS(status) != 0))
		goto cleanup;
	child = -1;
	rc = 0;

cleanup:
	alarm(0);
	if (child > 0) {
		kill(child, SIGTERM);
		waitpid(child, &status, 0);
	}
	if (sas != NULL)
		sock_addr_freelist(sas);
	for (i = 0; i < 2; i++) {
		if (portfd[i] != -1)
			close(portfd[i]);
		if (ctlfd[i] != -1)
			close(ctlfd[i]);
	}
	return (rc);
}

int
main(int argc, char * argv[])
{

	(void)argc; /* UNUSED */
	(void)argv; /* UNUSED */

	WARNP_INIT;

	if (check_findheader())
		goto err0;
	if (test_requests())
		goto err0;

	printf("SUCCESS\n");
	exit(0);

err0:
	exit(1);
}
