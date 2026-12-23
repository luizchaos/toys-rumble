#include "revolution/es.h"
#include "revolution/nand.h"
#include "revolution/nand/NANDInternal.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSError.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSReset.h"
#include "revolution/os/OSTime.h"
#include "stdio.h"
#include "string.h"
#include "wchar.h"

#define TOKEN_SIZE 128
#define MESSAGE_SIZE 128
#define SHUTDOWN_PRIORITY 255
#define SHUTDOWN_TIMEOUT 500

#define PRIVATE_DIR "/shared2"

const char* __NANDVersion = "<< RVL_SDK - NAND \trelease build: Feb 27 2009 10:05:16 (0x4302_145) >>";

typedef enum LibState {
    STATE_NOT_INITIALIZED,
    STATE_WORKING,
    STATE_INITIALIZED
} LibState;

static BOOL nandOnShutdown(BOOL final, u32 event);
static void nandShutdownCallback(ISFSError result, void* arg);
static void nandChangeDirCallback(ISFSError result, void* arg);
static void nandGetTypeCallback(ISFSError result, void* arg);

static LibState s_libState = STATE_NOT_INITIALIZED;
static char s_currentDir[NAND_MAX_PATH] __attribute__((aligned(32))) = "/";
static char s_homeDir[NAND_MAX_PATH] __attribute__((aligned(32))) = "";
static OSShutdownFunctionInfo s_shutdownFuncInfo = {nandOnShutdown, SHUTDOWN_PRIORITY};

// Removes the last component of a path
void nandRemoveTailToken(char* newPath, const char* oldPath) {
    if (oldPath[0] == '/' && oldPath[1] == '\0') {
        newPath[0] = '/';
        newPath[1] = '\0';
    } else {
        int i = 0;

        for (i = (int)strlen(oldPath) - 1; i >= 0; --i) {
            if (oldPath[i] == '/') {
                if (i != 0) {
                    strncpy(newPath, oldPath, (u32)i);
                    newPath[i] = '\0';
                    break;
                } else {
                    newPath[0] = '/';
                    newPath[1] = '\0';
                    break;
                }
            }
        }
    }
}

// Splits a path into its first component and the rest
void nandGetHeadToken(char* token, char* newPath, const char* oldPath) {
    unsigned int i = 0;

    for (i = 0; i <= strlen(oldPath); ++i) {
        if (oldPath[i] == '/') {
            strncpy(token, oldPath, i);
            token[i] = '\0';
            if (oldPath[i + 1] == '\0') {
                newPath[0] = '\0';
            } else {
                strcpy(newPath, oldPath + i + 1);
            }
            break;
        } else if (oldPath[i] == '\0') {
            strncpy(token, oldPath, i);
            token[i] = '\0';
            newPath[0] = '\0';
            break;
        }
    }
}

void nandGetRelativeName(char* name, const char* path) {
    if (strcmp("/", path) == 0) {
        strcpy(name, "");
    } else {
        int i = 0;

        for (i = (int)(strlen(path) - 1); i >= 0; --i) {
            if (path[i] == '/') {
                break;
            }
        }
        strcpy(name, path + i + 1);
    }
}

// Resolves a path against a directory, one component per call
void nandConvertPath(char* absPath, const char* dir, const char* path) {
    char token[TOKEN_SIZE];
    char rest[TOKEN_SIZE];

    if (strlen(path) == 0) {
        strcpy(absPath, dir);
        return;
    }

    nandGetHeadToken(token, rest, path);
    if (strcmp(token, ".") == 0) {
        nandConvertPath(absPath, dir, rest);
    } else if (strcmp(token, "..") == 0) {
        char newDir[TOKEN_SIZE];

        nandRemoveTailToken(newDir, dir);
        nandConvertPath(absPath, newDir, rest);
    } else if (token[0] != '\0') {
        char newDir[TOKEN_SIZE];

        if (strcmp(dir, "/") == 0) {
            sprintf(newDir, "/%s", token);
        } else {
            sprintf(newDir, "%s/%s", dir, token);
        }
        nandConvertPath(absPath, newDir, rest);
    } else {
        strcpy(absPath, dir);
    }
}

