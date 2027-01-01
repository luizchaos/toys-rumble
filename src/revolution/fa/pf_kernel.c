#include "revolution/fa_system.h"

// The system functions that the library needs. They give -2 for an invalid parameter and -3 for an error of the system.

OSThread* FaCreateThread(FaThreadParam* param) {
    if (param == NULL) {
        OSReport("prfile2:ERR pfk_create_task() invalid param\n");
        return NULL;
    }
    if (!OSCreateThread(param->thread, param->func, param->arg, param->stack + param->stackSize, param->stackSize,
                        param->priority, 0)) {
        OSReport("prfile2:ERR pfk_create_task() failed to create thread\n");
        return NULL;
    }
    return param->thread;
}

s32 FaStartThread(OSThread* thread) {
    if (thread == NULL) {
        OSReport("prfile2:ERR pfk_start_task() invalid tsk_id\n");
        return -2;
    }
    if (OSIsThreadSuspended(thread) == 1) {
        OSResumeThread(thread);
    }
    return 0;
}

s32 FaGetThread(OSThread** thread) {
    OSThread* current;
    if (thread == NULL) {
        OSReport("prfile2:ERR pfk_get_task_id() invalid param\n");
        return -2;
    }
    current = OSGetCurrentThread();
    if (current == NULL) {
        OSReport("INFO failed to OSGetCurrentThread\n");
        *thread = NULL;
        return -3;
    }
    *thread = current;
    return 0;
}

OSMessageQueue* FaCreateQueue(FaQueueParam* param) {
    if (param == NULL || param->queue == NULL || param->messages == NULL) {
        OSReport("prfile2:ERR pfk_create_mailbox() Invalid Param\n");
        return NULL;
    }
    OSInitMessageQueue(param->queue, param->messages, param->count);
    return param->queue;
}

s32 FaReceive(OSMessageQueue* queue, OSMessage* message) {
    if (queue == NULL) {
        OSReport("prfile2:ERR pfk_receive_message() Invalid Param\n");
        return -2;
    }
    if (!OSReceiveMessage(queue, message, OS_MESSAGE_BLOCK)) {
        OSReport("prfile2:ERR pfk_receive_message() Faile to OSReceiveMessage()\n");
        return -3;
    }
    return 0;
}

s32 FaSend(OSMessageQueue* queue, OSMessage message) {
    if (queue == NULL || message == NULL) {
        OSReport("prfile2:ERR pfk_send_message() Invalid Param\n");
        return -2;
    }
    if (!OSSendMessage(queue, message, OS_MESSAGE_NOBLOCK)) {
        OSReport("prfile2:ERR pfk_send_message() Failed to pfk_send_message()\n");
        return -3;
    }
    return 0;
}

OSSemaphore* FaCreateSemaphore(FaSemaphoreParam* param) {
    s32 waits;
    if (param == NULL || param->semaphore == NULL || param->count > param->maxCount) {
        OSReport("prfile2:ERR pfk_create_semaphore() Invalid Param\n");
        return NULL;
    }
    OSInitSemaphore(param->semaphore, param->maxCount);
    waits = param->maxCount - param->count;
    while (waits != 0) {
        OSWaitSemaphore(param->semaphore);
        waits--;
    }
    return param->semaphore;
}

s32 FaDeleteSemaphore(OSSemaphore* semaphore) {
    if (semaphore == NULL) {
        OSReport("prfile2:ERR pfk_delete_semaphore() Invalid Param\n");
        return -2;
    }
    return 0;
}

s32 FaWaitSemaphore(OSSemaphore* semaphore) {
    if (semaphore == NULL) {
        OSReport("prfile2:ERR pfk_get_semaphore() Invalid Param\n");
        return -2;
    }
    OSWaitSemaphore(semaphore);
    return 0;
}

s32 FaSignalSemaphore(OSSemaphore* semaphore) {
    if (semaphore == NULL) {
        OSReport("prfile2:ERR pfk_release_semaphore() Invalid Param\n");
        return -2;
    }
    OSSignalSemaphore(semaphore);
    return 0;
}
