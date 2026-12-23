#include "revolution/es.h"
#include "revolution/ios.h"

// Calls to the title manager of IOS. Arguments go through an aligned buffer on the stack: one 32-byte slot for each
// value, and the vectors at the end.

#define ES_LAUNCH_TITLE 8
#define ES_OPEN_CONTENT_FILE 9
#define ES_READ_CONTENT_FILE 10
#define ES_CLOSE_CONTENT_FILE 11
#define ES_GET_TICKET_VIEW_COUNT 18
#define ES_GET_TICKET_VIEWS 19
#define ES_GET_TMD_VIEW_SIZE 20
#define ES_GET_TMD_VIEW 21
#define ES_GET_CONSUMPTION 22
#define ES_DI_GET_TICKET_VIEW 27
#define ES_GET_DATA_DIR 29
#define ES_GET_TITLE_ID 32
#define ES_SEEK_CONTENT_FILE 35
#define ES_DI_GET_TMD_SIZE 57
#define ES_DI_GET_TMD 58

#define DATA_DIR_LENGTH 30

#define BUFFER_SIZE 256
#define MAX_VECTORS 6

#define SLOT(type, index) ((type*)(buf + (index)*32))
#define VECTORS ((IOSIoVector*)(buf + BUFFER_SIZE - MAX_VECTORS * sizeof(IOSIoVector)))
#define IS_UNALIGNED(ptr) ((u32)(ptr)&31)

static IOSFd __esFd = -1;

s32 ESP_InitLib(void) {
    s32 result = ES_ERR_OK;

    if (__esFd < 0) {
        __esFd = IOS_Open("/dev/es", IOS_OPEN_NONE);
        if (__esFd < 0) {
            result = __esFd;
        }
    }
    return result;
}

s32 ESP_CloseLib(void) {
    s32 result = ES_ERR_OK;

    if (__esFd >= 0) {
        result = IOS_Close(__esFd);
        if (result == IOS_ERROR_OK) {
            __esFd = -1;
        }
    }
    return result;
}

s32 ESP_LaunchTitle(u64 titleId, ESTicketView* view) {
    s32 result = ES_ERR_OK;
    u8 buf[BUFFER_SIZE] __attribute__((aligned(32)));
    IOSIoVector* vectors = VECTORS;
    u64* id = SLOT(u64, 0);

    if (__esFd < 0) {
        return ES_ERR_INVALID;
    }
    if (IS_UNALIGNED(view)) {
        return ES_ERR_INVALID;
    }

    *id = titleId;
    vectors[0].base = id;
    vectors[0].length = sizeof(*id);
    vectors[1].base = view;
    vectors[1].length = sizeof(ESTicketView);
    result = IOS_IoctlvReboot(__esFd, ES_LAUNCH_TITLE, 2, 0, vectors);
    __esFd = -1;
    return result;
}

s32 ESP_OpenContentFile(u32 index) {
    u8 buf[BUFFER_SIZE] __attribute__((aligned(32)));
    IOSIoVector* vectors = VECTORS;
    u32* indexArg = SLOT(u32, 0);

    if (__esFd < 0) {
        return ES_ERR_INVALID;
    }

    *indexArg = index;
    vectors[0].base = indexArg;
    vectors[0].length = sizeof(*indexArg);
    return IOS_Ioctlv(__esFd, ES_OPEN_CONTENT_FILE, 1, 0, vectors);
}

s32 ESP_ReadContentFile(s32 fd, void* dst, u32 size) {
    u8 buf[BUFFER_SIZE] __attribute__((aligned(32)));
    IOSIoVector* vectors = VECTORS;
    s32* fdArg = SLOT(s32, 0);

    if (__esFd < 0 || fd < 0 || dst == NULL || size == 0) {
        return ES_ERR_INVALID;
    }
    if (IS_UNALIGNED(dst)) {
        return ES_ERR_INVALID;
    }

    *fdArg = fd;
    vectors[0].base = fdArg;
    vectors[0].length = sizeof(*fdArg);
    vectors[1].base = dst;
    vectors[1].length = size;
    return IOS_Ioctlv(__esFd, ES_READ_CONTENT_FILE, 1, 1, vectors);
}

