#ifndef REVOLUTION_NAND_NANDINTERNAL_H
#define REVOLUTION_NAND_NANDINTERNAL_H

#include "revolution/fs.h"
#include "revolution/nand.h"

#ifdef __cplusplus
extern "C" {
#endif

// NANDFileInfo::mark
#define NAND_MARK_OPEN 1
#define NAND_MARK_CLOSED 2

typedef void (*NANDLoggingCallback)(BOOL success);

BOOL nandIsInitialized(void);
s32 nandConvertErrorCode(const ISFSError error);
BOOL nandIsPrivatePath(const char* path);
BOOL nandIsUnderPrivatePath(const char* path);
void nandGenerateAbsPath(char* absPath, const char* path);
void nandGetRelativeName(char* name, const char* path);
const char* nandGetHomeDir(void);
void nandCallback(ISFSError result, void* arg);

BOOL NANDLoggingAddMessageAsync(NANDLoggingCallback callback, const char* format, ...);

#ifdef __cplusplus
}
#endif

#endif
