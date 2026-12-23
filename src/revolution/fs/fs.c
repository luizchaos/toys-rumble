#include "revolution/fs.h"
#include "revolution/ipc.h"
#include "revolution/os.h"
#include "string.h"

// Calls to the NAND file system of IOS. Each call borrows a context from a small heap in the IPC arena.

#define MAX_PATH 64
#define CONTEXT_COUNT 17
#define BUFFER_SIZE 256

#define ISFS_IOCTL_CREATE_DIR 3
#define ISFS_IOCTL_READ_DIR 4
#define ISFS_IOCTL_GET_ATTR 6
#define ISFS_IOCTL_DELETE 7
#define ISFS_IOCTL_RENAME 8
#define ISFS_IOCTL_CREATE_FILE 9
#define ISFS_IOCTL_GET_FILE_STATS 11
#define ISFS_IOCTL_GET_USAGE 12
#define ISFS_IOCTL_SHUTDOWN 13

#define ROUND_UP(x) (((u32)(x) + 31) & ~(u32)31)
#define IS_UNALIGNED(ptr) ((u32)(ptr)&31)
#define IS_TOO_LONG(path, length) (((length) = strnlen(path, MAX_PATH)) == MAX_PATH)

// What the reply of an asynchronous call has to be copied to.
typedef enum ISFSReply {
    REPLY_NONE,
    REPLY_STATS,
    REPLY_READ_DIR,
    REPLY_ATTR,
    REPLY_USAGE,
    REPLY_FILE_STATS
} ISFSReply;

typedef struct ISFSAttrArgs {
    u32 ownerId;
    u16 groupId;
    u8 path[MAX_PATH];
    u8 owner;
    u8 group;
    u8 others;
    u8 attr;
} ISFSAttrArgs;

typedef struct ISFSRenameArgs {
    u8 from[MAX_PATH];
    u8 to[MAX_PATH];
} ISFSRenameArgs;

typedef struct ISFSAttrOut {
    u32* ownerId;
    u16* groupId;
    u32* attr;
    u32* owner;
    u32* group;
    u32* others;
} ISFSAttrOut;

typedef struct ISFSUsageOut {
    u32* blocks;
    u32* inodes;
} ISFSUsageOut;

typedef struct ISFSContext {
    u8 buf[ROUND_UP(BUFFER_SIZE)] __attribute__((aligned(32)));
    ISFSCallback callback;
    void* arg;
    u32 reply;
    union {
        ISFSStats* stats;
        ISFSFileStats* fileStats;
        u32* count;
        ISFSAttrOut attr;
        ISFSUsageOut usage;
    } out;
} ISFSContext;

static IOSFd __fsFd = -1;
static u32 __fsInitialized = FALSE;
static char* __devfs = NULL;
static IOSHeapId hId;
static s32 _asynCnt = 0;

static inline void FreeContext(ISFSContext* context) {
    if (context != NULL) {
        iosFree(hId, context);
    }
}

ISFSError ISFS_OpenLib(void) {
    ISFSError result = ISFS_ERROR_OK;
    static void *lo = NULL, *hi = NULL;
    ISFSContext* contexts = NULL;

    if (!__fsInitialized) {
        lo = IPCGetBufferLo();
        hi = IPCGetBufferHi();
    }

    __devfs = (char*)ROUND_UP(lo);
    if (!__fsInitialized && (u32)__devfs + ROUND_UP(MAX_PATH) > (u32)hi) {
        OSReport("APP ERROR: Not enough IPC arena\n");
        result = IOS_ERROR_FAIL_ALLOC;
        goto out;
    }
    strcpy(__devfs, "/dev/fs");
    __fsFd = IOS_Open(__devfs, IOS_OPEN_NONE);
    if (__fsFd < 0) {
        result = __fsFd;
        goto out;
    }

    // The path is no longer needed, so the heap takes its place
    contexts = (ISFSContext*)__devfs;
    if (!__fsInitialized && (u32)contexts + CONTEXT_COUNT * ROUND_UP(sizeof(ISFSContext)) > (u32)hi) {
        OSReport("APP ERROR: Not enough IPC arena\n");
        result = IOS_ERROR_FAIL_ALLOC;
        goto out;
    }
    if (!__fsInitialized) {
        IPCSetBufferLo((void*)((u32)contexts + CONTEXT_COUNT * ROUND_UP(sizeof(ISFSContext))));
        __fsInitialized = TRUE;
    }
    hId = iosCreateHeap(contexts, CONTEXT_COUNT * ROUND_UP(sizeof(ISFSContext)));
    if (hId < 0) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto out;
    }

