#include "revolution/fa_system.h"

s32 FaRequestDetach(s8 drive) {
    FaRequest request;
    request.command = FA_COMMAND_DETACH;
    request.drive = drive;
    request.callback = NULL;
    if (FaRequestSend(&request) == -1) {
        return -1;
    }
    return request.result;
}
