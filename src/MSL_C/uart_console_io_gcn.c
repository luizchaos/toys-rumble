#include <msl_file.h>
#include "revolution/os.h"

#define UART_BAUD_RATE 57600

int InitializeUART(u32 baudRate);
int WriteUARTN(const void* data, u32 size);
int __TRK_write_console(FileHandle handle, unsigned char* buffer, size_t* count, void* context);

static BOOL isInitialized;

int __write_console(FileHandle handle, unsigned char* buffer, size_t* count, void* context) {
    if ((OSGetConsoleType() & 0x20000000) == 0) { // Not in an emulator of the development kit
        int error = 0;
        if (isInitialized == FALSE) {
            error = InitializeUART(UART_BAUD_RATE);
            if (error == 0) {
                isInitialized = TRUE;
            }
        }
        if (error != 0) {
            return 1;
        }
        if (WriteUARTN(buffer, *count) != 0) {
            *count = 0;
            return 1;
        }
    }
    __TRK_write_console(handle, buffer, count, context);
    return 0;
}

int __close_console(FileHandle handle) {
    return 0;
}