out:
    return result;
}

static IOSError _FSGetStatsCb(IOSError result, void* arg) {
    ISFSContext* context = arg;

    if (result == IOS_ERROR_OK) {
        memcpy(context->out.stats, context->buf, sizeof(*context->out.stats));
    }
    return ISFS_ERROR_OK;
}

static IOSError _FSReadDirCb(IOSError result, void* arg) {
    ISFSContext* context = arg;

    if (result == IOS_ERROR_OK) {
        IOSIoVector* vectors = (IOSIoVector*)context->buf;
        u8* data = (u8*)ROUND_UP(&vectors[4]);

        data = (u8*)ROUND_UP(data + MAX_PATH);
        *context->out.count = *(u32*)data;
    }
    return ISFS_ERROR_OK;
}

static IOSError _FSGetAttrCb(IOSError result, void* arg) {
    if (result == IOS_ERROR_OK) {
        ISFSContext* context = arg;
        ISFSAttrArgs* args = (ISFSAttrArgs*)ROUND_UP(context->buf + MAX_PATH);

        *context->out.attr.ownerId = args->ownerId;
        *context->out.attr.groupId = args->groupId;
        *context->out.attr.attr = args->attr;
        *context->out.attr.owner = args->owner;
        *context->out.attr.group = args->group;
        *context->out.attr.others = args->others;
    }
    return ISFS_ERROR_OK;
}

static IOSError _FSGetUsageCb(IOSError result, void* arg) {
    ISFSContext* context = arg;

    if (result == IOS_ERROR_OK) {
        IOSIoVector* vectors = (IOSIoVector*)context->buf;
        u8* data = (u8*)ROUND_UP(&vectors[4]);

        data = (u8*)ROUND_UP(data + MAX_PATH);
        *context->out.usage.blocks = *(u32*)data;
        data = (u8*)ROUND_UP(data + sizeof(u32));
        *context->out.usage.inodes = *(u32*)data;
    }
    return ISFS_ERROR_OK;
}

static IOSError _FSGetFileStatsCb(IOSError result, void* arg) {
    ISFSContext* context = arg;

    if (result == IOS_ERROR_OK) {
        memcpy(context->out.fileStats, context->buf, sizeof(*context->out.fileStats));
    }
    return ISFS_ERROR_OK;
}

static IOSError _isfsFuncCb(IOSError result, void* arg) {
    ISFSContext* context = arg;

    if (result >= 0) {
        switch (context->reply) {
        case REPLY_STATS:
            _FSGetStatsCb(result, arg);
            break;
        case REPLY_READ_DIR:
            _FSReadDirCb(result, arg);
            break;
        case REPLY_ATTR:
            _FSGetAttrCb(result, arg);
            break;
        case REPLY_USAGE:
            _FSGetUsageCb(result, arg);
            break;
        case REPLY_FILE_STATS:
            _FSGetFileStatsCb(result, arg);
            break;
        default:
            break;
        }
    }

    _asynCnt = 0;
    if (context->callback) {
        context->callback(result, context->arg);
    }
    if (arg) {
        iosFree(hId, arg);
    }
    return result;
}

ISFSError ISFS_CreateDir(const u8* path, u32 attr, u32 owner, u32 group, u32 others) {
    ISFSError result = ISFS_ERROR_OK;
    ISFSAttrArgs* args;
    u32 length;
    ISFSContext* context = NULL;

    if (path == NULL || __fsFd < 0 || IS_TOO_LONG(path, length)) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto out;
    }

    args = (ISFSAttrArgs*)context->buf;
    memcpy(args->path, path, length + 1);
    args->attr = attr;
    args->owner = owner;
    args->group = group;
    args->others = others;
    result = IOS_Ioctl(__fsFd, ISFS_IOCTL_CREATE_DIR, args, sizeof(*args), NULL, 0);