s32 ESP_SeekContentFile(s32 fd, s32 offset, u32 whence) {
    u8 buf[BUFFER_SIZE] __attribute__((aligned(32)));
    IOSIoVector* vectors = VECTORS;
    s32* fdArg = SLOT(s32, 0);
    s32* offsetArg = SLOT(s32, 1);
    u32* whenceArg = SLOT(u32, 2);

    if (__esFd < 0) {
        return ES_ERR_INVALID;
    }

    *fdArg = fd;
    *offsetArg = offset;
    *whenceArg = whence;
    vectors[0].base = fdArg;
    vectors[0].length = sizeof(*fdArg);
    vectors[1].base = offsetArg;
    vectors[1].length = sizeof(*offsetArg);
    vectors[2].base = whenceArg;
    vectors[2].length = sizeof(*whenceArg);
    return IOS_Ioctlv(__esFd, ES_SEEK_CONTENT_FILE, 3, 0, vectors);
}

s32 ESP_CloseContentFile(s32 fd) {
    u8 buf[BUFFER_SIZE] __attribute__((aligned(32)));
    IOSIoVector* vectors = VECTORS;
    s32* fdArg = SLOT(s32, 0);

    if (__esFd < 0 || fd < 0) {
        return ES_ERR_INVALID;
    }

    *fdArg = fd;
    vectors[0].base = fdArg;
    vectors[0].length = sizeof(*fdArg);
    return IOS_Ioctlv(__esFd, ES_CLOSE_CONTENT_FILE, 1, 0, vectors);
}

// Without `views`, only gets how many there are.
s32 ESP_GetTicketViews(u64 titleId, ESTicketView* views, u32* count) {
    s32 result = ES_ERR_OK;
    u8 buf[BUFFER_SIZE] __attribute__((aligned(32)));
    IOSIoVector* vectors = VECTORS;
    u64* id = SLOT(u64, 0);
    u32* countArg = SLOT(u32, 1);

    if (__esFd < 0 || count == NULL) {
        result = ES_ERR_INVALID;
        goto out;
    }
    if (IS_UNALIGNED(views)) {
        result = ES_ERR_INVALID;
        goto out;
    }

    *id = titleId;
    if (views == NULL) {
        vectors[0].base = id;
        vectors[0].length = sizeof(*id);
        vectors[1].base = countArg;
        vectors[1].length = sizeof(*countArg);
        result = IOS_Ioctlv(__esFd, ES_GET_TICKET_VIEW_COUNT, 1, 1, vectors);
        if (result == ES_ERR_OK) {
            *count = *countArg;
        }
    } else {
        if (*count == 0) {
            result = ES_ERR_INVALID;
            goto out;
        }
        *countArg = *count;
        vectors[0].base = id;
        vectors[0].length = sizeof(*id);
        vectors[1].base = countArg;
        vectors[1].length = sizeof(*countArg);
        vectors[2].base = views;
        vectors[2].length = sizeof(ESTicketView) * *count;
        result = IOS_Ioctlv(__esFd, ES_GET_TICKET_VIEWS, 2, 1, vectors);
    }

out:
    return result;
}

s32 ESP_DiGetTicketView(const void* ticket, ESTicketView* view) {
    s32 result = ES_ERR_OK;
    u8 buf[BUFFER_SIZE] __attribute__((aligned(32)));
    IOSIoVector* vectors = VECTORS;

    if (__esFd < 0 || view == NULL) {
        result = ES_ERR_INVALID;
        goto out;
    }
    if (IS_UNALIGNED(ticket) || IS_UNALIGNED(view)) {
        result = ES_ERR_INVALID;
        goto out;
    }

    vectors[0].base = (void*)ticket;
    if (ticket == NULL) {
        vectors[0].length = 0;
    } else {
        vectors[0].length = sizeof(ESTicket);
    }
    vectors[1].base = view;
    vectors[1].length = sizeof(ESTicketView);
    result = IOS_Ioctlv(__esFd, ES_DI_GET_TICKET_VIEW, 1, 1, vectors);

out:
    return result;
}

// Without `tmd`, only gets its size.
s32 ESP_DiGetTmd(ESTitleMeta* tmd, u32* size) {
    s32 result = ES_ERR_OK;
    u8 buf[BUFFER_SIZE] __attribute__((aligned(32)));
    IOSIoVector* vectors = VECTORS;
    u32* sizeArg = SLOT(u32, 0);

    if (__esFd < 0 || size == NULL) {
        result = ES_ERR_INVALID;
        goto out;
    }
    if (IS_UNALIGNED(tmd)) {
        result = ES_ERR_INVALID;
        goto out;
    }

    if (tmd == NULL) {
        vectors[0].base = sizeArg;
        vectors[0].length = sizeof(*sizeArg);
        result = IOS_Ioctlv(__esFd, ES_DI_GET_TMD_SIZE, 0, 1, vectors);
        if (result == ES_ERR_OK) {
            *size = *sizeArg;
        }
    } else {
        if (*size == 0) {
            result = ES_ERR_INVALID;
            goto out;
        }
        *sizeArg = *size;
        vectors[0].base = sizeArg;
        vectors[0].length = sizeof(*sizeArg);
        vectors[1].base = tmd;
        vectors[1].length = *size;
        result = IOS_Ioctlv(__esFd, ES_DI_GET_TMD, 1, 1, vectors);
    }

out:
    return result;
}

