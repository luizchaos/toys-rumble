#include "revolution/exi.h"
#include "revolution/ndev.h"

typedef struct ExiChannel {
    u32 parameter;
    void* address;
    u32 length;
    u32 control;
    u32 data;
} ExiChannel;

volatile ExiChannel __ExiChannels[3] : 0xCD006800;

#define CHANNEL __ExiChannels[2]

#define PARAMETER_INTERRUPTS 0x405
#define PARAMETER_16MHZ (EXI_FREQ_16MHZ << 4)
#define PARAMETER_DEVICE_0 0x80
#define CONTROL_START 1

#define OS_INTERRUPTMASK_EXI_2 0x18000

static BOOL Select(void) {
    u32 parameter = CHANNEL.parameter;
    CHANNEL.parameter = (parameter & PARAMETER_INTERRUPTS) | PARAMETER_16MHZ | PARAMETER_DEVICE_0;
    return TRUE;
}

static BOOL Deselect(void) {
    u32 parameter = CHANNEL.parameter;
    CHANNEL.parameter = parameter & PARAMETER_INTERRUPTS;
    return TRUE;
}

static BOOL Wait(void) {
    while (CHANNEL.control & CONTROL_START) {
    }
    return TRUE;
}

static inline u32 Swap(u32 value) {
    return value >> 24 & 0x000000FF | value >> 8 & 0x0000FF00 | value << 8 & 0x00FF0000 | value << 24 & 0xFF000000;
}

// At most 4 bytes, from the highest byte of the register
BOOL Transfer(void* data, s32 size, u32 type) {
    int i;
    if (type != EXI_READ) {
        u32 value = 0;
        for (i = 0; i < size; i++) {
            const u8* bytes = (const u8*)data;
            value |= bytes[i] << (3 - i) * 8;
        }
        CHANNEL.data = value;
    }
    CHANNEL.control = type << 2 | CONTROL_START | (size - 1) * 16;
    Wait();
    if (type == EXI_READ) {
        u32 value = CHANNEL.data;
        u8* bytes = (u8*)data;
        for (i = 0; i < size; i++, bytes++) {
            *bytes = value >> (3 - i) * 8;
        }
    }
    return TRUE;
}

void NdevExiInit(void) {
    u32 initCommand;
    u32 resetCommand;
    __OSMaskInterrupts(OS_INTERRUPTMASK_EXI_2);
    while ((CHANNEL.control & CONTROL_START) == CONTROL_START) {
    }
    CHANNEL.parameter = 0;

    initCommand = 0xB4000000;
    resetCommand = 0xD4000000;
    Select();
    Transfer(&initCommand, sizeof(initCommand), EXI_WRITE);
    Wait();
    Transfer(&resetCommand, sizeof(resetCommand), EXI_WRITE);
    Wait();
    Deselect();
}

// The registers are little endian
BOOL NdevExiReadRegister(u32 command, void* data, s32 size) {
    BOOL hasError = FALSE;
    u32 value = 0;
    hasError |= !Select();
    hasError |= !Transfer(&command, sizeof(command), EXI_WRITE);
    hasError |= !Wait();
    hasError |= !Transfer(&value, sizeof(value), EXI_READ);
    hasError |= !Wait();
    hasError |= !Deselect();

    switch (size) {
    case 1:
        *(u8*)data = value >> 24;
        break;
    case 2:
        *(u16*)data = value >> 24 | value >> 8 & 0xFF00;
        break;
    default:
        *(u32*)data = Swap(value);
        break;
    }
    return hasError == FALSE;
}

BOOL NdevExiWriteRegister(u32 command, const void* data, s32 size) {
    BOOL hasError = FALSE;
    u32 value = 0;
    switch (size) {
    case 1:
        value = *(u8*)data << 24;
        break;
    case 2:
        value = *(u16*)data << 24 | (*(u16*)data & 0xFF00) << 8;
        break;
    default:
        value = Swap(*(u32*)data);
        break;
    }

    hasError |= !Select();
    hasError |= !Transfer(&command, sizeof(command), EXI_WRITE);
    hasError |= !Wait();
    hasError |= !Transfer(&value, sizeof(value), EXI_WRITE);
    hasError |= !Wait();
    hasError |= !Deselect();
    return hasError == FALSE;
}

BOOL NdevExiReadMemory(u32 command, void* data, s32 size) {
    BOOL hasError = FALSE;
    u32 value;
    u32* words = (u32*)data;
    hasError |= !Select();
    hasError |= !Transfer(&command, sizeof(command), EXI_WRITE);
    hasError |= !Wait();
    for (; size > 0; size -= 4) {
        hasError |= !Transfer(&value, sizeof(value), EXI_READ);
        hasError |= !Wait();
        *words++ = value;
    }
    hasError |= !Deselect();
    return hasError == FALSE;
}

BOOL NdevExiWriteMemory(u32 command, const void* data, s32 size) {
    BOOL hasError = FALSE;
    u32* words = (u32*)data;
    hasError |= !Select();
    hasError |= !Transfer(&command, sizeof(command), EXI_WRITE);
    hasError |= !Wait();
    for (; size > 0; size -= 4) {
        u32 value = *words++;
        hasError |= !Transfer(&value, sizeof(value), EXI_WRITE);
        hasError |= !Wait();
    }
    hasError |= !Deselect();
    return hasError == FALSE;
}
