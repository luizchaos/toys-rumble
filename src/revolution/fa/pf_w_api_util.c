#include "revolution/fa_system.h"

u32 FaParseWideMode(const u16* mode) {
    u32 openMode;
    u32 i;
    if (mode == NULL) {
        return FA_ERROR_PARAM;
    }
    i = 1;
    switch (mode[0]) {
    case 'r':
        openMode = FA_OPEN_READ;
        break;
    case 'w':
        openMode = FA_OPEN_WRITE;
        break;
    case 'a':
        openMode = FA_OPEN_APPEND;
        break;
    default:
        return 0;
    }
    if (mode[1] == 'b') {
        i = 2;
    }
    switch (mode[i++]) {
    case 0:
        return openMode;
    default:
        return 0;
    case '+':
        if (mode[i] == 0) {
            return openMode | FA_OPEN_UPDATE;
        }
        return 0;
    }
}
