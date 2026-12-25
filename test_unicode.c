#include <stdio.h>
#include <string.h>

int main() {
    const char *s1 = "t\u00EAte";
    const char *s2 = "tête";
    
    printf("s1 length: %zu\n", strlen(s1));
    printf("s2 length: %zu\n", strlen(s2));
    printf("s1 bytes: ");
    for (size_t i = 0; i < strlen(s1); i++) {
        printf("%02x ", (unsigned char)s1[i]);
    }
    printf("\n");
    printf("s2 bytes: ");
    for (size_t i = 0; i < strlen(s2); i++) {
        printf("%02x ", (unsigned char)s2[i]);
    }
    printf("\n");
    printf("Equal: %d\n", strcmp(s1, s2) == 0);
    
    return 0;
}
