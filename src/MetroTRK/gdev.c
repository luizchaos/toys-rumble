#include "revolution/ndev.h"
#include "trk_util.h"

#define BUFFER_SIZE 0x500

#define ERROR_CLOSED (-10001)
#define ERROR_OPEN (-10005)
#define ERROR_READ (-10009)

static TRKRing sRing;
static u8 sRingMemory[BUFFER_SIZE] = {0};
static BOOL sIsOpen;

int gdev_cc_initialize(void* input, TRKInterruptCallback callback) {
    NdevInit(input, callback);
    TRKRingInit(&sRing, sRingMemory, BUFFER_SIZE);
    return 0;
}

int gdev_cc_shutdown(void) {
    return 0;
}

int gdev_cc_open(void) {
    if (sIsOpen != 0) {
        return ERROR_OPEN;
    }
    sIsOpen = TRUE;
    return 0;
}

int gdev_cc_close(void) {
    return 0;
}

int gdev_cc_read(u8* data, int size) {
    u8 buffer[BUFFER_SIZE];
    u32 result = 0;
    s32 wantedSize;
    u32 inputSize;
    if (!sIsOpen) {
        return ERROR_CLOSED;
    }
    wantedSize = size;
    while (TRKRingGetSize(&sRing) < wantedSize) {
        result = 0;
        inputSize = NdevQuery();
        if (inputSize != 0) {
            result = NdevRead(buffer, wantedSize);
            if (result == 0) {
                TRKRingWrite(&sRing, buffer, inputSize);
            }
        }
    }
    if (result == 0) {
        TRKRingRead(&sRing, data, wantedSize);
    }
    return result;
}

int gdev_cc_write(const u8* data, int size) {
    int writtenSize;
    int leftSize;
    u32 address;
    address = (u32)data;
    leftSize = size;
    if (sIsOpen == FALSE) {
        return ERROR_CLOSED;
    }
    while (leftSize > 0) {
        writtenSize = NdevWrite((const void*)address, leftSize);
        if (writtenSize == 0) {
            break;
        }
        address += writtenSize;
        leftSize -= writtenSize;
    }
    return 0;
}

int gdev_cc_pre_continue(void) {
    NdevClose();
    return 0;
}

int gdev_cc_post_stop(void) {
    NdevOpen();
    return 0;
}

int gdev_cc_peek(void) {
    int size;
    u8 buffer[BUFFER_SIZE];
    size = NdevQuery();
    if (size <= 0) {
        return 0;
    }
    if ((int)NdevRead(buffer, size) == 0) {
        TRKRingWrite(&sRing, buffer, size);
    } else {
        return ERROR_READ;
    }
    return size;
}

int gdev_cc_initinterrupts(void) {
    NdevInitInterrupts();
    return 0;
}
