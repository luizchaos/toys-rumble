#include "revolution/base/PPCArch.h"
#include "revolution/os.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSThread.h"
#include "trk.h"
#include "trk_util.h"

typedef struct HardwareFuncs {
    int (*initialize)(void* input, TRKInterruptCallback callback);
    int (*initInterrupts)(void);
    int (*shutdown)(void);
    int (*peek)(void);
    int (*read)(u8* data, int size);
    int (*write)(const u8* data, int size);
    int (*open)(void);
    int (*close)(void);
    int (*preContinue)(void);
    int (*postStop)(void);
} HardwareFuncs;

u8 TRK_Use_BBA;
HardwareFuncs gDBCommTable = {0};

// Goes back to the program that `context` interrupted, and from there to the handler of the exception
asm void TRKLoadContext(OSContext* context, u32 exceptionId) {
    nofralloc
    lwz r0, OSContext.gpr[0](r3)
    lwz r1, OSContext.gpr[1](r3)
    lwz r2, OSContext.gpr[2](r3)
    lhz r5, OSContext.state(r3)
    rlwinm. r6, r5, 0, 30, 30
    beq label1
    rlwinm r5, r5, 0, 31, 29
    sth r5, OSContext.state(r3)
    lmw r5, OSContext.gpr[5](r3)
    b label2
label1:
    lmw r13, OSContext.gpr[13](r3)
label2:
    mr r31, r3
    mr r3, r4
    lwz r4, OSContext.cr(r31)
    mtcrf 255, r4
    lwz r4, OSContext.lr(r31)
    mtlr r4
    lwz r4, OSContext.ctr(r31)
    mtctr r4
    lwz r4, OSContext.xer(r31)
    mtxer r4
    mfmsr r4
    rlwinm r4, r4, 0, 17, 15
    rlwinm r4, r4, 0, 31, 29
    mtmsr r4
    mtsprg 1, r2
    lwz r4, OSContext.gpr[3](r31)
    mtsprg 2, r4
    lwz r4, OSContext.gpr[4](r31)
    mtsprg 3, r4
    lwz r2, OSContext.srr0(r31)
    lwz r4, OSContext.srr1(r31)
    lwz r31, OSContext.gpr[31](r31)
    b TRKInterruptHandler
}

void TRKEXICallBack(s16 type, OSContext* context) {
    OSEnableScheduler();
    TRKLoadContext(context, 0x500);
}

#define HARDWARE_NDEV 1
#define HARDWARE_BBA 2

int InitMetroTRKCommTable(int hardware) {
    OSReport("Devkit set to : %ld\n", hardware);
    OSReport("MetroTRK : Sizeof Reply - %ld bytes\n", sizeof(TRKPacket));
    TRK_Use_BBA = FALSE;
    if (hardware == HARDWARE_BBA) {
        return 0;
    } else if (hardware == HARDWARE_NDEV) {
        OSReport("MetroTRK : Set to NDEV hardware\n");
        gDBCommTable.initialize = gdev_cc_initialize;
        gDBCommTable.open = gdev_cc_open;
        gDBCommTable.close = gdev_cc_close;
        gDBCommTable.read = gdev_cc_read;
        gDBCommTable.write = gdev_cc_write;
        gDBCommTable.shutdown = gdev_cc_shutdown;
        gDBCommTable.peek = gdev_cc_peek;
        gDBCommTable.preContinue = gdev_cc_pre_continue;
        gDBCommTable.postStop = gdev_cc_post_stop;
        gDBCommTable.initInterrupts = gdev_cc_initinterrupts;
        return 0;
    } else {
        OSReport("MetroTRK : Set to UNKNOWN hardware. (%ld)\n", hardware);
        OSReport("MetroTRK : Invalid hardware ID passed from OS\n");
        OSReport("MetroTRK : Defaulting to GDEV Hardware\n");
        return 1;
    }
}

void TRKUARTInterruptHandler(void) {}

int TRKInitializeIntDrivenUART(BOOL isInterruptDriven, BOOL hasReceiveInterrupts, u8** input) {
    gDBCommTable.initialize(input, TRKEXICallBack);
    gDBCommTable.open();
    return TRK_OK;
}

void TRKEnableExiInterrupts(void) {
    if (!TRK_Use_BBA) {
        if (gDBCommTable.initInterrupts != NULL) {
            gDBCommTable.initInterrupts();
        }
    }
}

int TRKPoll(void) {
    return gDBCommTable.peek();
}

// -1 when there is an error
int TRKRead(void* data, u32 size) {
    int error = gDBCommTable.read(data, size);
    return (-error | error) >> 31;
}

int TRKWrite(const void* data, u32 size) {
    int error = gDBCommTable.write(data, size);
    return (-error | error) >> 31;
}

void ReserveEXI2Port(void) {
    gDBCommTable.postStop();
}

void UnreserveEXI2Port(void) {
    gDBCommTable.preContinue();
}

void TRK_board_display(const char* text) {
    OSReport("%s\n", text);
}

// Puts an instruction that does not exist in the loop where a program ends, to stop it in the debugger
void InitializeProgramEndTrap(void) {
    static const u32 sInstruction = 'END';
    u8* instruction = (u8*)&sInstruction;
    u8* halt = (u8*)PPCHalt;
    TRKCopyMemory(halt + 4, instruction, 4);
    ICInvalidateRange(halt + 4, 4);
    DCFlushRange(halt + 4, 4);
}
