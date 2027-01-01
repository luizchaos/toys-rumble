#include "trk.h"

u8* gTRKInputPendingPtr;

// When the read fails it releases the buffer 0, and not the one that it took
int TRKReceivePacket() {
    u8 data[TRK_BUFFER_SIZE];
    u8 start[sizeof(TRKPacket)];
    int index;
    TRKBuffer* buffer;
    int result;
    if (TRKPoll() <= 0) {
        return -1;
    }
    result = TRKGetFreeBuffer(&index, &buffer);
    TRKSetPosition(buffer, 0);
    if (TRKRead(start, sizeof(start)) == 0) {
        int dataSize;
        TRKAppendArray8(buffer, start, sizeof(start));
        dataSize = ((u32*)start)[0] - sizeof(TRKPacket);
        result = index;
        if (dataSize > 0) {
            if (TRKRead(data, ((u32*)start)[0] - sizeof(TRKPacket)) == 0) {
                TRKAppendArray8(buffer, data, ((u32*)start)[0]);
            } else {
                TRKReleaseBuffer(result);
                result = -1;
            }
        }
    } else {
        TRKReleaseBuffer(result);
        result = -1;
    }
    return result;
}

void TRKGetInput(void) {
    int index = TRKReceivePacket();
    if (index != -1) {
        TRKPostPacket(index);
    }
}

void TRKPostPacket(int bufferIndex) {
    TRKEvent event;
    TRKConstructEvent(&event, TRK_EVENT_PACKET);
    event.bufferIndex = bufferIndex;
    TRKPostEvent(&event);
}

int TRKInitializeSerialHandler() {
    return TRK_OK;
}

int TRKTerminateSerialHandler(void) {
    return TRK_OK;
}
