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
	/* Unicode escapes in member names (issue #591). */
	{ "{\"\\u0049tem\":{\"x\":1}}", "Item", "{\"x\":1}}"},
	{ "{\"\\u0078\":1}", "x", "1}"},
	{ "{\"\\u0022\":1}", "\"", "1}"},
	{ "{\"t\\u00EAte\":\"oui\"}", "tête", "\"oui\"}"},
	/* Surrogate pairs for characters above U+FFFF. */
	{ "{\"\\uD83D\\uDE00\":\"emoji\"}", "\xF0\x9F\x98\x80", "\"emoji\"}"},
};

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

	/* Everything went fine. */
	printf("SUCCESS\n");

	/* Success! */
	exit(0);

err0:
	/* Failure! */
	exit(1);
}
