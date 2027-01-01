#include "revolution/fa_system.h"

s32 FaRequestGetdev(s8 drive, PF_DEV_INF* info) {
    FaRequest request;
    request.command = FA_COMMAND_GETDEV;
    request.drive = drive;
    request.data = info;
    request.callback = NULL;
    if (FaRequestSend(&request) == -1) {
        return -1;
    }
    return request.result;
}