out:
    if (context != NULL) {
        FreeContext(context);
    }
    return result;
}

ISFSError ISFS_CreateDirAsync(const u8* path, u32 attr, u32 owner, u32 group, u32 others, ISFSCallback callback,
                              void* arg) {
    ISFSError result = ISFS_ERROR_OK;
    ISFSAttrArgs* args;
    u32 length;
    ISFSContext* context;

    if (path == NULL || __fsFd < 0 || IS_TOO_LONG(path, length)) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = ISFS_ERROR_BUSY;
        goto out;
    }

    context->callback = callback;
    context->arg = arg;
    context->reply = REPLY_NONE;

    args = (ISFSAttrArgs*)context->buf;
    memcpy(args->path, path, length + 1);
    args->attr = attr;
    args->owner = owner;
    args->group = group;
    args->others = others;
    result = IOS_IoctlAsync(__fsFd, ISFS_IOCTL_CREATE_DIR, args, sizeof(*args), NULL, 0, _isfsFuncCb, context);

out:
    return result;
}

ISFSError ISFS_ReadDir(const u8* path, u8* names, u32* count) {
    ISFSError result = ISFS_ERROR_OK;
    IOSIoVector* vectors;
    u32 length, inCount, outCount;
    u32* countArg;
    u8* pathArg;
    ISFSContext* context = NULL;

    if (path == NULL || count == NULL || __fsFd < 0 || IS_UNALIGNED(names) || IS_TOO_LONG(path, length)) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto out;
    }

    vectors = (IOSIoVector*)context->buf;
    pathArg = (u8*)ROUND_UP(&vectors[4]);
    memcpy(pathArg, path, length + 1);
    vectors[0].base = pathArg;
    vectors[0].length = MAX_PATH;
    countArg = (u32*)ROUND_UP(pathArg + MAX_PATH);
    vectors[1].base = countArg;
    vectors[1].length = sizeof(*countArg);
    if (names != NULL) {
        inCount = 2;
        outCount = 2;
        *countArg = *count;
        vectors[2].base = names;
        vectors[2].length = *count * (ISFS_MAX_NAME + 1);
        vectors[3].base = countArg;
        vectors[3].length = sizeof(*countArg);
    } else {
        inCount = 1;
        outCount = 1;
    }
    result = IOS_Ioctlv(__fsFd, ISFS_IOCTL_READ_DIR, inCount, outCount, vectors);
    if (result != ISFS_ERROR_OK) {
        goto out;
    }
    *count = *countArg;

out:
    if (context != NULL) {
        FreeContext(context);
    }
    return result;
}

ISFSError ISFS_ReadDirAsync(const u8* path, u8* names, u32* count, ISFSCallback callback, void* arg) {
    ISFSError result = ISFS_ERROR_OK;
    IOSIoVector* vectors;
    u32 length, inCount, outCount;
    u32* countArg;
    ISFSContext* context;
    u8* pathArg;

    if (path == NULL || count == NULL || __fsFd < 0 || IS_UNALIGNED(names) || IS_TOO_LONG(path, length)) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = ISFS_ERROR_BUSY;
        goto out;
    }

    context->callback = callback;
    context->arg = arg;
    context->reply = REPLY_READ_DIR;
    context->out.count = count;

    vectors = (IOSIoVector*)context->buf;
    pathArg = (u8*)ROUND_UP(&vectors[4]);
    memcpy(pathArg, path, length + 1);
    vectors[0].base = pathArg;
    vectors[0].length = MAX_PATH;
    countArg = (u32*)ROUND_UP(pathArg + MAX_PATH);
    vectors[1].base = countArg;
    vectors[1].length = sizeof(*countArg);
    if (names != NULL) {
        inCount = 2;
        outCount = 2;
        *countArg = *count;
        vectors[2].base = names;
        vectors[2].length = *count * (ISFS_MAX_NAME + 1);
        vectors[3].base = countArg;
        vectors[3].length = sizeof(*countArg);
    } else {
        inCount = 1;
        outCount = 1;
    }
    result = IOS_IoctlvAsync(__fsFd, ISFS_IOCTL_READ_DIR, inCount, outCount, vectors, _isfsFuncCb, context);

