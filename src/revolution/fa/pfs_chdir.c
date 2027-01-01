#include "revolution/fa_system.h"

s32 FaRequestChdir(const char* path) {
    FaRequest request;
    request.command = FA_COMMAND_CHDIR;
    request.data = (void*)path;
    request.callback = NULL;
    if (FaRequestSend(&request) == -1) {
        return -1;
    }
    return request.result;
}
