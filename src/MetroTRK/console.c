#include "trk.h"

static int ReadFile(u32 file, u8* data, u32* size, void* context);
static int WriteFile(u32 file, u8* data, u32* size, void* context);
static int TransferFile(u32 file, u8* data, u32* size, void* context, TRKCommand command);

// The console of the C library, in the computer
int __read_console(u32 file, u8* data, u32* size, void* context) {
    if (TRKGetSerialIO() == 0) {
        return TRK_FILE_ERROR;
    }
    return ReadFile(0, data, size, context);
}

int __TRK_write_console(u32 file, u8* data, u32* size, void* context) {
    if (TRKGetSerialIO() == 0) {
        return TRK_FILE_ERROR;
    }
    return WriteFile(1, data, size, context);
}

static int ReadFile(u32 file, u8* data, u32* size, void* context) {
    return TransferFile(file, data, size, context, TRK_COMMAND_READ_FILE);
}

static int WriteFile(u32 file, u8* data, u32* size, void* context) {
    return TransferFile(file, data, size, context, TRK_COMMAND_WRITE_FILE);
}

static int TransferFile(u32 file, u8* data, u32* size, void* context, TRKCommand command) {
    u32 doneSize;
    u32 result;
    if (TRKIsConnected() == FALSE) {
        return TRK_FILE_ERROR;
    }
    doneSize = *size;
    result = TRKTrapTransferFile(command, file, &doneSize, data);
    *size = doneSize;
    switch ((u8)result) {
    case TRK_FILE_OK:
        return TRK_FILE_OK;
    case TRK_FILE_END:
        return TRK_FILE_END;
    }
    return TRK_FILE_ERROR;
}