out:
    return result;
}

ISFSError ISFS_GetAttr(const u8* path, u32* ownerId, u16* groupId, u32* attr, u32* owner, u32* group, u32* others) {
    ISFSError result = ISFS_ERROR_OK;
    ISFSAttrArgs* args;
    u8* pathArg;
    u32 length;
    ISFSContext* context = NULL;

    if (path == NULL || __fsFd < 0 || IS_TOO_LONG(path, length) || ownerId == NULL || groupId == NULL || attr == NULL ||
        owner == NULL || group == NULL || others == NULL) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto out;
    }

    pathArg = context->buf;
    memcpy(pathArg, path, length + 1);
    args = (ISFSAttrArgs*)ROUND_UP(pathArg + MAX_PATH);
    result = IOS_Ioctl(__fsFd, ISFS_IOCTL_GET_ATTR, pathArg, MAX_PATH, args, sizeof(*args));
    if (result != ISFS_ERROR_OK) {
        goto out;
    }
    *ownerId = args->ownerId;
    *groupId = args->groupId;
    *attr = args->attr;
    *owner = args->owner;
    *group = args->group;
    *others = args->others;

out:
    if (context != NULL) {
        FreeContext(context);
    }
    return result;
}

ISFSError ISFS_GetAttrAsync(const u8* path, u32* ownerId, u16* groupId, u32* attr, u32* owner, u32* group, u32* others,
                            ISFSCallback callback, void* arg) {
    ISFSError result = ISFS_ERROR_OK;
    ISFSAttrArgs* args;
    u8* pathArg;
    u32 length;
    ISFSContext* context;

    if (path == NULL || __fsFd < 0 || IS_TOO_LONG(path, length) || ownerId == NULL || groupId == NULL || attr == NULL ||
        owner == NULL || group == NULL || others == NULL) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = ISFS_ERROR_BUSY;
        goto out;
    }

    context->out.attr.ownerId = ownerId;
    context->out.attr.groupId = groupId;
    context->out.attr.attr = attr;
    context->out.attr.owner = owner;
    context->out.attr.group = group;
    context->out.attr.others = others;
    context->callback = callback;
    context->arg = arg;
    context->reply = REPLY_ATTR;

    pathArg = context->buf;
    memcpy(pathArg, path, length + 1);
    args = (ISFSAttrArgs*)ROUND_UP(pathArg + MAX_PATH);
    result = IOS_IoctlAsync(__fsFd, ISFS_IOCTL_GET_ATTR, pathArg, MAX_PATH, args, sizeof(*args), _isfsFuncCb, context);

out:
    return result;
}

ISFSError ISFS_Delete(const u8* path) {
    ISFSError result = ISFS_ERROR_OK;
    u32 length;
    ISFSContext* context = NULL;

    if (path == NULL || __fsFd < 0 || IS_TOO_LONG(path, length)) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto out;
    }

    memcpy(context->buf, path, length + 1);
    result = IOS_Ioctl(__fsFd, ISFS_IOCTL_DELETE, context->buf, MAX_PATH, NULL, 0);

out:
    if (context != NULL) {
        FreeContext(context);
    }
    return result;
}

ISFSError ISFS_DeleteAsync(const u8* path, ISFSCallback callback, void* arg) {
    ISFSError result = ISFS_ERROR_OK;
    u32 length;
    ISFSContext* context;

    if (path == NULL || __fsFd < 0 || IS_TOO_LONG(path, length)) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = ISFS_ERROR_BUSY;
        goto out;
    }

    memcpy(context->buf, path, length + 1);
    context->callback = callback;
    context->arg = arg;
    context->reply = REPLY_NONE;
    result = IOS_IoctlAsync(__fsFd, ISFS_IOCTL_DELETE, context->buf, MAX_PATH, NULL, 0, _isfsFuncCb, context);

out:
    return result;
}

