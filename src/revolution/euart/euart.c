#include "revolution/euart.h"
#include "revolution/exi.h"
#include "revolution/os.h"

#define CONSOLE_DEVELOPMENT 0x10000000

#define EUART_CHANNEL 0
#define EUART_DEVICE 1
#define EUART_CONTROL_REGISTER 0xB0000000
#define EUART_WRITE_COMMAND 0xB0000100
#define EUART_STATUS_COMMAND 0x30000100
#define EUART_QUEUE_SIZE 32

#define EUART_ENABLED_MAGIC 0xA5FF005A

extern const u32 __EXIFreq;

static BOOL sInitialized = FALSE;
static EUARTError sLastError = EUART_ERROR_NONE;
static BOOL sSendStop = FALSE;
static u32 sEnabled = 0;

BOOL EUARTInit(void) {
    BOOL enabled;
    u8 value;

    if (sInitialized) {
        return TRUE;
    }

    if (!(OSGetConsoleType() & CONSOLE_DEVELOPMENT)) {
        sLastError = EUART_ERROR_CANNOT_USE;
        return FALSE;
    }

    enabled = OSDisableInterrupts();

    value = 0xF2;
    if (!EXIWriteReg(EUART_CHANNEL, EUART_DEVICE, EUART_CONTROL_REGISTER, &value, sizeof(value))) {
        sLastError = EUART_ERROR_INTERNAL;
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    value = 0xF3;
    if (!EXIWriteReg(EUART_CHANNEL, EUART_DEVICE, EUART_CONTROL_REGISTER, &value, sizeof(value))) {
        sLastError = EUART_ERROR_INTERNAL;
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    OSRestoreInterrupts(enabled);

    sInitialized = TRUE;
    sLastError = EUART_ERROR_NONE;
    sSendStop = FALSE;
    return TRUE;
}

s32 InitializeUART(u32 baudRate) {
    if (!(OSGetConsoleType() & CONSOLE_DEVELOPMENT)) {
        sEnabled = 0;
        return UART_CONFIGURATION_ERROR;
    } else {
        sEnabled = EUART_ENABLED_MAGIC;
        return UART_NO_ERROR;
    }
}

// Free bytes in the transmit queue, or -1 when the device cannot be selected
static inline int GetFreeSpace(void) {
    u32 command;
    u32 status;

    if (!EXISelect(EUART_CHANNEL, EUART_DEVICE, __EXIFreq)) {
        return -1;
    }

    command = EUART_STATUS_COMMAND;
    EXIImm(EUART_CHANNEL, &command, sizeof(command), EXI_WRITE, NULL);
    EXISync(EUART_CHANNEL);
    EXIImm(EUART_CHANNEL, &status, sizeof(status), EXI_READ, NULL);
    EXISync(EUART_CHANNEL);
    EXIDeselect(EUART_CHANNEL);

    return EUART_QUEUE_SIZE - (u8)((status >> 24) & 0x3F);
}

s32 WriteUARTN(const void* data, u32 length) {
    u32 command;
    int freeSpace;
    s32 error;
    char* text = (char*)data;
    u32 word;

    if (sEnabled != EUART_ENABLED_MAGIC) {
        return UART_CONFIGURATION_ERROR;
    }

    if (!sInitialized) {
        if (!EUARTInit()) {
            return UART_CONFIGURATION_ERROR;
        }
    }

    if (!sInitialized) {
        sLastError = EUART_ERROR_UNINITIALIZED;
        return UART_CONFIGURATION_ERROR;
    }

    if (!EXILock(EUART_CHANNEL, EUART_DEVICE, NULL)) {
        return UART_NO_ERROR;
    }

    {
        char* p;

        for (p = text; p - (char*)data < length; p++) {
            if (*p == '\n') {
                *p = '\r';
            }
        }
    }

    error = UART_NO_ERROR;
    command = EUART_WRITE_COMMAND;

    while (length != 0) {
        freeSpace = GetFreeSpace();

        if (freeSpace < 0) {
            error = UART_BUFFER_OVERFLOW;
            break;
        }

        // Only send into an empty queue
        if (freeSpace != EUART_QUEUE_SIZE) {
            continue;
        }

        if (!EXISelect(EUART_CHANNEL, EUART_DEVICE, __EXIFreq)) {
            error = UART_BUFFER_OVERFLOW;
            break;
        }

        EXIImm(EUART_CHANNEL, &command, sizeof(command), EXI_WRITE, NULL);
        EXISync(EUART_CHANNEL);

        while (freeSpace > 0 && length > 0) {
            word = (u32)((*text & 0xFF) << 24);

            EXIImm(EUART_CHANNEL, &word, sizeof(word), EXI_WRITE, NULL);
            EXISync(EUART_CHANNEL);

            text++;
            freeSpace--;
            length--;
        }

        EXIDeselect(EUART_CHANNEL);
    }

    EXIUnlock(EUART_CHANNEL);
    return error;
}
