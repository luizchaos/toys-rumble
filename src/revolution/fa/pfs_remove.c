#include "revolution/fa_system.h"

s32 FaRequestRemove(const char* path) {
    FaRequest request;
    request.command = FA_COMMAND_REMOVE;
    request.data = (void*)path;
    request.callback = NULL;
    if (FaRequestSend(&request) == -1) {
        return -1;
    }
    return request.result;
}

s32 FaRequestRemoveAsync(FACommandBlock* block) {
    FaRequest* request = (FaRequest*)block->work;
    request->command = FA_COMMAND_REMOVE;
    return FaRequestSend(request) == -1 ? -1 : 0;
}
