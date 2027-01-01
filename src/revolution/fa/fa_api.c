#include "revolution/fa_system.h"
#include <string.h>

// The functions of the library give -1 for an error. The ones that end in Async only ask another thread to do it:
// then the callback gets the result.

#define RESULT_ERROR (-1)
#define RESULT_PARAM (-2)
#define RESULT_QUEUE (-3)

FaDisk* gFaOpenDisks[FA_MAX_DISKS];
FaPartition* gFaOpenPartitions[FA_MAX_DISKS];
FaDriveCallback gFaDriveCallbacks[6];

static FaDiskSetup sSetups[3] = {
    {FaSdGetDriver, 0},
    {FaUsbGetDriver, 0},
    {FaNandGetDriver, 0},
};
static FaDiskSetup* sDevices = sSetups;
#pragma force_active on
s32 gFaDeviceCount = 3;
#pragma force_active reset
static const char* sVersion = "<< RVL_SDK - FA \trelease build: Mar  4 2009 15:07:30 (0x4302_145) >>";

static s32 sIsManagerReady;
static s32 sIsInitializing;
static s32 sIsLibraryReady;

static inline FaRequest* GetRequest(FACommandBlock* block) {
    return (FaRequest*)block->work;
}

s32 FAAttachAsync(u8 device, s8* nandPath, u32 nandSize, FADrvTbl* drivers, FACallback callback,
                  FACommandBlock* block) {
    FaDisk* disk;
    s32 result;
    FaRequest* request = GetRequest(block);
    if (device >= FA_DEVICE_COUNT) {
        return RESULT_PARAM;
    }
    if (device == FA_DEVICE_NAND && nandPath == NULL) {
        return RESULT_PARAM;
    }
    if (device == FA_DEVICE_USER && drivers->partition == NULL) {
        return RESULT_PARAM;
    }
    if (device <= FA_DEVICE_NAND) {
        if (FaManagerOpenDisk(&sDevices[device], &disk) != 0) {
            return RESULT_ERROR;
        }
        if (FaManagerOpenPartition(disk, 0, (FaPartition**)&drivers->partition) != 0) {
            return RESULT_ERROR;
        }
    }
    if (device == FA_DEVICE_NAND) {
        memcpy(block->nandPath, nandPath, sizeof(block->nandPath));
        block->nandSize = nandSize;
    }
    request->callback = (void (*)(s32, void*))callback;
    request->callbackArg = block;
    request->resultAddress = NULL;
    request->param = device;
    request->drivers[0] = drivers;
    request->drivers[1] = NULL;
    if (device == FA_DEVICE_NAND) {
        request->data2 = block->nandPath;
    } else {
        request->data2 = NULL;
    }
    if (device <= FA_DEVICE_NAND) {
        request->disk = disk;
        request->partition = drivers->partition;
    } else {
        request->disk = NULL;
        request->partition = NULL;
    }
    result = FaRequestAttach(block);
    if (result == -1) {
        return RESULT_QUEUE;
    }
    return result;
}

s32 FABuffering(s8 drive, s32 mode) {
    return FaRequestBuffering(drive, mode) == 0 ? 0 : RESULT_ERROR;
}

s32 FAChdir(const char* path) {
    return FaRequestChdir(path) == 0 ? 0 : RESULT_ERROR;
}

s32 FACreateAsync(const char* path, s32 mode, FAFile** file, FACallback callback, FACommandBlock* block) {
    s32 result;
    FaRequest* request = GetRequest(block);
    request->data = (void*)path;
    request->callback = (void (*)(s32, void*))callback;
    request->callbackArg = block;
    request->resultAddress = (s32*)file;
    request->param = mode;
    result = FaRequestCreate(block);
    return result == -1 ? RESULT_QUEUE : result;
}

s32 FADetach(s8 drive) {
    FaDisk* disk = gFaOpenDisks[drive - 'A'];
    FaPartition* partition = gFaOpenPartitions[drive - 'A'];
    if (FaRequestDetach(drive) != 0) {
        return RESULT_ERROR;
    }
    if (disk != NULL && partition != NULL) {
        if (FaManagerClosePartition(partition) != 0) {
            return RESULT_ERROR;
        }
        if (FaManagerCloseDisk(disk) != 0) {
            return RESULT_ERROR;
        }
    }
    return 0;
}

s32 FAErrnum(void) {
    s32 result;
    result = FaRequestErrnum();
    if (result == 5) {
        return 5;
    }
    return result == 0 ? 0 : result;
}

s32 FAFclose(FAFile* file) {
    return FaRequestClose(file) == 0 ? 0 : RESULT_ERROR;
}

s32 FAFsfirstAsync(const char* path, u8 attributes, FADta* dta, FACallback callback, FACommandBlock* block) {
    s32 result;
    FaRequest* request = GetRequest(block);
    request->data = (void*)path;
    request->callback = (void (*)(s32, void*))callback;
    request->callbackArg = block;
    request->resultAddress = NULL;
    request->param = attributes;
    request->data2 = dta;
    result = FaRequestFsfirst(block);
    return result == -1 ? RESULT_QUEUE : result;
}

s32 FAFsnextAsync(FADta* dta, FACallback callback, FACommandBlock* block) {
    s32 result;
    FaRequest* request = GetRequest(block);
    request->data = dta;
    request->callback = (void (*)(s32, void*))callback;
    request->callbackArg = block;
    request->resultAddress = NULL;
    result = FaRequestFsnext(block);
    return result == -1 ? RESULT_QUEUE : result;
}

