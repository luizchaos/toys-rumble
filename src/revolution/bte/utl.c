#include "revolution/bte_internal.h"

void utl_freebuf(void** buffer) {
    if (*buffer != NULL) {
        GKI_freebuf(*buffer);
        *buffer = NULL;
    }
}
