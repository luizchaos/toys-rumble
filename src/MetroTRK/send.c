#include "trk.h"

void OSReport(const char* text, int error);

static u16 sSequence;

int TRKSend(TRKBuffer* buffer) {
    int error;
    if (sSequence == 0) {
        sSequence = 1;
    }
    TRK_FIELD(u16, buffer, 6) = sSequence++;
    error = TRKWrite(buffer->data, buffer->size);
    if (error != TRK_OK) {
        OSReport("MetroTRK - TRK_WriteUARTN returned %ld\n", error);
    }
    return TRK_OK;
}