ISFSError ISFS_Rename(const u8* from, const u8* to) {
    ISFSError result = ISFS_ERROR_OK;
    ISFSRenameArgs* args;
    u32 fromLength, toLength;
    ISFSContext* context = NULL;

    if (from == NULL || to == NULL || __fsFd < 0 || IS_TOO_LONG(from, fromLength) || IS_TOO_LONG(to, toLength)) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto out;
    }

    args = (ISFSRenameArgs*)context->buf;
    memcpy(args->from, from, fromLength + 1);
    memcpy(args->to, to, toLength + 1);
    result = IOS_Ioctl(__fsFd, ISFS_IOCTL_RENAME, args, sizeof(*args), NULL, 0);

out:
    if (context != NULL) {
        FreeContext(context);
    }
    return result;
}

ISFSError ISFS_RenameAsync(const u8* from, const u8* to, ISFSCallback callback, void* arg) {
    ISFSError result = ISFS_ERROR_OK;
    ISFSRenameArgs* args;
    u32 fromLength, toLength;
    ISFSContext* context;

    if (from == NULL || to == NULL || __fsFd < 0 || IS_TOO_LONG(from, fromLength) || IS_TOO_LONG(to, toLength)) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = ISFS_ERROR_BUSY;
        goto out;
    }

    context->callback = callback;
    context->arg = arg;
    context->reply = REPLY_NONE;

    args = (ISFSRenameArgs*)context->buf;
    memcpy(args->from, from, fromLength + 1);
    memcpy(args->to, to, toLength + 1);
    result = IOS_IoctlAsync(__fsFd, ISFS_IOCTL_RENAME, args, sizeof(*args), NULL, 0, _isfsFuncCb, context);

out:
    return result;
}

ISFSError ISFS_GetUsage(const u8* path, u32* blocks, u32* inodes) {
    ISFSError result = ISFS_ERROR_OK;
    IOSIoVector* vectors;
    u32 length;
    u32 *blocksArg, *inodesArg;
    u8* pathArg;
    ISFSContext* context = NULL;

    if (path == NULL || __fsFd < 0 || blocks == NULL || inodes == NULL || IS_TOO_LONG(path, length)) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto out;
    }

    vectors = (IOSIoVector*)context->buf;
    pathArg = (u8*)ROUND_UP(&vectors[3]);
    memcpy(pathArg, path, length + 1);
    vectors[0].base = pathArg;
    vectors[0].length = MAX_PATH;
    blocksArg = (u32*)ROUND_UP(pathArg + MAX_PATH);
    inodesArg = (u32*)ROUND_UP((u32)blocksArg + sizeof(*blocksArg));
    vectors[1].base = blocksArg;
    vectors[1].length = sizeof(*blocksArg);
    vectors[2].base = inodesArg;
    vectors[2].length = sizeof(*inodesArg);
    result = IOS_Ioctlv(__fsFd, ISFS_IOCTL_GET_USAGE, 1, 2, vectors);
    if (result != ISFS_ERROR_OK) {
        goto out;
    }
    *blocks = *blocksArg;
    *inodes = *inodesArg;

out:
    if (context != NULL) {
        FreeContext(context);
    }
    return result;
}

ISFSError ISFS_GetUsageAsync(const u8* path, u32* blocks, u32* inodes, ISFSCallback callback, void* arg) {
    ISFSError result = ISFS_ERROR_OK;
    IOSIoVector* vectors;
    u32 length;
    u32 *blocksArg, *inodesArg;
    ISFSContext* context;
    u8* pathArg;

    if (path == NULL || __fsFd < 0 || blocks == NULL || inodes == NULL || IS_TOO_LONG(path, length)) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = ISFS_ERROR_BUSY;
        goto out;
    }

    context->callback = callback;
    context->arg = arg;
    context->reply = REPLY_USAGE;
    context->out.usage.blocks = blocks;
    context->out.usage.inodes = inodes;

    vectors = (IOSIoVector*)context->buf;
    pathArg = (u8*)ROUND_UP(&vectors[3]);
    memcpy(pathArg, path, length + 1);
    vectors[0].base = pathArg;
    vectors[0].length = MAX_PATH;
    blocksArg = (u32*)ROUND_UP(pathArg + MAX_PATH);
    inodesArg = (u32*)ROUND_UP((u32)blocksArg + sizeof(*blocksArg));
    vectors[1].base = blocksArg;
    vectors[1].length = sizeof(*blocksArg);
    vectors[2].base = inodesArg;
    vectors[2].length = sizeof(*inodesArg);
    result = IOS_IoctlvAsync(__fsFd, ISFS_IOCTL_GET_USAGE, 1, 2, vectors, _isfsFuncCb, context);

