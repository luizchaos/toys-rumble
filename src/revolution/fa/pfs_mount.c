#include "revolution/fa_system.h"

s32 FaRequestMount(FACommandBlock* block) {
    FaRequest* request = (FaRequest*)block->work;
    request->command = FA_COMMAND_MOUNT;
    return FaRequestSend(request) == -1 ? -1 : 0;
}
