#include "revolution/fa_system.h"

s32 FaRequestRmdir(FACommandBlock* block) {
    FaRequest* request = (FaRequest*)block->work;
    request->command = FA_COMMAND_RMDIR;
    return FaRequestSend(request) == -1 ? -1 : 0;
}
