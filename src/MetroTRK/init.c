#include "trk.h"

BOOL gTRKBigEndian;

int TRKInitializeNub(void) {
    BOOL error;
    int uartError;
    error = TRKInitializeEndian();
    if (error == TRK_OK) {
        error = TRKInitializeEventQueue();
    }
    if (error == TRK_OK) {
        error = TRKInitializeMessageBuffers();
    }
    InitializeProgramEndTrap();
    if (error == TRK_OK) {
        error = TRKInitializeSerialHandler();
    }
    if (error == TRK_OK) {
        error = TRKInitializeTarget();
    }
    if (error == TRK_OK) {
        uartError = TRKInitializeIntDrivenUART(TRUE, FALSE, &gTRKInputPendingPtr);
        TRKTargetSetInputPendingPtr(gTRKInputPendingPtr);
        if (uartError != TRK_OK) {
            error = uartError;
        }
    }
    return error;
}

int TRKTerminateNub(void) {
    TRKTerminateSerialHandler();
    return TRK_OK;
}

void TRKNubWelcome(void) {
    TRK_board_display("MetroTRK for Revolution v0.4");
    return;
}

BOOL TRKInitializeEndian(void) {
    u8 bytes[4];
    BOOL hasError = FALSE;
    gTRKBigEndian = TRUE;
    bytes[0] = 0x12;
    bytes[1] = 0x34;
    bytes[2] = 0x56;
    bytes[3] = 0x78;
    if (*(u32*)bytes == 0x12345678) {
        gTRKBigEndian = TRUE;
    } else if (*(u32*)bytes == 0x78563412) {
        gTRKBigEndian = FALSE;
    } else {
        hasError = TRUE;
    }
    return hasError;
}
