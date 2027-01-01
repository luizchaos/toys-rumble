#include "revolution/fa_system.h"

#define THREAD_PRIORITY 16

void FaRequestInit(void) {
    if (!gFaSystem.isInitialized) {
        FaQueueParam queueParam;
        FaThreadParam threadParam;
        queueParam.queue = &gFaSystem.queueData;
        queueParam.messages = gFaSystem.messages;
        queueParam.count = FA_MAX_REQUESTS;
        gFaSystem.queue = FaCreateQueue(&queueParam);
        threadParam.func = FaRequestThread;
        threadParam.arg = NULL;
        threadParam.priority = THREAD_PRIORITY;
        threadParam.stackSize = sizeof(gFaSystem.stack);
        threadParam.stack = gFaSystem.stack;
        threadParam.thread = &gFaSystem.threadData;
        gFaSystem.thread = FaCreateThread(&threadParam);
        FaStartThread(gFaSystem.thread);
        gFaSystem.isInitialized = TRUE;
    }
}

void* FaRequestThread(void* arg) {
    OSMessage message = NULL;
    FaRequest* request;
    int command;
    for (;;) {
        if (FaReceive(gFaSystem.queue, &message) != 0) {
            continue;
        }
        request = message;
        if (request == NULL) {
            continue;
        }
        gFaVolumeSet.currentContext = request->context;
        if ((command = request->command) >= 0 && command < 100) {
            FaRequestCall(request);
        } else if ((command = request->command) >= 100 && command < 200) {
            FaRequestCallWide(request);
        } else {
            request->result = -1;
        }
        if (request->callback == NULL) {
            FaSignalSemaphore(request->semaphore);
            continue;
        }
        if (request->command == FA_COMMAND_ATTACH) {
            s32 drive = request->drivers[0]->drive - 'A';
            gFaOpenDisks[drive] = request->disk;
            gFaOpenPartitions[drive] = request->partition;
            if (request->param == FA_DEVICE_SD) {
                if (FaSdIsInserted()) {
                    request->drivers[0]->status |= FA_DRIVE_INSERTED;
                }
            } else if (request->param == FA_DEVICE_USB) {
                if (FaUsbIsInserted(request->disk)) {
                    request->drivers[0]->status |= FA_DRIVE_INSERTED;
                }
            }
        }
        request->callback(FaRequestGetResult(request), request->callbackArg);
    }
}

// Without a callback it waits for the end of the request
s32 FaRequestSend(FaRequest* request) {
    OSThread* thread;
    FaSemaphoreParam param;
    OSSemaphore semaphore;
    if (request->callback == NULL) {
        param.count = 0;
        param.maxCount = 1;
        param.semaphore = &semaphore;
        request->semaphore = FaCreateSemaphore(&param);
    } else {
        request->semaphore = NULL;
    }
    if (FaGetThread(&thread) != 0) {
        return -1;
    }
    request->context = (s32)thread;
    if (FaSend(gFaSystem.queue, request) != 0) {
        return -1;
    }
    if (request->callback == NULL) {
        s32 error = FaWaitSemaphore(request->semaphore);
        FaDeleteSemaphore(request->semaphore);
        if (error != 0) {
            return -1;
        }
    }
    return 0;
}

s32 FaRequestGetResult(FaRequest* request) {
    s32 result = 0;
    if (request->resultAddress != NULL) {
        *request->resultAddress = request->result;
        switch (request->command) {
        case FA_COMMAND_CLOSE:
            break;
        case FA_COMMAND_CREATE:
        case FA_COMMAND_OPEN:
        case FA_COMMAND_OPENDIR:
        case FA_COMMAND_WIDE_CREATE:
        case FA_COMMAND_WIDE_OPEN:
        case FA_COMMAND_WIDE_OPENDIR:
            if (request->result == 0) {
                result = -1;
            }
            break;
        case FA_COMMAND_APPEND:
            if (request->result != request->param) {
                result = -1;
            }
            break;
        case FA_COMMAND_READ:
        case FA_COMMAND_WRITE:
            if (request->result != request->param2) {
                result = -1;
            }
            break;
        default:
            break;
        }
    } else {
        result = request->result;
    }
    return result;
}