static BOOL IsRelativePath(const char* path) {
    if (path[0] == '/') {
        return FALSE;
    } else {
        return TRUE;
    }
}

BOOL nandIsPrivatePath(const char* path) {
    if (strncmp(path, PRIVATE_DIR, sizeof(PRIVATE_DIR) - 1) == 0) {
        return TRUE;
    } else {
        return FALSE;
    }
}

BOOL nandIsUnderPrivatePath(const char* path) {
    if (strncmp(path, PRIVATE_DIR "/", sizeof(PRIVATE_DIR)) == 0 && path[sizeof(PRIVATE_DIR)] != '\0') {
        return TRUE;
    } else {
        return FALSE;
    }
}

BOOL nandIsInitialized(void) {
    if (s_libState == STATE_INITIALIZED) {
        return TRUE;
    } else {
        return FALSE;
    }
}

// The release build has nothing to say about any of these
static void ReportErrorCode(ISFSError error) {
    switch (error) {
        case ISFS_ERROR_OK:
            break;
        case ISFS_ERROR_INVALID:
            break;
        case ISFS_ERROR_ACCESS:
            break;
        case ISFS_ERROR_CORRUPT:
            break;
        case ISFS_ERROR_NOTREADY:
            break;
        case ISFS_ERROR_EXISTS:
            break;
        case ISFS_ERROR_NOEXISTS:
            break;
        case ISFS_ERROR_MAXFILES:
            break;
        case ISFS_ERROR_MAXBLOCKS:
            break;
        case ISFS_ERROR_MAXFD:
            break;
        case ISFS_ERROR_MAXDEPTH:
            break;
        case ISFS_ERROR_OPENFD:
            break;
        case ISFS_ERROR_BADBLOCK:
            break;
        case ISFS_ERROR_ECC:
            break;
        case ISFS_ERROR_ECC_CRIT:
            break;
        case ISFS_ERROR_NOTEMPTY:
            break;
        case ISFS_ERROR_HMAC:
            break;
        case ISFS_ERROR_UNKNOWN:
            break;
        case ISFS_ERROR_BUSY:
            break;
        case IOS_ERROR_ACCESS:
            break;
        case IOS_ERROR_EXISTS:
            break;
        case IOS_ERROR_INTR:
            break;
        case IOS_ERROR_INVALID:
            break;
        case IOS_ERROR_MAX:
            break;
        case IOS_ERROR_NOEXISTS:
            break;
        case IOS_ERROR_QEMPTY:
            break;
        case IOS_ERROR_QFULL:
            break;
        case IOS_ERROR_UNKNOWN:
            break;
        case IOS_ERROR_NOTREADY:
            break;
        case IOS_ERROR_ECC:
            break;
        case IOS_ERROR_ECC_CRIT:
            break;
        case IOS_ERROR_BADBLOCK:
            break;
        case IOS_ERROR_INVALID_OBJTYPE:
            break;
        case IOS_ERROR_INVALID_RNG:
            break;
        case IOS_ERROR_INVALID_FLAG:
            break;
        case IOS_ERROR_INVALID_FORMAT:
            break;
        case IOS_ERROR_INVALID_VERSION:
            break;
        case IOS_ERROR_INVALID_SIGNER:
            break;
        case IOS_ERROR_FAIL_CHECKVALUE:
            break;
        case IOS_ERROR_FAIL_INTERNAL:
            break;
        case IOS_ERROR_FAIL_ALLOC:
            break;
        case IOS_ERROR_INVALID_SIZE:
            break;
    }
}

