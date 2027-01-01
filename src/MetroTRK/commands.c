#include "revolution/os/OSError.h"
#include "trk.h"

#define STEP_INTO 0x00
#define STEP_INTO_RANGE 0x01
#define STEP_OVER 0x10
#define STEP_OVER_RANGE 0x11

#define MEMORY_EXTENDED 0x02
#define MEMORY_USER 0x08
#define MEMORY_DATA 0x40

#define REGISTERS_BASE 0
#define REGISTERS_FLOAT 1
#define REGISTERS_SYSTEM 2
#define REGISTERS_PAIRED 3

#define OPTION_SERIAL_IO 1

static BOOL sIsConnected;
static u32 sSequence;

BOOL TRKIsConnected(void) {
    return sIsConnected;
}

void TRKSetConnected(BOOL isConnected) {
    sIsConnected = isConnected;
}

int SendReply(TRKBuffer* buffer) {
    int error;
    error = TRKSend(buffer);
    return error;
}

int Reply(TRKBuffer* buffer, TRKCommand command, TRKReply result) {
    TRKPacket packet;
    TRKFillMemory(&packet, 0, sizeof(TRKPacket));
    packet.command.byte = command;
    packet.argument2.word = sSequence++;
    packet.size = sizeof(TRKPacket);
    packet.argument.byte = result;
    packet.argument2.word = sSequence++;
    TRKWrite(&packet, sizeof(TRKPacket));
    return TRK_OK;
}

int TRKOnConnect(TRKBuffer* buffer) {
    sIsConnected = TRUE;
    return Reply(buffer, TRK_COMMAND_REPLY, TRK_REPLY_OK);
}

int TRKOnDisconnect(TRKBuffer* buffer) {
    TRKEvent event;
    sIsConnected = FALSE;
    Reply(buffer, TRK_COMMAND_REPLY, TRK_REPLY_OK);
    TRKConstructEvent(&event, TRK_EVENT_QUIT);
    TRKPostEvent(&event);
    return TRK_OK;
}

int TRKOnReset(TRKBuffer* buffer) {
    Reply(buffer, TRK_COMMAND_REPLY, TRK_REPLY_OK);
    TRKResetSystem();
    return TRK_OK;
}

int TRKOnCopyVectors(TRKBuffer* buffer) {
    Reply(buffer, TRK_COMMAND_REPLY, TRK_REPLY_OK);
    TRKCopyVectors();
    return TRK_OK;
}

int TRKOnReadMemory(TRKBuffer* buffer) {
    u8 memory[TRK_MAX_DATA + 32] __attribute__((aligned(32)));
    u32 readSize;
    int error = TRK_OK;
    int reply;
    u8 options;
    u32 size;
    u32 address;
    address = TRK_FIELD(u32, buffer, 16);
    size = TRK_FIELD(u16, buffer, 12);
    options = TRK_FIELD(u8, buffer, 8);
    if (options & MEMORY_EXTENDED) {
        return Reply(buffer, TRK_COMMAND_REPLY, TRK_REPLY_UNSUPPORTED);
    }

    if (error == TRK_OK) {
        readSize = size;
        error = TRKAccessMemory(memory, address, &readSize, options & MEMORY_USER ? FALSE : TRUE, TRUE);
        TRKResetBuffer(buffer, FALSE);
        if (error == TRK_OK) {
            TRKPacket packet;
            TRKFillMemory(&packet, 0, sizeof(TRKPacket));
            packet.size = readSize + sizeof(TRKPacket);
            packet.argument.byte = error;
            packet.command.byte = TRK_COMMAND_REPLY;
            packet.argument2.word = sSequence++;
            TRKAppend(buffer, &packet, sizeof(TRKPacket));
            if (options & MEMORY_DATA) {
                error = TRKAppend(buffer, memory + (address & 31), readSize);
            } else {
                error = TRKAppend(buffer, memory, readSize);
            }
        }
    }

    if (error) {
        switch (error) {
        case TRK_ERROR_EXCEPTION:
            reply = TRK_REPLY_EXCEPTION;
            break;
        case TRK_ERROR_MEMORY:
            reply = TRK_REPLY_MEMORY;
            break;
        case TRK_ERROR_PROCESS:
            reply = TRK_REPLY_PROCESS;
            break;
        case TRK_ERROR_THREAD:
            reply = TRK_REPLY_THREAD;
            break;
        case TRK_ERROR_OS:
            reply = TRK_REPLY_OS;
            break;
        default:
            reply = TRK_REPLY_ERROR;
            break;
        }
        return Reply(buffer, TRK_COMMAND_REPLY, reply);
    }
    return SendReply(buffer);
}

