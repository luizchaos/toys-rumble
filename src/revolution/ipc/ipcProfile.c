#include "revolution/ipc.h"

// Bookkeeping of the requests IOS has not answered yet, for debugging.

#define MAX_REQUESTS 32
#define NO_FD -1

static s32 IpcFdArray[MAX_REQUESTS];
static u32 IpcReqPtrArray[MAX_REQUESTS];
static u32 IpcNumPendingReqs = 0;
static u32 IpcNumUnIssuedReqs = 0;

static void AddReqInfo(void* request, s32 fd);
static void DelReqInfo(void* request, s32 fd);

s32 IPCGetQueueStatus(u32 index) {
    if (index > MAX_REQUESTS) {
        return -1;
    }
    return IpcFdArray[index];
}

void IPCiProfInit(void) {
    u32 i;

    IpcNumPendingReqs = 0;
    IpcNumUnIssuedReqs = 0;
    for (i = 0; i < MAX_REQUESTS; i++) {
        IpcReqPtrArray[i] = 0;
        IpcFdArray[i] = NO_FD;
    }
}

void IPCiProfQueueReq(void* request, s32 fd) {
    IpcNumPendingReqs++;
    IpcNumUnIssuedReqs++;
    AddReqInfo(request, fd);
}

static void AddReqInfo(void* request, s32 fd) {
    u32 i;

    for (i = 0; i < MAX_REQUESTS; i++) {
        if (IpcReqPtrArray[i] == 0 && IpcFdArray[i] == NO_FD) {
            IpcReqPtrArray[i] = (u32)request;
            IpcFdArray[i] = fd;
            break;
        }
    }
}

void IPCiProfAck(void) {
    IpcNumUnIssuedReqs--;
}

void IPCiProfReply(void* request, s32 fd) {
    IpcNumPendingReqs--;
    DelReqInfo(request, fd);
}

static void DelReqInfo(void* request, s32 fd) {
    u32 i;

    for (i = 0; i < MAX_REQUESTS; i++) {
        if (IpcReqPtrArray[i] == (u32)request && IpcFdArray[i] == fd) {
            IpcReqPtrArray[i] = 0;
            IpcFdArray[i] = NO_FD;
            break;
        }
    }
}
