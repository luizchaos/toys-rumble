#include "revolution/fa_system.h"

s32 FaRequestMkdir(FACommandBlock* block) {
    FaRequest* request = (FaRequest*)block->work;
    request->command = FA_COMMAND_MKDIR;
    return FaRequestSend(request) == -1 ? -1 : 0;
}
