#include "revolution/nand.h"

#include "revolution/nand/NANDInternal.h"
#include "stdio.h"
#include "string.h"

static BOOL IsPermissionValid(u8 perm);
static void nandSplitPerm(u8 perm, u32* owner, u32* group, u32* others);
static void nandComposePerm(u8* perm, u32 owner, u32 group, u32 others) __attribute__((never_inline));
static void nandGetStatusCallback(ISFSError result, void* arg);

static ISFSError nandCreate(const char* path, u8 perm, u8 attr, NANDCommandBlock* block, BOOL async, BOOL privileged) {
    char absPath[NAND_MAX_PATH] = "";
    u32 owner = 0, group = 0, others = 0;

    nandGenerateAbsPath(absPath, path);
    if (!privileged && nandIsPrivatePath(absPath)) {
        return ISFS_ERROR_ACCESS;
    } else if (!IsPermissionValid(perm)) {
        return ISFS_ERROR_INVALID;
    } else {
        nandSplitPerm(perm, &owner, &group, &others);
        if (async) {
            return ISFS_CreateFileAsync((const u8*)absPath, attr, owner, group, others, nandCallback, block);
        } else {
            return ISFS_CreateFile((const u8*)absPath, attr, owner, group, others);
        }
    }
}

s32 NANDCreate(const char* path, u8 perm, u8 attr) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    return nandConvertErrorCode(nandCreate(path, perm, attr, NULL, FALSE, FALSE));
}

s32 NANDPrivateCreate(const char* path, u8 perm, u8 attr) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    return nandConvertErrorCode(nandCreate(path, perm, attr, NULL, FALSE, TRUE));
}

s32 NANDCreateAsync(const char* path, u8 perm, u8 attr, NANDCallback callback, NANDCommandBlock* block) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    block->callback = callback;
    return nandConvertErrorCode(nandCreate(path, perm, attr, block, TRUE, FALSE));
}

s32 NANDPrivateCreateAsync(const char* path, u8 perm, u8 attr, NANDCallback callback, NANDCommandBlock* block) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    block->callback = callback;
    return nandConvertErrorCode(nandCreate(path, perm, attr, block, TRUE, TRUE));
}

static ISFSError nandDelete(const char* path, NANDCommandBlock* block, BOOL async, BOOL privileged) {
    char absPath[NAND_MAX_PATH] = "";

    nandGenerateAbsPath(absPath, path);
    if (!privileged && nandIsPrivatePath(absPath)) {
        return ISFS_ERROR_ACCESS;
    } else if (async) {
        return ISFS_DeleteAsync((const u8*)absPath, nandCallback, block);
    } else {
        return ISFS_Delete((const u8*)absPath);
    }
}

s32 NANDDelete(const char* path) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    return nandConvertErrorCode(nandDelete(path, NULL, FALSE, FALSE));
}

s32 NANDPrivateDelete(const char* path) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    return nandConvertErrorCode(nandDelete(path, NULL, FALSE, TRUE));
}

s32 NANDDeleteAsync(const char* path, NANDCallback callback, NANDCommandBlock* block) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    block->callback = callback;
    return nandConvertErrorCode(nandDelete(path, block, TRUE, FALSE));
}

s32 NANDPrivateDeleteAsync(const char* path, NANDCallback callback, NANDCommandBlock* block) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    block->callback = callback;
    return nandConvertErrorCode(nandDelete(path, block, TRUE, TRUE));
}

s32 NANDRead(NANDFileInfo* info, void* buf, u32 length) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    return nandConvertErrorCode(ISFS_Read(info->fileDescriptor, (u8*)buf, length));
}

s32 NANDReadAsync(NANDFileInfo* info, void* buf, u32 length, NANDCallback callback, NANDCommandBlock* block) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    block->callback = callback;
    return nandConvertErrorCode(ISFS_ReadAsync(info->fileDescriptor, (u8*)buf, length, nandCallback, block));
}

s32 NANDWrite(NANDFileInfo* info, const void* buf, u32 length) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    return nandConvertErrorCode(ISFS_Write(info->fileDescriptor, (const u8*)buf, length));
}

s32 NANDWriteAsync(NANDFileInfo* info, const void* buf, u32 length, NANDCallback callback, NANDCommandBlock* block) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    block->callback = callback;
    return nandConvertErrorCode(
        ISFS_WriteAsync(info->fileDescriptor, (const u8*)buf, length, nandCallback, block));
}

