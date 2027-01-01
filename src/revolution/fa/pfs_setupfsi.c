#include "revolution/fa_system.h"

s32 FaRequestSetupFsi(s8 drive, u32 flags) {
    FaRequest request;
    request.command = FA_COMMAND_SETUPFSI;
    request.drive = drive;
    request.param = flags;
    request.callback = NULL;
    if (FaRequestSend(&request) == -1) {
        return -1;
    }
    return request.result;
}
