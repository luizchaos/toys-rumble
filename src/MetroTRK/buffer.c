#include "trk.h"

void OSReport(const char* text);

TRKBuffer gTRKMsgBufs[TRK_BUFFER_COUNT];

void TRKSetUsed(TRKBuffer* buffer, BOOL isUsed) {
    buffer->isUsed = isUsed;
}

int TRKInitializeMessageBuffers(void) {
    int i;
    for (i = 0; i < TRK_BUFFER_COUNT; i++) {
        TRKSetUsed(&gTRKMsgBufs[i], FALSE);
    }
    return TRK_OK;
}

int TRKGetFreeBuffer(int* index, TRKBuffer** buffer) {
    int error = TRK_ERROR_NO_BUFFER;
    int i;
    TRKBuffer* candidate;
    *buffer = NULL;
    for (i = 0; i < TRK_BUFFER_COUNT; i++) {
        candidate = TRKGetBuffer(i);
        if (!candidate->isUsed) {
            TRKResetBuffer(candidate, TRUE);
            TRKSetUsed(candidate, TRUE);
            error = TRK_OK;
            *buffer = candidate;
            *index = i;
            i = TRK_BUFFER_COUNT;
        }
    }
    if (error == TRK_ERROR_NO_BUFFER) {
        OSReport("MetroTRK - ERROR : No buffer available\n");
    }
    return error;
}

void* TRKGetBuffer(int index) {
    TRKBuffer* buffer = NULL;
    if (index >= 0 && index < TRK_BUFFER_COUNT) {
        buffer = &gTRKMsgBufs[index];
    }
    return buffer;
}

void TRKReleaseBuffer(int index) {
    TRKBuffer* buffer;
    if (index != -1 && index >= 0 && index < TRK_BUFFER_COUNT) {
        buffer = &gTRKMsgBufs[index];
        TRKSetUsed(buffer, FALSE);
    }
}

void TRKResetBuffer(TRKBuffer* buffer, BOOL keepsData) {
    buffer->size = 0;
    buffer->position = 0;
    if (!keepsData) {
        TRKFillMemory(buffer->data, 0, TRK_BUFFER_SIZE);
    }
}

int TRKSetPosition(TRKBuffer* buffer, u32 position) {
    int error = TRK_OK;
    if (position > TRK_BUFFER_SIZE) {
        error = TRK_ERROR_BUFFER_FULL;
    } else {
        buffer->position = position;
        if (position > buffer->size) {
            buffer->size = position;
        }
    }
    return error;
}

int TRKAppend(TRKBuffer* buffer, const void* data, u32 size) {
    int error = TRK_OK;
    u32 leftSize;
    if (size == 0) {
        return TRK_OK;
    }
    leftSize = TRK_BUFFER_SIZE - buffer->position;
    if (leftSize < size) {
        error = TRK_ERROR_BUFFER_FULL;
        size = leftSize;
    }
    if (size == 1) {
        buffer->data[buffer->position] = ((u8*)data)[0];
    } else {
        TRKCopyMemory(buffer->data + buffer->position, data, size);
    }
    buffer->position += size;
    buffer->size = buffer->position;
    return error;
}

int TRKTake(TRKBuffer* buffer, void* data, u32 size) {
    int error = TRK_OK;
    unsigned int leftSize;
    if (size == 0) {
        return TRK_OK;
    }
    leftSize = buffer->size - buffer->position;
    if (size > leftSize) {
        error = TRK_ERROR_BUFFER_END;
        size = leftSize;
    }
    TRKCopyMemory(data, buffer->data + buffer->position, size);
    buffer->position += size;
    return error;
}

int TRKAppend8(TRKBuffer* buffer, const u8 value) {
    if (buffer->position >= TRK_BUFFER_SIZE) {
        return TRK_ERROR_BUFFER_FULL;
    }
    buffer->data[buffer->position++] = value;
    buffer->size++;
    return TRK_OK;
}