s32 nandConvertErrorCode(const ISFSError error) {
    // Pairs of an ISFS or IOS error and its NAND result
    const int ERRMAP[] = {
        ISFS_ERROR_OK, NAND_RESULT_OK,
        ISFS_ERROR_ACCESS, NAND_RESULT_ACCESS,
        ISFS_ERROR_CORRUPT, NAND_RESULT_CORRUPT,
        ISFS_ERROR_ECC_CRIT, NAND_RESULT_ECC_CRIT,
        ISFS_ERROR_EXISTS, NAND_RESULT_EXISTS,
        ISFS_ERROR_HMAC, NAND_RESULT_AUTHENTICATION,
        ISFS_ERROR_INVALID, NAND_RESULT_INVALID,
        ISFS_ERROR_MAXBLOCKS, NAND_RESULT_MAXBLOCKS,
        ISFS_ERROR_MAXFD, NAND_RESULT_MAXFD,
        ISFS_ERROR_MAXFILES, NAND_RESULT_MAXFILES,
        ISFS_ERROR_MAXDEPTH, NAND_RESULT_MAXDEPTH,
        ISFS_ERROR_NOEXISTS, NAND_RESULT_NOEXISTS,
        ISFS_ERROR_NOTEMPTY, NAND_RESULT_NOTEMPTY,
        ISFS_ERROR_NOTREADY, NAND_RESULT_UNKNOWN,
        ISFS_ERROR_OPENFD, NAND_RESULT_OPENFD,
        ISFS_ERROR_UNKNOWN, NAND_RESULT_UNKNOWN,
        ISFS_ERROR_BUSY, NAND_RESULT_BUSY,
        ISFS_ERROR_SHUTDOWN, NAND_RESULT_FATAL_ERROR,
        IOS_ERROR_ACCESS, NAND_RESULT_ACCESS,
        IOS_ERROR_EXISTS, NAND_RESULT_EXISTS,
        IOS_ERROR_INTR, NAND_RESULT_UNKNOWN,
        IOS_ERROR_INVALID, NAND_RESULT_INVALID,
        IOS_ERROR_MAX, NAND_RESULT_UNKNOWN,
        IOS_ERROR_NOEXISTS, NAND_RESULT_NOEXISTS,
        IOS_ERROR_QEMPTY, NAND_RESULT_UNKNOWN,
        IOS_ERROR_QFULL, NAND_RESULT_BUSY,
        IOS_ERROR_UNKNOWN, NAND_RESULT_UNKNOWN,
        IOS_ERROR_NOTREADY, NAND_RESULT_UNKNOWN,
        IOS_ERROR_ECC, NAND_RESULT_UNKNOWN,
        IOS_ERROR_ECC_CRIT, NAND_RESULT_ECC_CRIT,
        IOS_ERROR_BADBLOCK, NAND_RESULT_UNKNOWN,
        IOS_ERROR_INVALID_OBJTYPE, NAND_RESULT_UNKNOWN,
        IOS_ERROR_INVALID_RNG, NAND_RESULT_UNKNOWN,
        IOS_ERROR_INVALID_FLAG, NAND_RESULT_UNKNOWN,
        IOS_ERROR_INVALID_FORMAT, NAND_RESULT_UNKNOWN,
        IOS_ERROR_INVALID_VERSION, NAND_RESULT_UNKNOWN,
        IOS_ERROR_INVALID_SIGNER, NAND_RESULT_UNKNOWN,
        IOS_ERROR_FAIL_CHECKVALUE, NAND_RESULT_UNKNOWN,
        IOS_ERROR_FAIL_INTERNAL, NAND_RESULT_UNKNOWN,
        IOS_ERROR_FAIL_ALLOC, NAND_RESULT_ALLOC_FAILED,
        IOS_ERROR_INVALID_SIZE, NAND_RESULT_UNKNOWN,
    };
    int i = 0;

    if (error >= 0) {
        return error;
    }

    for (; i < sizeof(ERRMAP) / sizeof(ERRMAP[0]); i = i + 2) {
        if (ERRMAP[i] == error) {
            if (error == ISFS_ERROR_ECC_CRIT || error == ISFS_ERROR_HMAC || error == ISFS_ERROR_UNKNOWN ||
                error == IOS_ERROR_UNKNOWN || error == IOS_ERROR_ECC_CRIT) {
                char message[MESSAGE_SIZE] __attribute__((aligned(64)));

                sprintf(message, "ISFS error code: %d", error);
                NANDLoggingAddMessageAsync(NULL, message);
            }
            ReportErrorCode(error);
            return ERRMAP[i + 1];
        }
    }

    OSReport("CAUTION!  Unexpected error code [%d] was found.\n", error);
    {
        char message[MESSAGE_SIZE] __attribute__((aligned(64)));

        sprintf(message, "ISFS unexpected error code: %d", error);
        NANDLoggingAddMessageAsync(NULL, message);
    }
    ReportErrorCode(error);
    return NAND_RESULT_UNKNOWN;
}