static ISFSError nandSeek(IOSFd fd, s32 offset, s32 whence, NANDCommandBlock* block, BOOL async) {
    u32 isfsWhence = 0xFFFFFFFF;

    switch (whence) {
        case NAND_SEEK_SET:
            isfsWhence = ISFS_SEEK_SET;
            break;
        case NAND_SEEK_CUR:
            isfsWhence = ISFS_SEEK_CUR;
            break;
        case NAND_SEEK_END:
            isfsWhence = ISFS_SEEK_END;
            break;
        default:
            break;
    }
    if (async) {
        return ISFS_SeekAsync(fd, offset, isfsWhence, nandCallback, block);
    } else {
        return ISFS_Seek(fd, offset, isfsWhence);
    }
}

s32 NANDSeek(NANDFileInfo* info, s32 offset, s32 whence) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    return nandConvertErrorCode(nandSeek(info->fileDescriptor, offset, whence, NULL, FALSE));
}

s32 NANDSeekAsync(NANDFileInfo* info, s32 offset, s32 whence, NANDCallback callback, NANDCommandBlock* block) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    block->callback = callback;
    return nandConvertErrorCode(nandSeek(info->fileDescriptor, offset, whence, block, TRUE));
}

static ISFSError nandCreateDir(const char* path, u8 perm, u8 attr, NANDCommandBlock* block, BOOL async,
                               BOOL privileged) {
    char absPath[NAND_MAX_PATH] = "";

    nandGenerateAbsPath(absPath, path);
    if (!privileged && nandIsPrivatePath(absPath)) {
        return ISFS_ERROR_ACCESS;
    } else if (!IsPermissionValid(perm)) {
        return ISFS_ERROR_INVALID;
    } else {
        u32 owner = 0;
        u32 group = 0;
        u32 others = 0;

        nandSplitPerm(perm, &owner, &group, &others);
        if (async) {
            return ISFS_CreateDirAsync((const u8*)absPath, attr, owner, group, others, nandCallback, block);
        } else {
            return ISFS_CreateDir((const u8*)absPath, attr, owner, group, others);
        }
    }
}

s32 NANDCreateDir(const char* path, u8 perm, u8 attr) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    return nandConvertErrorCode(nandCreateDir(path, perm, attr, NULL, FALSE, FALSE));
}

s32 NANDCreateDirAsync(const char* path, u8 perm, u8 attr, NANDCallback callback, NANDCommandBlock* block) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    block->callback = callback;
    return nandConvertErrorCode(nandCreateDir(path, perm, attr, block, TRUE, FALSE));
}

s32 NANDPrivateCreateDirAsync(const char* path, u8 perm, u8 attr, NANDCallback callback, NANDCommandBlock* block) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    block->callback = callback;
    return nandConvertErrorCode(nandCreateDir(path, perm, attr, block, TRUE, TRUE));
}

static ISFSError nandMove(const char* path, const char* destDir, NANDCommandBlock* block, BOOL async, BOOL privileged) {
    char absOldPath[NAND_MAX_PATH] = "";
    char absNewPath[NAND_MAX_PATH] = "";
    char name[ISFS_MAX_NAME + 1] = "";

    nandGenerateAbsPath(absOldPath, path);
    nandGetRelativeName(name, absOldPath);
    nandGenerateAbsPath(absNewPath, destDir);
    if (strcmp(absNewPath, "/") == 0) {
        sprintf(absNewPath, "/%s", name);
    } else {
        strcat(absNewPath, "/");
        strcat(absNewPath, name);
    }

    if (!privileged && (nandIsPrivatePath(absOldPath) || nandIsPrivatePath(absNewPath))) {
        return ISFS_ERROR_ACCESS;
    } else if (async) {
        return ISFS_RenameAsync((const u8*)absOldPath, (const u8*)absNewPath, nandCallback, block);
    } else {
        return ISFS_Rename((const u8*)absOldPath, (const u8*)absNewPath);
    }
}

s32 NANDMoveAsync(const char* path, const char* destDir, NANDCallback callback, NANDCommandBlock* block) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    block->callback = callback;
    return nandConvertErrorCode(nandMove(path, destDir, block, TRUE, FALSE));
}

static ISFSError GetFileStats(IOSFd fd, u32* length, u32* pos) {
    ISFSFileStats stats __attribute__((aligned(32)));
    ISFSError result = ISFS_GetFileStats(fd, &stats);

    if (result == ISFS_ERROR_OK) {
        if (length) {
            *length = stats.size;
        }
        if (pos) {
            *pos = stats.offset;
        }
    }
    return result;
}

s32 NANDGetLength(NANDFileInfo* info, u32* length) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    return nandConvertErrorCode(GetFileStats(info->fileDescriptor, length, NULL));
}

