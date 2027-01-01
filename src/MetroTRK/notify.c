#include "trk.h"

int TRKNotifyStopped(TRKCommand command) {
    int replyIndex;
    int index;
    TRKBuffer* buffer;
    int error;
    error = TRKGetFreeBuffer(&index, &buffer);
    if (error == TRK_OK) {
        if (command == TRK_COMMAND_STOPPED) {
            TRKAppendStopInfo(buffer);
        } else {
            TRKAppendExceptionInfo(buffer);
        }
        error = TRKRequest(buffer, &replyIndex);
        if (error == TRK_OK) {
            TRKReleaseBuffer(replyIndex);
        }
        TRKReleaseBuffer(index);
    }
    return error;
}
