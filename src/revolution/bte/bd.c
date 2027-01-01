#include "revolution/bte_internal.h"

const BD_ADDR bd_addr_null = {0};

void bdcpy(BD_ADDR dst, const BD_ADDR src) {
    int i;
    for (i = BD_ADDR_LEN; i != 0; --i) {
        *dst++ = *src++;
    }
}

int bdcmp(const BD_ADDR a, const BD_ADDR b) {
    int i;
    for (i = BD_ADDR_LEN; i != 0; i--) {
        if (*a++ != *b++) {
            return -1;
        }
    }
    return 0;
}
