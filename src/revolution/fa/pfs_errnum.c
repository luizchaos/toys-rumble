#include "revolution/fa_system.h"

s32 FaRequestErrnum(void) {
    FaRequest request;
    request.command = FA_COMMAND_ERRNUM;
    request.callback = NULL;
    if (FaRequestSend(&request) == -1) {
        return -1;
    }
    return request.result;
}