out:
    return result;
}

ISFSError ISFS_CreateFile(const u8* path, u32 attr, u32 owner, u32 group, u32 others) {
    ISFSError result = ISFS_ERROR_OK;
    ISFSAttrArgs* args;
    u32 length;
    ISFSContext* context = NULL;

    if (path == NULL || __fsFd < 0 || IS_TOO_LONG(path, length)) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto out;
    }

    args = (ISFSAttrArgs*)context->buf;
    memcpy(args->path, path, length + 1);
    args->attr = attr;
    args->owner = owner;
    args->group = group;
    args->others = others;
    result = IOS_Ioctl(__fsFd, ISFS_IOCTL_CREATE_FILE, args, sizeof(*args), NULL, 0);

out:
    if (context != NULL) {
        FreeContext(context);
    }
    return result;
}

ISFSError ISFS_CreateFileAsync(const u8* path, u32 attr, u32 owner, u32 group, u32 others, ISFSCallback callback,
                               void* arg) {
    ISFSError result = ISFS_ERROR_OK;
    ISFSAttrArgs* args;
    u32 length;
    ISFSContext* context;

    if (path == NULL || __fsFd < 0 || IS_TOO_LONG(path, length)) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = ISFS_ERROR_BUSY;
        goto out;
    }

    context->callback = callback;
    context->arg = arg;
    context->reply = REPLY_NONE;

    args = (ISFSAttrArgs*)context->buf;
    memcpy(args->path, path, length + 1);
    args->attr = attr;
    args->owner = owner;
    args->group = group;
    args->others = others;
    result = IOS_IoctlAsync(__fsFd, ISFS_IOCTL_CREATE_FILE, args, sizeof(*args), NULL, 0, _isfsFuncCb, context);

out:
    return result;
}

IOSFd ISFS_Open(const u8* path, u32 access) {
    ISFSError result = ISFS_ERROR_OK;
    u32 length;
    ISFSContext* context = NULL;

    if (path == NULL || IS_TOO_LONG(path, length)) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto out;
    }

    memcpy(context->buf, path, length + 1);
    result = IOS_Open((const char*)context->buf, access);

out:
    if (context != NULL) {
        FreeContext(context);
    }
    return result;
}

ISFSError ISFS_OpenAsync(const u8* path, u32 access, ISFSCallback callback, void* arg) {
    ISFSError result = ISFS_ERROR_OK;
    u32 length;
    ISFSContext* context;

    if (path == NULL || IS_TOO_LONG(path, length)) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = ISFS_ERROR_BUSY;
        goto out;
    }

    context->callback = callback;
    context->arg = arg;
    context->reply = REPLY_NONE;

    memcpy(context->buf, path, length + 1);
    result = IOS_OpenAsync((const char*)context->buf, access, _isfsFuncCb, context);

out:
    return result;
}

ISFSError ISFS_GetFileStats(IOSFd fd, ISFSFileStats* stats) {
    ISFSError result = ISFS_ERROR_OK;
    ISFSContext* context = NULL;

    if (stats == NULL || IS_UNALIGNED(stats)) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto out;
    }

    result = IOS_Ioctl(fd, ISFS_IOCTL_GET_FILE_STATS, NULL, 0, context->buf, sizeof(*stats));
    if (result != ISFS_ERROR_OK) {
        goto out;
    }
    memcpy(stats, context->buf, sizeof(*stats));

out:
    if (context != NULL) {
        FreeContext(context);
    }
    return result;
}

