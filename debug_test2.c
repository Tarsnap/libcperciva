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

int main() {
    const uint8_t *buf = (const uint8_t *)"00EA";
    int cp = parse_hex4(buf);
    printf("Code point: 0x%04X\n", cp);
    
    uint8_t utf8buf[4];
    int utf8len = encode_utf8(cp, utf8buf);
    printf("UTF-8 length: %d\n", utf8len);
    printf("UTF-8 bytes: ");
    for (int i = 0; i < utf8len; i++) {
        printf("%02x ", utf8buf[i]);
    }
    printf("\n");
    
    const char *key = "tête";
    printf("Key bytes at position 1: ");
    for (int i = 0; i < 2; i++) {
        printf("%02x ", (unsigned char)key[1+i]);
    }
    printf("\n");
    
    printf("Match: %d\n", utf8buf[0] == (uint8_t)key[1] && utf8buf[1] == (uint8_t)key[2]);
    
    return 0;
}
