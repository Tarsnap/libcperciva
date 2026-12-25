#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "util/json.h"

int main() {
    const char *json = "{\"t\\u00EAte\":\"oui\"}";
    const char *key = "tête";
    
    printf("JSON: %s\n", json);
    printf("Key: %s\n", key);
    printf("Key bytes: ");
    for (size_t i = 0; i < strlen(key); i++) {
        printf("%02x ", (unsigned char)key[i]);
    }
    printf("\n");
    
    const uint8_t *result = json_find((const uint8_t *)json, 
                                       (const uint8_t *)json + strlen(json), 
                                       key);
    
    if (result == (const uint8_t *)json + strlen(json)) {
        printf("Result: NOT FOUND\n");
    } else {
        printf("Result: %s\n", result);
    }
    
    return 0;
}
