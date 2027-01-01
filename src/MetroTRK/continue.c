#include "trk.h"

// TRKSwapAndGo() returns when the program stops
int TRKTargetContinue(void) {
    TRKTargetSetStopped(FALSE);
    UnreserveEXI2Port();
    TRKSwapAndGo();
    ReserveEXI2Port();
    return TRK_OK;
}