void nandGenerateAbsPath(char* absPath, const char* path) {
    if (strlen(path) == 0) {
        strcpy(absPath, "");
    } else if (IsRelativePath(path)) {
        nandConvertPath(absPath, s_currentDir, path);
    } else {
        u32 length;

        strcpy(absPath, path);
        length = strlen(absPath);
        if (length > 0) {
            if (absPath[length - 1] == '/' && length - 1 != 0) {
                absPath[length - 1] = '\0';
            }
        }
    }
}

s32 NANDInit(void) {
    BOOL enabled = OSDisableInterrupts();

    if (s_libState == STATE_WORKING) {
        OSRestoreInterrupts(enabled);
        return NAND_RESULT_BUSY;
    } else if (s_libState == STATE_INITIALIZED) {
        OSRestoreInterrupts(enabled);
        return NAND_RESULT_OK;
    } else {
        ISFSError result;

        s_libState = STATE_WORKING;
        OSRestoreInterrupts(enabled);
        result = ISFS_OpenLib();
        if (result == ISFS_ERROR_OK) {
            s32 error;
            u64 titleId;

            error = ESP_InitLib();
            if (error == ES_ERR_OK) {
                error = ESP_GetTitleId(&titleId);
            }
            if (error == ES_ERR_OK) {
                error = ESP_GetDataDir(titleId, s_homeDir);
            }
            if (error == ES_ERR_OK) {
                strcpy(s_currentDir, s_homeDir);
            }
            ESP_CloseLib();
            if (error != ES_ERR_OK) {
                OSReport("Failed to set home directory.\n");
            }

            OSRegisterShutdownFunction(&s_shutdownFuncInfo);
            enabled = OSDisableInterrupts();
            s_libState = STATE_INITIALIZED;
            OSRestoreInterrupts(enabled);
            OSRegisterVersion(__NANDVersion);
            return NAND_RESULT_OK;
        } else {
            enabled = OSDisableInterrupts();
            s_libState = STATE_NOT_INITIALIZED;
            OSRestoreInterrupts(enabled);
            return nandConvertErrorCode(result);
        }
    }
}

static BOOL nandOnShutdown(BOOL final, u32 event) {
    if (!final) {
        if (event == OS_SHUTDOWN_EVENT_SHUTDOWN) {
            volatile BOOL done = FALSE;
            OSTime start = OSGetTime();

            ISFS_ShutdownAsync(nandShutdownCallback, (void*)&done);
            while (OSTicksToMilliseconds(OSGetTime() - start) < SHUTDOWN_TIMEOUT) {
                if (done) {
                    break;
                }
            }
        }
        return TRUE;
    } else {
        return TRUE;
    }
}

static void nandShutdownCallback(ISFSError result, void* arg) {
    *(BOOL*)arg = TRUE;
}

static ISFSError nandChangeDir(const char* path, NANDCommandBlock* block, BOOL async, BOOL privileged) {
    ISFSError error;

    if (async) {
        nandGenerateAbsPath(block->absPath, path);
        if (!privileged && nandIsPrivatePath(block->absPath)) {
            return ISFS_ERROR_ACCESS;
        }
        return ISFS_ReadDirAsync((const u8*)block->absPath, NULL, &block->count, nandChangeDirCallback, block);
    } else {
        u32 count = 0;
        char absPath[NAND_MAX_PATH] = "";

        nandGenerateAbsPath(absPath, path);
        if (!privileged && nandIsPrivatePath(absPath)) {
            return ISFS_ERROR_ACCESS;
        }
        error = ISFS_ReadDir((const u8*)absPath, NULL, &count);
        if (error == ISFS_ERROR_OK) {
            BOOL enabled = OSDisableInterrupts();

            strcpy(s_currentDir, absPath);
            OSRestoreInterrupts(enabled);
        }
        return error;
    }
}