ISFSError ISFS_GetFileStatsAsync(IOSFd fd, ISFSFileStats* stats, ISFSCallback callback, void* arg) {
    ISFSError result = ISFS_ERROR_OK;
    ISFSContext* context;

    if (stats == NULL || IS_UNALIGNED(stats)) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = ISFS_ERROR_BUSY;
        goto out;
    }

    context->callback = callback;
    context->arg = arg;
    context->reply = REPLY_FILE_STATS;
    context->out.fileStats = stats;

    result = IOS_IoctlAsync(fd, ISFS_IOCTL_GET_FILE_STATS, NULL, 0, context->buf, sizeof(*stats), _isfsFuncCb, context);

out:
    return result;
}

ISFSError ISFS_Seek(IOSFd fd, s32 offset, u32 whence) {
    return IOS_Seek(fd, offset, whence);
}

ISFSError ISFS_SeekAsync(IOSFd fd, s32 offset, u32 whence, ISFSCallback callback, void* arg) {
    ISFSError result = ISFS_ERROR_OK;
    ISFSContext* context;

    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = ISFS_ERROR_BUSY;
        goto out;
    }

    context->callback = callback;
    context->arg = arg;
    context->reply = REPLY_NONE;
    result = IOS_SeekAsync(fd, offset, whence, _isfsFuncCb, context);

out:
    return result;
}

ISFSError ISFS_Read(IOSFd fd, u8* buf, u32 length) {
    if (buf == NULL || IS_UNALIGNED(buf)) {
        return ISFS_ERROR_INVALID;
    }
    return IOS_Read(fd, buf, length);
}

ISFSError ISFS_ReadAsync(IOSFd fd, u8* buf, u32 length, ISFSCallback callback, void* arg) {
    ISFSError result = ISFS_ERROR_OK;
    ISFSContext* context;

    if (buf == NULL || IS_UNALIGNED(buf)) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = ISFS_ERROR_BUSY;
        goto out;
    }

    context->callback = callback;
    context->arg = arg;
    context->reply = REPLY_NONE;
    result = IOS_ReadAsync(fd, buf, length, _isfsFuncCb, context);

out:
    return result;
}

ISFSError ISFS_Write(IOSFd fd, const u8* buf, u32 length) {
    if (buf == NULL || IS_UNALIGNED(buf)) {
        return ISFS_ERROR_INVALID;
    }
    return IOS_Write(fd, (void*)buf, length);
}

ISFSError ISFS_WriteAsync(IOSFd fd, const u8* buf, u32 length, ISFSCallback callback, void* arg) {
    ISFSError result = ISFS_ERROR_OK;
    ISFSContext* context;

    if (buf == NULL || IS_UNALIGNED(buf)) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }
    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = ISFS_ERROR_BUSY;
        goto out;
    }

    context->callback = callback;
    context->arg = arg;
    context->reply = REPLY_NONE;
    result = IOS_WriteAsync(fd, (void*)buf, length, _isfsFuncCb, context);

out:
    return result;
}

ISFSError ISFS_Close(IOSFd fd) {
    return IOS_Close(fd);
}

ISFSError ISFS_CloseAsync(IOSFd fd, ISFSCallback callback, void* arg) {
    ISFSError result = ISFS_ERROR_OK;
    ISFSContext* context;

    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (context == NULL) {
        result = ISFS_ERROR_BUSY;
        goto out;
    }

    context->callback = callback;
    context->arg = arg;
    context->reply = REPLY_NONE;
    result = IOS_CloseAsync(fd, _isfsFuncCb, context);

out:
    return result;
}

ISFSError ISFS_ShutdownAsync(ISFSCallback callback, void* arg) {
    ISFSContext* context;
    ISFSError result = ISFS_ERROR_OK;

    context = iosAllocAligned(hId, sizeof(*context), 32);
    if (__fsFd < 0) {
        result = ISFS_ERROR_INVALID;
        goto out;
    }

    context->callback = callback;
    context->arg = arg;
    context->reply = REPLY_NONE;
    result = IOS_IoctlAsync(__fsFd, ISFS_IOCTL_SHUTDOWN, NULL, 0, NULL, 0, _isfsFuncCb, context);

out:
    return result;
}