int TRKAppend32(TRKBuffer* buffer, const u32 value) {
    u8* bigEndian;
    u8* bytes;
    u8 swapped[sizeof(value)];
    if (gTRKBigEndian) {
        bigEndian = (u8*)&value;
    } else {
        bytes = (u8*)&value;
        bigEndian = swapped;
        bigEndian[0] = bytes[3];
        bigEndian[1] = bytes[2];
        bigEndian[2] = bytes[1];
        bigEndian[3] = bytes[0];
    }
    return TRKAppend(buffer, (const void*)bigEndian, sizeof(value));
}

int TRKAppend64(TRKBuffer* buffer, const u64 value) {
    u8* bigEndian;
    u8* bytes;
    u8 swapped[sizeof(value)];
    if (gTRKBigEndian) {
        bigEndian = (u8*)&value;
    } else {
        bytes = (u8*)&value;
        bigEndian = swapped;
        bigEndian[0] = bytes[7];
        bigEndian[1] = bytes[6];
        bigEndian[2] = bytes[5];
        bigEndian[3] = bytes[4];
        bigEndian[4] = bytes[3];
        bigEndian[5] = bytes[2];
        bigEndian[6] = bytes[1];
        bigEndian[7] = bytes[0];
    }
    return TRKAppend(buffer, (const void*)bigEndian, sizeof(value));
}

int TRKAppendArray8(TRKBuffer* buffer, const u8* values, int count) {
    int error;
    int i;
    for (i = 0, error = TRK_OK; error == TRK_OK && i < count; i++) {
        error = TRKAppend8(buffer, values[i]);
    }
    return error;
}

int TRKAppendArray32(TRKBuffer* buffer, const u32* values, int count) {
    int error;
    int i;
    for (i = 0, error = TRK_OK; error == TRK_OK && i < count; i++) {
        error = TRKAppend32(buffer, values[i]);
    }
    return error;
}

int TRKTake8(TRKBuffer* buffer, u8* value) {
    return TRKTake(buffer, (void*)value, 1);
}

int TRKTake32(TRKBuffer* buffer, u32* value) {
    int error;
    u8* bigEndian;
    u8* bytes;
    u8 swapped[sizeof(value)];
    if (gTRKBigEndian) {
        bigEndian = (u8*)value;
    } else {
        bigEndian = swapped;
    }
    error = TRKTake(buffer, (void*)bigEndian, sizeof(*value));
    if (!gTRKBigEndian && error == TRK_OK) {
        bytes = (u8*)value;
        bytes[0] = bigEndian[3];
        bytes[1] = bigEndian[2];
        bytes[2] = bigEndian[1];
        bytes[3] = bigEndian[0];
    }
    return error;
}

int TRKTake64(TRKBuffer* buffer, u64* value) {
    int error;
    u8* bigEndian;
    u8* bytes;
    u8 swapped[sizeof(value)];
    if (gTRKBigEndian) {
        bigEndian = (u8*)value;
    } else {
        bigEndian = swapped;
    }
    error = TRKTake(buffer, (void*)bigEndian, sizeof(*value));
    if (!gTRKBigEndian && error == TRK_OK) {
        bytes = (u8*)value;
        bytes[0] = bigEndian[7];
        bytes[1] = bigEndian[6];
        bytes[2] = bigEndian[5];
        bytes[3] = bigEndian[4];
        bytes[4] = bigEndian[3];
        bytes[5] = bigEndian[2];
        bytes[6] = bigEndian[1];
        bytes[7] = bigEndian[0];
    }
    return error;
}

int TRKTakeArray8(TRKBuffer* buffer, u8* values, int count) {
    int error;
    int i;
    for (i = 0, error = TRK_OK; error == TRK_OK && i < count; i++) {
        error = TRKTake8(buffer, &values[i]);
    }
    return error;
}

int TRKTakeArray32(TRKBuffer* buffer, u32* values, int count) {
    int error;
    int i;
    for (i = 0, error = TRK_OK; error == TRK_OK && i < count; i++) {
        error = TRKTake32(buffer, &values[i]);
    }
    return error;
}
