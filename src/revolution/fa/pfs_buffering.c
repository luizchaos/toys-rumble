#include "revolution/fa_system.h"

s32 FaRequestBuffering(s8 drive, u32 mode) {
    FaRequest request;
    request.command = FA_COMMAND_BUFFERING;
    request.drive = drive;
    request.param = mode;
    request.callback = NULL;
    if (FaRequestSend(&request) == -1) {
        return -1;
    }
    return request.result;
}
