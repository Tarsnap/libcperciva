#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "json.h"

static struct jsontest {
	const char * json;
	const char * tofind;
	const char * answer;
} tests[] = {
	/* Matches. */
	{ "{\"foo\":\"\"}", "foo", "\"\"}"},
	{ "{\"foo\":\"bar\"}", "foo", "\"bar\"}"},
	{ "{\"fo\\to\":\"bar\"}", "fo\to", "\"bar\"}"},
	{ "{\"fo\\/o\":\"bar\"}", "fo/o", "\"bar\"}"},
	{ "{\"fo\\\"o\":\"bar\"}", "fo\"o", "\"bar\"}"},
	/* Matches later in the object. */
	{ "{\"food\":\"barf\",\"foo\":\"bar\"}", "foo", "\"bar\"}"},
	{ "{\"food\":true,\"foo\":\"bar\"}", "foo", "\"bar\"}"},
	{ "{\"food\":123,\"foo\":\"bar\"}", "foo", "\"bar\"}"},
	{ "{\"food\":+123.456E-7890,\"foo\":\"bar\"}", "foo", "\"bar\"}"},
	{ "{\"food\":[123,234,567,\"bar\",{\"foo\":\"barf\"}],\"foo\":\"bar\"}", "foo", "\"bar\"}"},
	/* Random whitespace. */
	{ " {\"food\"\n:\"barf\",\"foo\": \t\"bar\" }", "foo", "\"bar\" }"},
	{ "{\"food\":{\"barf\":\"baz\", \"barg\":\"bay\"},\"foo\":\"bar\"}", "foo", "\"bar\"}"},
	{ "{\"food\":[1 , 2 , 3],\"foo\":\"bar\"}", "foo", "\"bar\"}"},
	/* Non-matches. */
	{ "{\"foo\":\"bar\"}", "fo", ""},
	{ "{\"foo\":\"bar\"}", "foo2", ""},
	/* Non-match because JSON is invalid. */
	{ "{\"bar\":{foo\":\"bar\"},\"foo\":\"baz\"}", "foo", ""},
	/* Non-match because of truncated nested object. */
	{ "{\"bar\":{\"foo\":\"bar\",", "foo", ""},
	/* Non-7-bit-clean. */
	{ "{\"tête\":\"oui\"}", "tête", "\"oui\"}"},
	{ "{\"t\u00EAte\":\"oui\"}", "t\u00EAte", "\"oui\"}"},
};

static int
test_depth(void)
{
	static const char suffix[] = ",\"foo\":\"bar\"}";
	const size_t nested = 100;
	const size_t excessive = 10000;
	char * buf;
	const uint8_t * found;

	/* A moderately nested value must still be skipped correctly. */
	if ((buf = malloc(5 + 2 * nested + sizeof(suffix))) == NULL)
		goto err0;
	memcpy(buf, "{\"a\":", 5);
	memset(buf + 5, '[', nested);
	memset(buf + 5 + nested, ']', nested);
	memcpy(buf + 5 + 2 * nested, suffix, sizeof(suffix));
	found = json_find((const uint8_t *)buf,
	    (const uint8_t *)buf + strlen(buf), "foo");
	if (strcmp((const char *)found, "\"bar\"}")) {
		printf("Moderately nested value not found: %s\n", found);
		free(buf);
		goto err0;
	}
	free(buf);

	/* Excessively nested input must return end without crashing. */
	if ((buf = malloc(5 + excessive)) == NULL)
		goto err0;
	memcpy(buf, "{\"a\":", 5);
	memset(buf + 5, '[', excessive);
	found = json_find((const uint8_t *)buf,
	    (const uint8_t *)buf + 5 + excessive, "zzz");
	if (found != (const uint8_t *)buf + 5 + excessive) {
		printf("Excessively nested value did not return end\n");
		free(buf);
		goto err0;
	}
	free(buf);

	return (0);

err0:
	return (-1);
}

int
main(int argc, char * argv[])
{
	size_t i;
	const uint8_t * found;

	(void)argc; /* UNUSED */
	(void)argv; /* UNUSED */

	/* Iterate through the tests. */
	for (i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
		found = json_find((const uint8_t *)tests[i].json,
		    (const uint8_t *)tests[i].json + strlen(tests[i].json),
		    tests[i].tofind);
		if (strcmp((const char *)found, tests[i].answer)) {
			printf("Searching for key \"%s\" in object:\n%s\n"
			    "Found: %s\nExpected: %s\n",
			    tests[i].tofind, tests[i].json,
			    found, tests[i].answer);
			printf("FAILURE\n");
			goto err0;
		}
	}

	/* Check nesting limits. */
	if (test_depth())
		goto err0;

	/* Everything went fine. */
	printf("SUCCESS\n");

	/* Success! */
	exit(0);

err0:
	/* Failure! */
	exit(1);
}
