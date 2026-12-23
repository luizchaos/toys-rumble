#ifndef REVOLUTION_EUART_H
#define REVOLUTION_EUART_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum EUARTError {
    EUART_ERROR_NONE,
    EUART_ERROR_UNINITIALIZED,
    EUART_ERROR_CANNOT_USE,
    EUART_ERROR_CHANNEL_FULL,
    EUART_ERROR_NOT_FOUND,
    EUART_ERROR_INTERNAL,
    EUART_ERROR_INVALID_PARAMETER,
    EUART_ERROR_INVALID_HANDLE,
    EUART_ERROR_COM_OPEN,
    EUART_ERROR_COMM
} EUARTError;

// Codes the C library expects from its console driver
#define UART_NO_ERROR 0
#define UART_UNKNOWN_BAUD_RATE 1
#define UART_CONFIGURATION_ERROR 2
#define UART_BUFFER_OVERFLOW 3
#define UART_NO_DATA 4

BOOL EUARTInit(void);
s32 InitializeUART(u32 baudRate);
s32 WriteUARTN(const void* data, u32 length);

#ifdef __cplusplus
}
#endif

#endif