int TRKOnWriteMemory(TRKBuffer* buffer) {
    u8 memory[TRK_MAX_DATA + 32] __attribute__((aligned(32)));
    u32 writtenSize;
    int error = TRK_OK;
    int reply;
    int options;
    u32 size;
    u32 address;
    address = TRK_FIELD(u32, buffer, 16);
    size = TRK_FIELD(u16, buffer, 12);
    options = TRK_FIELD(u8, buffer, 8);
    if (options & MEMORY_EXTENDED) {
        return Reply(buffer, TRK_COMMAND_REPLY, TRK_REPLY_UNSUPPORTED);
    }

    if (error == TRK_OK) {
        writtenSize = size;
        TRKSetPosition(buffer, sizeof(TRKPacket));
        TRKTake(buffer, memory, writtenSize);
        error = TRKAccessMemory(memory, address, &writtenSize, options & MEMORY_USER ? FALSE : TRUE, FALSE);
        TRKResetBuffer(buffer, FALSE);
        if (error == TRK_OK) {
            TRKPacket packet;
            TRKFillMemory(&packet, 0, sizeof(TRKPacket));
            packet.size = sizeof(TRKPacket);
            packet.command.byte = TRK_COMMAND_REPLY;
            packet.argument.byte = error;
            packet.argument2.word = sSequence++;
            error = TRKAppend(buffer, &packet, sizeof(TRKPacket));
        }
    }

    if (error != TRK_OK) {
        switch (error) {
        case TRK_ERROR_EXCEPTION:
            reply = TRK_REPLY_EXCEPTION;
            break;
        case TRK_ERROR_MEMORY:
            reply = TRK_REPLY_MEMORY;
            break;
        case TRK_ERROR_PROCESS:
            reply = TRK_REPLY_PROCESS;
            break;
        case TRK_ERROR_THREAD:
            reply = TRK_REPLY_THREAD;
            break;
        case TRK_ERROR_OS:
            reply = TRK_REPLY_OS;
            break;
        default:
            reply = TRK_REPLY_ERROR;
            break;
        }
        return Reply(buffer, TRK_COMMAND_REPLY, reply);
    }
    return SendReply(buffer);
}

// Sends all the registers, whatever the computer asks for
int TRKOnReadRegisters(TRKBuffer* buffer) {
    int error;
    u8 options;
    u16 first;
    u16 last;
    u32 size;
    TRKPacket packet;
    options = TRK_FIELD(u8, buffer, 8);
    first = TRK_FIELD(u16, buffer, 12);
    last = TRK_FIELD(u16, buffer, 16);
    if (first > last) {
        return Reply(buffer, TRK_COMMAND_REPLY, TRK_REPLY_REGISTER);
    }

    packet.command.byte = TRK_COMMAND_REPLY;
    packet.size = 0x468;
    packet.argument2.word = sSequence++;
    TRKResetBuffer(buffer, FALSE);
    TRKAppendArray8(buffer, (u8*)&packet, sizeof(TRKPacket));
    error = TRKAccessBase(0, 36, buffer, &size, TRUE);
    if (error == TRK_OK) {
        error = TRKAccessFloat(0, 33, buffer, &size, TRUE);
    }
    if (error == TRK_OK) {
        error = TRKAccessSystem(0, 96, buffer, &size, TRUE);
    }
    if (error == TRK_OK) {
        error = TRKAccessPaired(0, 31, buffer, &size, TRUE);
    }

    if (error != TRK_OK) {
        int reply;
        switch (error) {
        case TRK_ERROR_UNSUPPORTED:
            reply = TRK_REPLY_UNSUPPORTED;
            break;
        case TRK_ERROR_REGISTER:
            reply = TRK_REPLY_REGISTER;
            break;
        case TRK_ERROR_EXCEPTION:
            reply = TRK_REPLY_EXCEPTION;
            break;
        case TRK_ERROR_PROCESS:
            reply = TRK_REPLY_PROCESS;
            break;
        case TRK_ERROR_THREAD:
            reply = TRK_REPLY_THREAD;
            break;
        case TRK_ERROR_OS:
            reply = TRK_REPLY_OS;
            break;
        default:
            reply = TRK_REPLY_ERROR;
        }
        return Reply(buffer, TRK_COMMAND_REPLY, reply);
    } else {
        return SendReply(buffer);
    }
}

