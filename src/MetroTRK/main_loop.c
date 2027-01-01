#include "trk.h"

void TRKNubMainLoop(void) {
    void* buffer;
    TRKEvent event;
    BOOL isDone;
    BOOL hasPolled;
    isDone = FALSE;
    hasPolled = FALSE;
    while (isDone == FALSE) {
        if (TRKGetNextEvent(&event) != FALSE) {
            hasPolled = FALSE;
            switch (event.type) {
            case TRK_EVENT_NONE:
                break;
            case TRK_EVENT_PACKET:
                buffer = TRKGetBuffer(event.bufferIndex);
                TRKDispatchMessage(buffer);
                break;
            case TRK_EVENT_QUIT:
                isDone = TRUE;
                break;
            case TRK_EVENT_BREAKPOINT:
            case TRK_EVENT_EXCEPTION:
                TRKTargetInterrupt(&event);
                break;
            case TRK_EVENT_FILE:
                TRKTargetSupportRequest();
                break;
            }
            TRKDestructEvent(&event);
            continue;
        }

        // Without events, looks for a packet, and then lets the program run
        if (hasPolled == FALSE || *gTRKInputPendingPtr != 0) {
            hasPolled = TRUE;
            TRKGetInput();
            continue;
        }
        if (TRKTargetStopped() == FALSE) {
            TRKTargetContinue();
        }
        hasPolled = FALSE;
    }
}
