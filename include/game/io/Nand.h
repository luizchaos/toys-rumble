#ifndef GAME_IO_NAND_H
#define GAME_IO_NAND_H

#include "revolution/nand.h"

// The functions of NAND that wait for the internal storage, for use inside a fiber
namespace Nand {

s32 Create(const char* path, u8 permission, u8 attribute);
s32 Open(const char* path, NANDFileInfo* file, u8 access);
s32 Close(NANDFileInfo* file);
s32 Write(NANDFileInfo* file, const void* buf, u32 length);
s32 MakeDir(const char* path, u8 permission, u8 attribute);
s32 Remove(const char* path);
s32 Move(const char* path, const char* destDir);
s32 CheckSpace(u32 blocks, u32 inodes, u32* answer);
s32 GetHomeDirUsage(u32* blocks, u32* inodes);

} // namespace Nand

#endif
