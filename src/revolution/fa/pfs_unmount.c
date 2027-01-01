#include "revolution/fa_system.h"

s32 FaRequestUnmount(s8 drive, u32 mode) {
    FaRequest request;
    request.command = FA_COMMAND_UNMOUNT;
    request.drive = drive;
    request.param = mode;
    request.callback = NULL;
    if (FaRequestSend(&request) == -1) {
        return -1;
    }
    return request.result;
}

s32 FaRequestUnmountAsync(FACommandBlock* block) {
    FaRequest* request = (FaRequest*)block->work;
    request->command = FA_COMMAND_UNMOUNT;
    return FaRequestSend(request) == -1 ? -1 : 0;
}