s32 FAFwriteAsync(void* buf, u32 size, u32 count, FAFile* file, u32* done, FACallback callback, FACommandBlock* block) {
    s32 result;
    FaRequest* request = GetRequest(block);
    request->data = buf;
    request->callback = (void (*)(s32, void*))callback;
    request->callbackArg = block;
    request->resultAddress = (s32*)done;
    request->param = size;
    request->param2 = count;
    request->data2 = file;
    result = FaRequestWrite(block);
    return result == -1 ? RESULT_QUEUE : result;
}

s32 FAGetdev(s8 drive, PF_DEV_INF* info) {
    return FaRequestGetdev(drive, info) == 0 ? 0 : RESULT_ERROR;
}

s32 FAInit(long config) {
    s32 result;
    if (sIsInitializing == TRUE) {
        return RESULT_ERROR;
    }
    sIsInitializing = TRUE;
    if (!sIsManagerReady) {
        result = FaManagerInit(0, NULL);
        sIsManagerReady = result == 0;
        if (result != 0) {
            sIsInitializing = FALSE;
            return RESULT_ERROR;
        }
    }
    if (!sIsLibraryReady) {
        result = FaRequestInitLibrary(config, NULL);
        sIsLibraryReady = result == 0;
        if (result == -1) {
            sIsInitializing = FALSE;
            return RESULT_ERROR;
        }
    }
    sIsInitializing = FALSE;
    OSRegisterVersion(sVersion);
    return 0;
}

s32 FAIsWriteProtected(s8 drive) {
    s32 result;
    result = FaRequestIsWriteProtected(drive);
    if (result != FALSE && result != TRUE) {
        return RESULT_ERROR;
    }
    return result;
}

s32 FAMkdirAsync(const char* path, FACallback callback, FACommandBlock* block) {
    s32 result;
    FaRequest* request = GetRequest(block);
    request->data = (void*)path;
    request->callback = (void (*)(s32, void*))callback;
    request->callbackArg = block;
    request->resultAddress = NULL;
    result = FaRequestMkdir(block);
    return result == -1 ? RESULT_QUEUE : result;
}

s32 FAMountAsync(s8 drive, FACallback callback, FACommandBlock* block) {
    s32 result;
    FaRequest* request = GetRequest(block);
    request->drive = drive;
    request->callback = (void (*)(s32, void*))callback;
    request->callbackArg = block;
    request->resultAddress = NULL;
    result = FaRequestMount(block);
    return result == -1 ? RESULT_QUEUE : result;
}

s32 FARegistCB(u8 device, FaDriveCallback inserted, FaDriveCallback removed) {
    s32 result;
    switch (device) {
    case FA_DEVICE_SD:
        gFaDriveCallbacks[0] = inserted;
        gFaDriveCallbacks[1] = removed;
        result = FaSdSetCallbacks((FaSdCallback)FaNotifySdInsert, (FaSdCallback)FaNotifySdEject);
        break;
    case FA_DEVICE_USB:
        gFaDriveCallbacks[2] = inserted;
        gFaDriveCallbacks[3] = removed;
        result = FaUsbSetCallbacks(FaNotifyUsbInsert, FaNotifyUsbEject);
        break;
    default:
        return RESULT_PARAM;
    }
    if (result != 0) {
        return RESULT_ERROR;
    }
    return 0;
}

void FaNotifySdInsert(s8 drive) {
    if (gFaDriveCallbacks[0] != NULL) {
        gFaDriveCallbacks[0](drive);
    }
}

void FaNotifySdEject(s8 drive) {
    if (gFaDriveCallbacks[1] != NULL) {
        gFaDriveCallbacks[1](drive);
    }
}

void FaNotifyUsbInsert(s8 drive) {
    if (gFaDriveCallbacks[2] != NULL) {
        gFaDriveCallbacks[2](drive);
    }
}

void FaNotifyUsbEject(s8 drive) {
    if (gFaDriveCallbacks[3] != NULL) {
        gFaDriveCallbacks[3](drive);
    }
}

s32 FARemove(const char* path) {
    return FaRequestRemove(path) == 0 ? 0 : RESULT_ERROR;
}

s32 FARemoveAsync(const char* path, FACallback callback, FACommandBlock* block) {
    s32 result;
    FaRequest* request = GetRequest(block);
    request->data = (void*)path;
    request->callback = (void (*)(s32, void*))callback;
    request->callbackArg = block;
    request->resultAddress = NULL;
    result = FaRequestRemoveAsync(block);
    return result == -1 ? RESULT_QUEUE : result;
}

s32 FARmdirAsync(const char* path, FACallback callback, FACommandBlock* block) {
    s32 result;
    FaRequest* request = GetRequest(block);
    request->data = (void*)path;
    request->callback = (void (*)(s32, void*))callback;
    request->callbackArg = block;
    request->resultAddress = NULL;
    result = FaRequestRmdir(block);
    return result == -1 ? RESULT_QUEUE : result;
}

s32 FASetupFSI(s8 drive, s16 flags) {
    return FaRequestSetupFsi(drive, flags) == 0 ? 0 : RESULT_ERROR;
}

// Gives 1 if it unmounted with open files
s32 FAUnmount(s8 drive, u32 mode) {
    s32 result;
    result = FaRequestUnmount(drive, mode);
    if (result == -1) {
        return RESULT_ERROR;
    }
    if (result == 1) {
        return 1;
    }
    return result == 0 ? 0 : RESULT_ERROR;
}

s32 FAUnmountAsync(s8 drive, u32 mode, FACallback callback, FACommandBlock* block) {
    s32 result;
    FaRequest* request = GetRequest(block);
    request->drive = drive;
    request->callback = (void (*)(s32, void*))callback;
    request->callbackArg = block;
    request->resultAddress = NULL;
    request->param = mode;
    result = FaRequestUnmountAsync(block);
    return result == -1 ? RESULT_QUEUE : result;
}
