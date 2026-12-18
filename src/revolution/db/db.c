#include "revolution/db.h"
#include "revolution/os.h"
#include "revolution/os/OSContext.h"
#include "revolution/base/PPCArch.h"

#define OS_DBINTERFACE_ADDR 0x00000040
#define OS_CURRENT_CONTEXT_ADDR 0x000000C0
#define OSPhysicalToCached(paddr) ((void*)((u32)(paddr) + 0x80000000))
#define OSCachedToPhysical(caddr) ((u32)(caddr) - 0x80000000)

DBInterface* __DBInterface = NULL;
BOOL DBVerbose;

void __DBExceptionDestination(void);

void DBInit(void) {
    __DBInterface = (DBInterface*)OSPhysicalToCached(OS_DBINTERFACE_ADDR);
    __DBInterface->ExceptionDestination = (void (*)(void))OSCachedToPhysical(__DBExceptionDestination);
    DBVerbose = TRUE;
}

static void __DBExceptionDestinationAux(void) {
    u32* contextAddr = (u32*)OS_CURRENT_CONTEXT_ADDR;
    OSContext* context = (OSContext*)OSPhysicalToCached(*contextAddr);

    OSReport("DBExceptionDestination\n");
    OSDumpContext(context);
    PPCHalt();
}

asm void __DBExceptionDestination(void) {
    nofralloc
    mfmsr r3
    ori r3, r3, 0x30
    mtmsr r3
    b __DBExceptionDestinationAux
}

BOOL __DBIsExceptionMarked(u8 exception) {
    u32 mask = 1 << exception;
    return (BOOL)(__DBInterface->exceptionMask & mask);
}

void DBPrintf(char* format, ...) {}
