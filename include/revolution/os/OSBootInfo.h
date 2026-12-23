#ifndef REVOLUTION_OS_OSBOOTINFO_H
#define REVOLUTION_OS_OSBOOTINFO_H

#include "revolution/dvd.h"

// Start of low memory, filled in by the loader
typedef struct OSBootInfo {
    DVDDiskID diskId;
    u32 magic;
    u32 version;
    u32 memorySize;
    u32 consoleType;
    void* arenaLo;
    void* arenaHi;
    void* fstLocation;
    u32 fstMaxLength;
} OSBootInfo;

#endif
