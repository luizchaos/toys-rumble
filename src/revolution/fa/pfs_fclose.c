#include "revolution/fa_system.h"

s32 FaRequestClose(PF_FILE* file) {
    FaRequest request;
    request.command = FA_COMMAND_CLOSE;
    request.data = file;
    request.callback = NULL;
    if (FaRequestSend(&request) == -1) {
        return -1;
    }
    return request.result;
}
