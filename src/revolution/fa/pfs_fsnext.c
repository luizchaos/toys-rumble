#include "revolution/fa_system.h"

s32 FaRequestFsnext(FACommandBlock* block) {
    FaRequest* request = (FaRequest*)block->work;
    request->command = FA_COMMAND_FSNEXT;
    return FaRequestSend(request) == -1 ? -1 : 0;
}
