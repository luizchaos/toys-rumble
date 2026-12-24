#ifndef GAME_IO_SDCARD_H
#define GAME_IO_SDCARD_H

#include "revolution/fa.h"

// The functions of FA that wait for the SD card, for use inside a fiber
namespace SdCard {

s32 Attach(u8 device, s8* nandPath, u32 nandSize, FADrvTbl* drivers);
s32 Mount(s8 drive);
s32 Unmount(s8 drive, u32 mode);
s32 Create(const char* path, s32 mode, FAFile** file);
s32 Write(void* buf, u32 size, u32 count, FAFile* file, u32* done);
s32 FindFirst(const char* path, u8 attributes, FADta* dta);
s32 FindNext(FADta* dta);
s32 Remove(const char* path);
s32 MakeDir(const char* path);
s32 RemoveDir(const char* path);

} // namespace SdCard

#endif
