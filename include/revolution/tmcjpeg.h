#ifndef REVOLUTION_TMCJPEG_H
#define REVOLUTION_TMCJPEG_H

#include "revolution/gx.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TMCJPEG_WORK_SIZE 0x1C00

// `work` and `image` need an alignment of 32 bytes. The first function tells the size of the file, and the second one
// writes it. `format` is a GXTexFmt.
s32 TMCJPEGEncode(void* work, const void* image, u16 width, u16 height, s32 format, u32* size, u32 quality);
s32 TMCJPEGEncodeToBuffer(void* work, const void* image, u16 width, u16 height, s32 format, u32 quality,
                          void* buffer, u32 bufferSize, u32* size);

#ifdef __cplusplus
}
#endif

#endif
