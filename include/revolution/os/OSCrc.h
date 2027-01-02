#ifndef REVOLUTION_OS_OSCRC_H
#define REVOLUTION_OS_OSCRC_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

u32 OSCalcCRC32(const u8* data, s32 length);

#ifdef __cplusplus
}
#endif

#endif
