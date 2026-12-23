#include "revolution/nand.h"

#include "revolution/nand/NANDInternal.h"

// NANDFileInfo::stage
#define STAGE_OPEN 2
#define STAGE_CLOSED 7

static void nandOpenCallback(ISFSError result, void* arg);
static void nandCloseCallback(ISFSError result, void* arg);

static IOSFd nandOpen(const char* path, const u8 accType, NANDCommandBlock* block, const BOOL async,
                      const BOOL privileged) {
    IOSFd fd;
    char absPath[NAND_MAX_PATH] = "";
    u32 access = 0;

    nandGenerateAbsPath(absPath, path);
    if (!privileged && nandIsPrivatePath(absPath)) {
        return ISFS_ERROR_ACCESS;
    } else {
        switch (accType) {
            case NAND_ACCESS_RW:
                access = NAND_ACCESS_RW;
                break;
            case NAND_ACCESS_READ:
                access = NAND_ACCESS_READ;
                break;
            case NAND_ACCESS_WRITE:
                access = NAND_ACCESS_WRITE;
                break;
            default:
                break;
        }
        if (async) {
            fd = ISFS_OpenAsync((const u8*)absPath, access, nandOpenCallback, block);
        } else {
            fd = ISFS_Open((const u8*)absPath, access);
        }
        return fd;
    }
}

s32 NANDOpen(const char* path, NANDFileInfo* info, const u8 accType) {
    IOSFd fd;

    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }

    fd = nandOpen(path, accType, NULL, FALSE, FALSE);
    if (fd >= 0) {
        info->fileDescriptor = fd;
        info->mark = NAND_MARK_OPEN;
        return NAND_RESULT_OK;
    } else {
        return nandConvertErrorCode(fd);
    }
}

s32 NANDPrivateOpen(const char* path, NANDFileInfo* info, const u8 accType) {
    IOSFd fd;

    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }

    fd = nandOpen(path, accType, NULL, FALSE, TRUE);
    if (fd >= 0) {
        info->fileDescriptor = fd;
        info->mark = NAND_MARK_OPEN;
        return NAND_RESULT_OK;
    } else {
        return nandConvertErrorCode(fd);
    }
}

s32 NANDOpenAsync(const char* path, NANDFileInfo* info, const u8 accType, NANDCallback callback,
                  NANDCommandBlock* block) {
    IOSFd fd;

    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }

    block->callback = callback;
    block->fileInfo = info;
    fd = nandOpen(path, accType, block, TRUE, FALSE);
    return nandConvertErrorCode(fd);
}

s32 NANDPrivateOpenAsync(const char* path, NANDFileInfo* info, const u8 accType, NANDCallback callback,
                         NANDCommandBlock* block) {
    IOSFd fd;

    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }

    block->callback = callback;
    block->fileInfo = info;
    fd = nandOpen(path, accType, block, TRUE, TRUE);
    return nandConvertErrorCode(fd);
}

static void nandOpenCallback(ISFSError result, void* arg) {
    NANDCommandBlock* block = (NANDCommandBlock*)arg;

    if (result >= 0) {
        ((NANDFileInfo*)block->fileInfo)->fileDescriptor = result;
        ((NANDFileInfo*)block->fileInfo)->stage = STAGE_OPEN;
        ((NANDFileInfo*)block->fileInfo)->mark = NAND_MARK_OPEN;
        block->callback(NAND_RESULT_OK, block);
    } else {
        block->callback(nandConvertErrorCode(result), block);
    }
}

s32 NANDClose(NANDFileInfo* info) {
    ISFSError error;

    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    if (info->mark != NAND_MARK_OPEN) {
        return NAND_RESULT_INVALID;
    }

    error = ISFS_Close(info->fileDescriptor);
    if (error == ISFS_ERROR_OK) {
        info->mark = NAND_MARK_CLOSED;
    }
    return nandConvertErrorCode(error);
}

s32 NANDCloseAsync(NANDFileInfo* info, NANDCallback callback, NANDCommandBlock* block) {
    ISFSError error;

    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    if (info->mark != NAND_MARK_OPEN) {
        return NAND_RESULT_INVALID;
    }

    block->callback = callback;
    block->fileInfo = info;
    error = ISFS_CloseAsync(info->fileDescriptor, nandCloseCallback, block);
    return nandConvertErrorCode(error);
}

static void nandCloseCallback(ISFSError result, void* arg) {
    NANDCommandBlock* block = (NANDCommandBlock*)arg;

    if (result == ISFS_ERROR_OK) {
        ((NANDFileInfo*)block->fileInfo)->stage = STAGE_CLOSED;
        ((NANDFileInfo*)block->fileInfo)->mark = NAND_MARK_CLOSED;
    }
    block->callback(nandConvertErrorCode(result), block);
}
