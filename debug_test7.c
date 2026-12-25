#include <stdio.h>
#include <string.h>
#include <stdint.h>

/* Parse a single hex digit, returning 0-15 or -1 on error. */
static int
hexdigit(uint8_t ch)
{

	if (ch >= '0' && ch <= '9')
		return (ch - '0');
	if (ch >= 'a' && ch <= 'f')
		return (10 + ch - 'a');
	if (ch >= 'A' && ch <= 'F')
		return (10 + ch - 'A');
	return (-1);
}

/* Parse 4 hex digits from buf, returning the code point or -1 on error. */
static int
parse_hex4(const uint8_t * buf)
{
	int i, val, digit;

	val = 0;
	for (i = 0; i < 4; i++) {
		digit = hexdigit(buf[i]);
		if (digit < 0)
			return (-1);
		val = (val << 4) | digit;
	}
	return (val);
}

/*
 * Encode a Unicode code point as UTF-8 into outbuf.
 * Returns the number of bytes written (1-4), or 0 on error.
 */
static int
encode_utf8(uint32_t cp, uint8_t * outbuf)
{

	if (cp <= 0x7F) {
		outbuf[0] = (uint8_t)cp;
		return (1);
	}
	if (cp <= 0x7FF) {
		outbuf[0] = 0xC0 | (uint8_t)(cp >> 6);
		outbuf[1] = 0x80 | (uint8_t)(cp & 0x3F);
		return (2);
	}
	if (cp <= 0xFFFF) {
		outbuf[0] = 0xE0 | (uint8_t)(cp >> 12);
		outbuf[1] = 0x80 | (uint8_t)((cp >> 6) & 0x3F);
		outbuf[2] = 0x80 | (uint8_t)(cp & 0x3F);
		return (3);
	}
	if (cp <= 0x10FFFF) {
		outbuf[0] = 0xF0 | (uint8_t)(cp >> 18);
		outbuf[1] = 0x80 | (uint8_t)((cp >> 12) & 0x3F);
		outbuf[2] = 0x80 | (uint8_t)((cp >> 6) & 0x3F);
		outbuf[3] = 0x80 | (uint8_t)(cp & 0x3F);
		return (4);
	}
	return (0);
}

/* Advance to the end of the string.  Check if it matches. */
static const uint8_t *
match_str(const uint8_t * buf, const uint8_t * end, const char * s,
    int * foundit)
{
	char ch;
	int cp, low;
	uint8_t utf8buf[4];
	int utf8len, i;

	/* The string matches... unless we notice that it doesn't match. */
	*foundit = 1;

	/* Scan through the string recording if it ever doesn't match. */
	do {
		if (buf == end)
			return (end);
		ch = (char)(*buf++);

		/* Have we hit the end of the string? */
		if (ch == '"') {
			printf("DEBUG: Hit closing quote, s[0]=%02x\n", (unsigned char)s[0]);
			if (s[0] != '\0')
				*foundit = 0;
			return (buf);
		}

		/* Escape character? */
		if (ch == '\\') {
			if (buf == end)
				return (end);
			switch (*buf++) {
			case '"':
				ch = '"';
				break;
			case '\\':
				ch = '\\';
				break;
			case '/':
				ch = '/';
				break;
			case 'b':
				ch = 0x08;
				break;
			case 'f':
				ch = 0x0C;
				break;
			case 'n':
				ch = 0x0A;
				break;
			case 'r':
				ch = 0x0D;
				break;
			case 't':
				ch = 0x09;
				break;
			case 'u':
				if (end - buf < 4)
					return (end);
				/* Parse the 4 hex digits. */
				cp = parse_hex4(buf);
				buf += 4;
				if (cp < 0) {
					*foundit = 0;
					return (end);
				}
				/* Handle surrogate pairs. */
				if (cp >= 0xD800 && cp <= 0xDBFF) {
					/* High surrogate, expect low surrogate. */
					if (end - buf < 6)
						return (end);
					if (buf[0] != '\\' || buf[1] != 'u')
						return (end);
					buf += 2;
					low = parse_hex4(buf);
					buf += 4;
					if (low < 0 || low < 0xDC00 || low > 0xDFFF)
						return (end);
					/* Combine into a code point. */
					cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
				} else if (cp >= 0xDC00 && cp <= 0xDFFF) {
					/* Lone low surrogate is invalid. */
					return (end);
				}
				/* Encode as UTF-8 and compare. */
				utf8len = encode_utf8((uint32_t)cp, utf8buf);
				if (utf8len == 0)
					return (end);
				printf("DEBUG: \\u%04X -> UTF-8: ", cp);
				for (i = 0; i < utf8len; i++) {
					printf("%02x ", utf8buf[i]);
				}
				printf("\n");
				printf("DEBUG: s bytes: ");
				for (i = 0; i < utf8len; i++) {
					printf("%02x ", (unsigned char)s[i]);
				}
				printf("\n");
				for (i = 0; i < utf8len; i++) {
					if (utf8buf[i] != (uint8_t)s[i])
						*foundit = 0;
					if (*s)
						s++;
				}
				continue;
			default:
				/* Invalid JSON. */
				*foundit = 0;
				return (end);
			}
		}

		/* Did this character match? */
		printf("DEBUG: ch=%02x s[0]=%02x\n", (unsigned char)ch, (unsigned char)s[0]);
		if (ch != s[0])
			*foundit = 0;

		/* Advance in the target if we haven't hit the end. */
		if (*s)
			s++;
	} while (1);

	/* NOTREACHED */
}

int main() {
    const char *json = "\"t\\u00EAte\"";
    const char *key = "tête";
    int foundit;
    
    printf("JSON string: %s\n", json);
    printf("Key: %s\n", key);
    printf("Key length: %zu\n", strlen(key));
    
    const uint8_t *result = match_str((const uint8_t *)json + 1, 
                                       (const uint8_t *)json + strlen(json), 
                                       key, &foundit);
    
    printf("foundit: %d\n", foundit);
    
    return 0;
}
