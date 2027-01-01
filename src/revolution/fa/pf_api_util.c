#include "revolution/fa_system.h"

// Of the C library, for the errors from 0 to 39
int gFaErrorNumbers[40] = {
    0, 22, 22, 2, 16, 90, 28, 8, 17, 8,
    22, 201, 88, 8, 8, 8, 13, 5, 8, 13,
    2, 23, 24, 21, 13, 1, 8, 8, 8, 8,
    12, 22, 22, 8, 2, 8, 8, 27, 9, 46,
};

u32 FaParseMode(const char* mode) {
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
    case 't':
    default:
        return 0;
    case '+':
        if (mode[i] == 0) {
            return openMode | FA_OPEN_UPDATE;
        }
        return 0;
    }
}

int PFAPI_convertError(int err) {
    if (err == 0) {
        return 0;
    } else if (err == -1) {
        return -1;
    } else if (0 < err && err < 160) {
        return gFaErrorNumbers[err];
    } else if (err == FA_ERROR_DRIVER) {
        return 5;
    } else {
        return err;
    }
}

int PFAPI_convertDriverError(int err) {
    if (err == 0) {
        return 0;
    }
    if (err > 0 && (u32)err < 160) {
        return 1;
    }
    return err;
}

int PFAPI_convertReturnValue(int err) {
    if (err == 0) {
        return 0;
    }
    return -1;
}

int PFAPI_convertReturnValue4feof(int err) {
    if (err == 1) {
        return 1;
    }
    if (err != 0) {
        return -1;
    }
    return 0;
}

void* PFAPI_convertReturnValue2NULL(int err, void* result) {
    if (err) {
        return NULL;
    } else {
        return result;
    }
}

int PFAPI_convertReturnValue4unmount(int err) {
    if (err == 0) {
        return 0;
    }
    if (err == 1) {
        return 1;
    }
    return -1;
}
