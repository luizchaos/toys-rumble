#include "trk.h"

#pragma force_active on

asm u32 TRKTrapTransferFile(TRKCommand command, u32 file, u32* size, u8* data) {
    nofralloc
    twi 31, r0, 0
    blr
}

asm u32 TRKTrapOpenFile(u32 command, u32 path, u32* file, u8* result) {
    nofralloc
    twi 31, r0, 0
    blr
}

asm u32 TRKTrapCloseFile(u32 command, u32 file) {
    nofralloc
    twi 31, r0, 0
    blr
}

asm u32 TRKTrapSeekFile(u32 command, u32 file, u32* position, u8* result) {
    nofralloc
    twi 31, r0, 0
    blr
}

#pragma force_active reset