// Without `view`, only gets its size.
s32 ESP_GetTmdView(u64 titleId, ESTmdView* view, u32* size) {
    s32 result = ES_ERR_OK;
    u8 buf[BUFFER_SIZE] __attribute__((aligned(32)));
    IOSIoVector* vectors = VECTORS;
    u64* id = SLOT(u64, 0);
    u32* sizeArg = SLOT(u32, 1);

    if (__esFd < 0 || size == NULL) {
        result = ES_ERR_INVALID;
        goto out;
    }
    if (IS_UNALIGNED(view)) {
        result = ES_ERR_INVALID;
        goto out;
    }

    *id = titleId;
    if (view == NULL) {
        vectors[0].base = id;
        vectors[0].length = sizeof(*id);
        vectors[1].base = sizeArg;
        vectors[1].length = sizeof(*sizeArg);
        result = IOS_Ioctlv(__esFd, ES_GET_TMD_VIEW_SIZE, 1, 1, vectors);
        if (result == ES_ERR_OK) {
            *size = *sizeArg;
        }
    } else {
        if (*size == 0) {
            result = ES_ERR_INVALID;
            goto out;
        }
        *sizeArg = *size;
        vectors[0].base = id;
        vectors[0].length = sizeof(*id);
        vectors[1].base = sizeArg;
        vectors[1].length = sizeof(*sizeArg);
        vectors[2].base = view;
        vectors[2].length = *size;
        result = IOS_Ioctlv(__esFd, ES_GET_TMD_VIEW, 2, 1, vectors);
    }

out:
    return result;
}

s32 ESP_GetDataDir(u64 titleId, char* path) {
    s32 result = ES_ERR_OK;
    u8 buf[BUFFER_SIZE] __attribute__((aligned(32)));
    IOSIoVector* vectors = VECTORS;
    u64* id = SLOT(u64, 0);

    if (__esFd < 0 || path == NULL) {
        result = ES_ERR_INVALID;
        goto out;
    }
    if (IS_UNALIGNED(path)) {
        result = ES_ERR_INVALID;
        goto out;
    }

    *id = titleId;
    vectors[0].base = id;
    vectors[0].length = sizeof(*id);
    vectors[1].base = path;
    vectors[1].length = DATA_DIR_LENGTH;
    result = IOS_Ioctlv(__esFd, ES_GET_DATA_DIR, 1, 1, vectors);

out:
    return result;
}

s32 ESP_GetTitleId(u64* titleId) {
    s32 result = ES_ERR_OK;
    u8 buf[BUFFER_SIZE] __attribute__((aligned(32)));
    IOSIoVector* vectors = VECTORS;

    if (__esFd < 0 || titleId == NULL) {
        result = ES_ERR_INVALID;
        goto out;
    }

    vectors[0].base = buf;
    vectors[0].length = sizeof(*titleId);
    result = IOS_Ioctlv(__esFd, ES_GET_TITLE_ID, 0, 1, vectors);
    if (result == ES_ERR_OK) {
        *titleId = *SLOT(u64, 0);
    }

out:
    return result;
}

s32 ESP_GetConsumption(u64 ticketId, ESLimit* consumption, u32* count) {
    s32 result = ES_ERR_OK;
    u8 buf[BUFFER_SIZE] __attribute__((aligned(32)));
    IOSIoVector* vectors = VECTORS;
    u64* id = SLOT(u64, 0);
    u32* countArg = SLOT(u32, 1);

    if (__esFd < 0) {
        result = ES_ERR_INVALID;
        goto out;
    }
    if (IS_UNALIGNED(consumption)) {
        result = ES_ERR_INVALID;
        goto out;
    }

    *id = ticketId;
    vectors[0].base = id;
    vectors[0].length = sizeof(*id);
    if (consumption == NULL) {
        vectors[1].base = NULL;
        vectors[1].length = 0;
    } else {
        vectors[1].base = consumption;
        vectors[1].length = sizeof(ESLimit) * *count;
        *countArg = *count;
    }
    vectors[2].base = countArg;
    vectors[2].length = sizeof(*countArg);
    result = IOS_Ioctlv(__esFd, ES_GET_CONSUMPTION, 1, 2, vectors);
    *count = *countArg;

out:
    return result;
}