s32 NANDTell(NANDFileInfo* info, u32* pos) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    return nandConvertErrorCode(GetFileStats(info->fileDescriptor, NULL, pos));
}

static void nandComposePerm(u8* perm, u32 owner, u32 group, u32 others) {
    u32 composed = 0;

    if (owner & NAND_ACCESS_READ) {
        composed |= NAND_PERM_OWNER_READ;
    }
    if (owner & NAND_ACCESS_WRITE) {
        composed |= NAND_PERM_OWNER_WRITE;
    }
    if (group & NAND_ACCESS_READ) {
        composed |= NAND_PERM_GROUP_READ;
    }
    if (group & NAND_ACCESS_WRITE) {
        composed |= NAND_PERM_GROUP_WRITE;
    }
    if (others & NAND_ACCESS_READ) {
        composed |= NAND_PERM_OTHERS_READ;
    }
    if (others & NAND_ACCESS_WRITE) {
        composed |= NAND_PERM_OTHERS_WRITE;
    }

    *perm = (u8)composed;
}

static void nandSplitPerm(u8 perm, u32* owner, u32* group, u32* others) {
    *owner = 0;
    *group = 0;
    *others = 0;

    if (perm & NAND_PERM_OWNER_READ) {
        *owner |= NAND_ACCESS_READ;
    }
    if (perm & NAND_PERM_OWNER_WRITE) {
        *owner |= NAND_ACCESS_WRITE;
    }
    if (perm & NAND_PERM_GROUP_READ) {
        *group |= NAND_ACCESS_READ;
    }
    if (perm & NAND_PERM_GROUP_WRITE) {
        *group |= NAND_ACCESS_WRITE;
    }
    if (perm & NAND_PERM_OTHERS_READ) {
        *others |= NAND_ACCESS_READ;
    }
    if (perm & NAND_PERM_OTHERS_WRITE) {
        *others |= NAND_ACCESS_WRITE;
    }
}

static ISFSError nandGetStatus(const char* path, NANDStatus* stat, NANDCommandBlock* block, BOOL async,
                               BOOL privileged) {
    char absPath[NAND_MAX_PATH] = "";

    nandGenerateAbsPath(absPath, path);
    if (!privileged && nandIsUnderPrivatePath(absPath)) {
        return ISFS_ERROR_ACCESS;
    } else if (async) {
        return ISFS_GetAttrAsync((const u8*)absPath, &stat->ownerId, &stat->groupId, &block->attr, &block->owner,
                                 &block->group, &block->others, nandGetStatusCallback, block);
    } else {
        u32 attr = 0;
        u32 owner = 0;
        u32 group = 0;
        u32 others = 0;
        ISFSError result =
            ISFS_GetAttr((const u8*)absPath, &stat->ownerId, &stat->groupId, &attr, &owner, &group, &others);

        if (result == ISFS_ERROR_OK) {
            nandComposePerm(&stat->permission, owner, group, others);
            stat->attribute = (u8)attr;
        }
        return result;
    }
}

static void nandGetStatusCallback(ISFSError result, void* arg) {
    NANDCommandBlock* block = (NANDCommandBlock*)arg;

    if (result == ISFS_ERROR_OK) {
        NANDStatus* stat = (NANDStatus*)block->status;

        stat->attribute = (u8)block->attr;
        nandComposePerm(&stat->permission, block->owner, block->group, block->others);
    }
    block->callback(nandConvertErrorCode(result), block);
}

s32 NANDGetStatus(const char* path, NANDStatus* stat) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    return nandConvertErrorCode(nandGetStatus(path, stat, NULL, FALSE, FALSE));
}

s32 NANDPrivateGetStatus(const char* path, NANDStatus* stat) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    return nandConvertErrorCode(nandGetStatus(path, stat, NULL, FALSE, TRUE));
}

s32 NANDPrivateGetStatusAsync(const char* path, NANDStatus* stat, NANDCallback callback, NANDCommandBlock* block) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    block->callback = callback;
    block->status = stat;
    return nandConvertErrorCode(nandGetStatus(path, stat, block, TRUE, TRUE));
}

static BOOL IsPermissionValid(u8 perm) {
    if (perm & NAND_PERM_OWNER_READ) {
        return TRUE;
    } else {
        return FALSE;
    }
}

s32 NANDGetHomeDirUsageAsync(u32* blocks, u32* inodes, NANDCallback callback, NANDCommandBlock* block) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    block->callback = callback;
    return nandConvertErrorCode(ISFS_GetUsageAsync((const u8*)nandGetHomeDir(), blocks, inodes, nandCallback, block));
}
