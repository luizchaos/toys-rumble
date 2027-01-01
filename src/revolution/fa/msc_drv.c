#include "revolution/fa_system.h"

static FaDriveCallback sEjectCallback;
static FaDriveCallback sInsertCallback;

s32 FaUsbSetCallbacks(FaDriveCallback inserted, FaDriveCallback ejected) {
    sInsertCallback = inserted;
    sEjectCallback = ejected;
    return 0;
}

s32 FaUsbIsInserted(FaDisk* disk) {
    return FaUsbBlockIsInserted(disk);
}
