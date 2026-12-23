#include "revolution/nand.h"

#include "revolution/nand/NANDInternal.h"

s32 NANDSecretGetUsage(const char* path, u32* blocks, u32* inodes) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    } else {
        char absPath[NAND_MAX_PATH] = "";

        nandGenerateAbsPath(absPath, path);
        return nandConvertErrorCode(ISFS_GetUsage((const u8*)absPath, blocks, inodes));
    }
}
