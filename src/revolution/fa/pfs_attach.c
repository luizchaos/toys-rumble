#include "revolution/fa_system.h"

s32 FaRequestAttach(FACommandBlock* block) {
    FaRequest* request = (FaRequest*)block->work;
    request->command = FA_COMMAND_ATTACH;
    request->data = request->drivers;
    return FaRequestSend(request) == -1 ? -1 : 0;
}