s32 NANDChangeDir(const char* path) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    return nandConvertErrorCode(nandChangeDir(path, NULL, FALSE, FALSE));
}

static void nandChangeDirCallback(ISFSError result, void* arg) {
    NANDCommandBlock* block = (NANDCommandBlock*)arg;

    if (result == ISFS_ERROR_OK) {
        BOOL enabled = OSDisableInterrupts();

        strcpy(s_currentDir, block->absPath);
        OSRestoreInterrupts(enabled);
    }
    block->callback(nandConvertErrorCode(result), block);
}

s32 NANDGetCurrentDir(char* path) {
    BOOL enabled;

    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    enabled = OSDisableInterrupts();
    strcpy(path, s_currentDir);
    OSRestoreInterrupts(enabled);
    return NAND_RESULT_OK;
}

s32 NANDGetHomeDir(char* path) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    strcpy(path, s_homeDir);
    return NAND_RESULT_OK;
}

void nandCallback(ISFSError result, void* arg) {
    NANDCommandBlock* block = (NANDCommandBlock*)arg;

    block->callback(nandConvertErrorCode(result), block);
}

// ISFS has no call for this, but listing a path only works on directories
static ISFSError nandGetType(const char* path, u8* type, NANDCommandBlock* block, const BOOL async,
                             const BOOL privileged) {
    if (strlen(path) == 0) {
        return ISFS_ERROR_INVALID;
    }

    if (async) {
        nandGenerateAbsPath(block->absPath, path);
        if (!privileged && nandIsUnderPrivatePath(block->absPath)) {
            return ISFS_ERROR_ACCESS;
        } else {
            block->type = type;
            return ISFS_ReadDirAsync((u8*)block->absPath, NULL, &block->count, nandGetTypeCallback, block);
        }
    } else {
        char absPath[NAND_MAX_PATH] = "";

        nandGenerateAbsPath(absPath, path);
        if (!privileged && nandIsUnderPrivatePath(absPath)) {
            return ISFS_ERROR_ACCESS;
        } else {
            u32 count = 0;
            ISFSError error = ISFS_ReadDir((u8*)absPath, NULL, &count);

            if (error == ISFS_ERROR_OK || error == ISFS_ERROR_ACCESS) {
                *type = NAND_TYPE_DIR;
                error = ISFS_ERROR_OK;
            } else if (error == ISFS_ERROR_INVALID) {
                *type = NAND_TYPE_FILE;
                error = ISFS_ERROR_OK;
            }
            return error;
        }
    }
}

s32 NANDPrivateGetTypeAsync(const char* path, u8* type, NANDCallback callback, NANDCommandBlock* block) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }
    block->callback = callback;
    return nandConvertErrorCode(nandGetType(path, type, block, TRUE, TRUE));
}

static void nandGetTypeCallback(ISFSError result, void* arg) {
    NANDCommandBlock* block = (NANDCommandBlock*)arg;

    if (result == ISFS_ERROR_OK || result == ISFS_ERROR_ACCESS) {
        *block->type = NAND_TYPE_DIR;
        result = ISFS_ERROR_OK;
    } else if (result == ISFS_ERROR_INVALID) {
        *block->type = NAND_TYPE_FILE;
        result = ISFS_ERROR_OK;
    }
    block->callback(nandConvertErrorCode(result), block);
}

const char* nandGetHomeDir(void) {
    return s_homeDir;
}

void NANDInitBanner(NANDBanner* banner, const u32 flags, const u16* title, const u16* comment) {
    memset(banner, 0, sizeof(NANDBanner));
    banner->magic = NAND_BANNER_MAGIC;
    banner->flags = flags;

    if (wcscmp(title, L"") == 0) {
        wcsncpy(banner->title[0], L" ", NAND_BANNER_TITLE_LENGTH);
    } else {
        wcsncpy(banner->title[0], title, NAND_BANNER_TITLE_LENGTH);
    }
    if (wcscmp(comment, L"") == 0) {
        wcsncpy(banner->title[1], L" ", NAND_BANNER_TITLE_LENGTH);
    } else {
        wcsncpy(banner->title[1], comment, NAND_BANNER_TITLE_LENGTH);
    }
}
