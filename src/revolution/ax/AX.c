#include "revolution/ax/AXInternal.h"
#include "revolution/os/OSBoot.h"

const char* __AXVersion = "<< RVL_SDK - AX \trelease build: Feb 27 2009 10:01:36 (0x4302_145) >>";
static BOOL __AXInitialized = FALSE;

void AXInit(void) {
    if (!__AXInitialized) {
        OSRegisterVersion(__AXVersion);
        __AXAllocInit();
        __AXVPBInit();
        __AXSPBInit();
        __AXAuxInit();
        __AXClInit();
        __AXOutInit(0);
        __AXInitialized = TRUE;
    }
}

BOOL AXIsInit(void) {
    return __AXInitialized;
}
