#include "trk.h"

static u8 sUsesSerialIO;

void TRKSetSerialIO(u8 isEnabled) {
    sUsesSerialIO = isEnabled;
}

u8 TRKGetSerialIO(void) {
    return sUsesSerialIO;
}
