#include "revolution/fa_system.h"

s32 FaRequestFsfirst(FACommandBlock* block) {
    FaRequest* request = (FaRequest*)block->work;
    request->command = FA_COMMAND_FSFIRST;
    return FaRequestSend(request) == -1 ? -1 : 0;
}
