#include "revolution/ipc.h"

volatile u32 __IPCRegs[4] : 0xCD000000;

void* __OSGetIPCBufferHi(void);
void* __OSGetIPCBufferLo(void);

static void* IPCBufferHi;
static void* IPCBufferLo;
static void* IPCCurrentBufferHi;
static void* IPCCurrentBufferLo;
static u8 Initialized;

void IPCInit(void) {
    if (!Initialized) {
        IPCBufferHi = __OSGetIPCBufferHi();
        IPCBufferLo = __OSGetIPCBufferLo();
        IPCCurrentBufferHi = IPCBufferHi;
        IPCCurrentBufferLo = IPCBufferLo;
        Initialized = TRUE;
    }
}

void IPCReInit(void) {
    Initialized = FALSE;
    IPCInit();
}

u32 IPCReadReg(u32 index) {
    return __IPCRegs[index];
}

void IPCWriteReg(u32 index, u32 value) {
    __IPCRegs[index] = value;
}

void* IPCGetBufferHi(void) {
    return IPCCurrentBufferHi;
}

void* IPCGetBufferLo(void) {
    return IPCCurrentBufferLo;
}

void IPCSetBufferLo(void* lo) {
    IPCCurrentBufferLo = lo;
}
