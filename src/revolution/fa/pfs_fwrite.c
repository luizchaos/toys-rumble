#include "revolution/fa_system.h"

s32 FaRequestWrite(FACommandBlock* block) {
    FaRequest* request = (FaRequest*)block->work;
    request->command = FA_COMMAND_WRITE;
    return FaRequestSend(request) == -1 ? -1 : 0;
}
