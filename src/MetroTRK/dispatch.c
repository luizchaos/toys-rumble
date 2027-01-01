#include "trk.h"

BOOL TRKDispatchMessage(TRKBuffer* buffer) {
    u32 result;
    result = TRK_ERROR_UNKNOWN_COMMAND;
    TRKSetPosition(buffer, 0);
    switch (TRK_FIELD(u8, buffer, 4)) {
    case TRK_COMMAND_CONNECT:
        result = TRKOnConnect(buffer);
        break;
    case TRK_COMMAND_DISCONNECT:
        result = TRKOnDisconnect(buffer);
        break;
    case TRK_COMMAND_RESET:
        result = TRKOnReset(buffer);
        break;
    case TRK_COMMAND_COPY_VECTORS:
        result = TRKOnCopyVectors(buffer);
        break;
    case TRK_COMMAND_READ_MEMORY:
        result = TRKOnReadMemory(buffer);
        break;
    case TRK_COMMAND_WRITE_MEMORY:
        result = TRKOnWriteMemory(buffer);
        break;
    case TRK_COMMAND_READ_REGISTERS:
        result = TRKOnReadRegisters(buffer);
        break;
    case TRK_COMMAND_WRITE_REGISTERS:
        result = TRKOnWriteRegisters(buffer);
        break;
    case TRK_COMMAND_CONTINUE:
        result = TRKOnContinue(buffer);
        break;
    case TRK_COMMAND_STEP:
        result = TRKOnStep(buffer);
        break;
    case TRK_COMMAND_STOP:
        result = TRKOnStop(buffer);
        break;
    case TRK_COMMAND_SET_OPTION:
        result = TRKOnSetOption(buffer);
        break;
    }
    return result;
}
