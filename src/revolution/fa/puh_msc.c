#include "revolution/fa_system.h"

// USB disks. Nothing in the game starts the thread that answers these messages.

#define STATE_READY 1

#define ERROR_SYSTEM (-12)

void* gFaUsbHeap;
static int sQueue;
static int sState;

static s32 Send(FaUsbPacket* packet, u32 command);

s32 FaUsbRead(void* unit, u32 sector, u16 count, void* data, u8* sense) {
    FaUsbPacket packet = {0};
    if (sState != STATE_READY) {
        return -3;
    }
    packet.unit = unit;
    packet.sector = sector;
    packet.count = count;
    packet.data = data;
    packet.sense = sense;
    return Send(&packet, FA_USB_COMMAND_READ);
}

s32 FaUsbWrite(void* unit, u32 sector, u16 count, void* data, u8* sense) {
    FaUsbPacket packet = {0};
    if (sState != STATE_READY) {
        return -3;
    }
    packet.unit = unit;
    packet.sector = sector;
    packet.count = count;
    packet.data = data;
    packet.sense = sense;
    return Send(&packet, FA_USB_COMMAND_WRITE);
}

static s32 Send(FaUsbPacket* packet, u32 command) {
    s32 result = 0;
    s32 semaphore;
    FaUsbMessage* message;
    message = (FaUsbMessage*)FaUsbAlloc(gFaUsbHeap, sizeof(FaUsbMessage), 4);
    if (message == NULL) {
        return ERROR_SYSTEM;
    }
    semaphore = FaUsbCreateSemaphore(0, 0);
    if (semaphore <= 0) {
        FaUsbFree(gFaUsbHeap, message);
        return ERROR_SYSTEM;
    }
    message->command = command;
    message->semaphore = semaphore;
    message->result = &result;
    message->packet = *packet;
    if (FaUsbSend(sQueue, message, 0) != 0) {
        FaUsbFree(gFaUsbHeap, message);
        FaUsbDeleteSemaphore(semaphore);
        return ERROR_SYSTEM;
    }
    if (FaUsbWaitSemaphore(semaphore) != 0) {
        FaUsbDeleteSemaphore(semaphore);
        return ERROR_SYSTEM;
    }
    if (FaUsbDeleteSemaphore(semaphore) != 0) {
        return ERROR_SYSTEM;
    }
    return result;
}

s32 FaUsbGetQueue(void) {
    return sQueue;
}