int TRKOnWriteRegisters(TRKBuffer* buffer) {
    int error;
    int reply;
    u8 options;
    u16 first;
    u16 last;
    u32 size;
    options = TRK_FIELD(u8, buffer, 8);
    first = TRK_FIELD(u16, buffer, 12);
    last = TRK_FIELD(u16, buffer, 16);
    TRKSetPosition(buffer, 0);
    if (first > last) {
        return Reply(buffer, TRK_COMMAND_REPLY, TRK_REPLY_REGISTER);
    }

    TRKSetPosition(buffer, sizeof(TRKPacket));
    switch (options) {
    case REGISTERS_BASE:
        error = TRKAccessBase(first, last, buffer, &size, FALSE);
        break;
    case REGISTERS_FLOAT:
        error = TRKAccessFloat(first, last, buffer, &size, FALSE);
        break;
    case REGISTERS_SYSTEM:
        error = TRKAccessSystem(first, last, buffer, &size, FALSE);
        break;
    case REGISTERS_PAIRED:
        error = TRKAccessPaired(first, last, buffer, &size, FALSE);
        break;
    default:
        error = TRK_ERROR_UNSUPPORTED;
        break;
    }

    TRKResetBuffer(buffer, FALSE);
    if (error == TRK_OK) {
        TRKPacket packet;
        TRKFillMemory(&packet, 0, sizeof(TRKPacket));
        packet.size = sizeof(TRKPacket);
        packet.command.byte = TRK_COMMAND_REPLY;
        packet.argument.byte = error;
        packet.argument2.word = sSequence++;
        error = TRKAppend(buffer, (u8*)&packet, sizeof(TRKPacket));
    }

    if (error != TRK_OK) {
        switch (error) {
        case TRK_ERROR_UNSUPPORTED:
            reply = TRK_REPLY_UNSUPPORTED;
            break;
        case TRK_ERROR_REGISTER:
            reply = TRK_REPLY_REGISTER;
            break;
        case TRK_ERROR_BUFFER_END:
            reply = TRK_REPLY_SIZE;
            break;
        case TRK_ERROR_EXCEPTION:
            reply = TRK_REPLY_EXCEPTION;
            break;
        case TRK_ERROR_PROCESS:
            reply = TRK_REPLY_PROCESS;
            break;
        case TRK_ERROR_THREAD:
            reply = TRK_REPLY_THREAD;
            break;
        case TRK_ERROR_OS:
            reply = TRK_REPLY_OS;
            break;
        default:
            reply = TRK_REPLY_ERROR;
        }
        return Reply(buffer, TRK_COMMAND_REPLY, reply);
    } else {
        return SendReply(buffer);
    }
}

int TRKOnContinue(TRKBuffer* buffer) {
    if (!TRKTargetStopped()) {
        Reply(buffer, TRK_COMMAND_REPLY, TRK_REPLY_NOT_STOPPED);
        return TRK_OK;
    } else {
        Reply(buffer, TRK_COMMAND_REPLY, TRK_REPLY_OK);
        return TRKTargetContinue();
    }
}

int TRKOnStep(TRKBuffer* buffer) {
    int error;
    u8 options;
    u8 count;
    u32 start;
    u32 end;
    u32 pc;
    TRKSetPosition(buffer, 0);
    options = TRK_FIELD(u8, buffer, 8);
    start = TRK_FIELD(u32, buffer, 16);
    end = TRK_FIELD(u32, buffer, 20);

    switch (options) {
    case STEP_INTO:
    case STEP_OVER:
        count = TRK_FIELD(u8, buffer, 12);
        if (count >= 1) {
            break;
        }
        return Reply(buffer, TRK_COMMAND_REPLY, TRK_REPLY_ARGUMENT);
    case STEP_INTO_RANGE:
    case STEP_OVER_RANGE:
        pc = TRKGetPc();
        if (pc >= start && pc <= end) {
            break;
        }
        return Reply(buffer, TRK_COMMAND_REPLY, TRK_REPLY_ARGUMENT);
    default:
        return Reply(buffer, TRK_COMMAND_REPLY, TRK_REPLY_UNSUPPORTED);
    }

    if (!TRKTargetStopped()) {
        return Reply(buffer, TRK_COMMAND_REPLY, TRK_REPLY_NOT_STOPPED);
    } else {
        error = Reply(buffer, TRK_COMMAND_REPLY, TRK_REPLY_OK);
        switch (options) {
        case STEP_INTO:
        case STEP_OVER:
            error = TRKStep(count, options == STEP_OVER);
            break;
        case STEP_INTO_RANGE:
        case STEP_OVER_RANGE:
            error = TRKStepOutOfRange(start, end, options == STEP_OVER_RANGE);
            break;
        }
        return error;
    }
}

int TRKOnStop(TRKBuffer* buffer) {
    int reply;
    switch (TRKStop()) {
    case TRK_OK:
        reply = TRK_REPLY_OK;
        break;
    case TRK_ERROR_PROCESS:
        reply = TRK_REPLY_PROCESS;
        break;
    case TRK_ERROR_THREAD:
        reply = TRK_REPLY_THREAD;
        break;
    case TRK_ERROR_OS:
        reply = TRK_REPLY_OS;
        break;
    default:
        reply = 1;
        break;
    }
    Reply(buffer, TRK_COMMAND_REPLY, reply);
    return TRK_OK;
}

int TRKOnSetOption(TRKBuffer* buffer) {
    u8 isEnabled = TRK_FIELD(u8, buffer, 12);
    if (TRK_FIELD(u8, buffer, 8) == OPTION_SERIAL_IO) {
        OSReport("\nMetroTRK Option : SerialIO - ");
        if (isEnabled) {
            OSReport("Enable\n");
        } else {
            OSReport("Disable\n");
        }
        TRKSetSerialIO(isEnabled);
    }
    Reply(buffer, TRK_COMMAND_REPLY, TRK_REPLY_OK);
    return TRK_OK;
}
