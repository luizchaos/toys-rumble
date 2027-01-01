#include "revolution/fa_system.h"

#define MAX_QUEUES 2

typedef struct UsbQueue {
    OSMessageQueue* queue;
    u32 _4;
} UsbQueue;

static UsbQueue sQueues[MAX_QUEUES + 1];

s32 FaUsbSend(int queue, OSMessage message, s32 options) {
    if (queue == 0 || queue > MAX_QUEUES) {
        return -5;
    }
    if (message == NULL) {
        return -5;
    }
    if (sQueues[queue - 1].queue == NULL) {
        return -12;
    }
    if (OSSendMessage(sQueues[queue - 1].queue, message, OS_MESSAGE_NOBLOCK)) {
        return 0;
    }
    return -20;
}
