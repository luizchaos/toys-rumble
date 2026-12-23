#include "revolution/ax/AXInternal.h"
#include "revolution/os/OSCache.h"

// A voice that stops at once makes a click. So its last value stays in the bus and goes to zero by at most this much
// per sample.
#define MAX_STEP 20

static __declspec(align(32)) AXSTUDIO __AXStudio;

static s32 __AXSpbAux3 = 0;
static s32 __AXSpbAux2 = 0;
static s32 __AXSpbAux1 = 0;
static s32 __AXSpbAux0 = 0;
static s32 __AXSpbMain3 = 0;
static s32 __AXSpbMain2 = 0;
static s32 __AXSpbMain1 = 0;
static s32 __AXSpbMain0 = 0;
static s32 __AXSpbACS = 0;
static s32 __AXSpbACR = 0;
static s32 __AXSpbACL = 0;
static s32 __AXSpbABS = 0;
static s32 __AXSpbABR = 0;
static s32 __AXSpbABL = 0;
static s32 __AXSpbAAS = 0;
static s32 __AXSpbAAR = 0;
static s32 __AXSpbAAL = 0;
static s32 __AXSpbAS = 0;
static s32 __AXSpbAR = 0;
static s32 __AXSpbAL = 0;

AXSTUDIO* __AXGetStudio(void) {
    return &__AXStudio;
}

__declspec(noinline) void __AXDepopFadeMain(s32* total, s32* value, s16* delta) {
    if (*total / AX_SAMPLES_PER_FRAME != 0) {
        s32 step = *total / AX_SAMPLES_PER_FRAME;

        if (step > MAX_STEP) {
            step = MAX_STEP;
        }
        if (step < -MAX_STEP) {
            step = -MAX_STEP;
        }
        *value = *total;
        *total -= step * AX_SAMPLES_PER_FRAME;
        *delta = -step;
    } else {
        *total = 0;
        *value = 0;
        *delta = 0;
    }
}

__declspec(noinline) void __AXDepopFadeRmt(s32* total, s32* value, s16* delta) {
    if (*total / AX_REMOTE_SAMPLES_PER_FRAME != 0) {
        s32 step = *total / AX_REMOTE_SAMPLES_PER_FRAME;

        if (step > MAX_STEP) {
            step = MAX_STEP;
        }
        if (step < -MAX_STEP) {
            step = -MAX_STEP;
        }
        *value = *total;
        *total -= step * AX_REMOTE_SAMPLES_PER_FRAME;
        *delta = -step;
    } else {
        *total = 0;
        *value = 0;
        *delta = 0;
    }
}

void __AXPrintStudio(void) {
    __AXDepopFadeMain(&__AXSpbAL, &__AXStudio.l.value, &__AXStudio.l.delta);
    __AXDepopFadeMain(&__AXSpbAR, &__AXStudio.r.value, &__AXStudio.r.delta);
    __AXDepopFadeMain(&__AXSpbAS, &__AXStudio.s.value, &__AXStudio.s.delta);
    __AXDepopFadeMain(&__AXSpbAAL, &__AXStudio.auxAL.value, &__AXStudio.auxAL.delta);
    __AXDepopFadeMain(&__AXSpbAAR, &__AXStudio.auxAR.value, &__AXStudio.auxAR.delta);
    __AXDepopFadeMain(&__AXSpbAAS, &__AXStudio.auxAS.value, &__AXStudio.auxAS.delta);
    __AXDepopFadeMain(&__AXSpbABL, &__AXStudio.auxBL.value, &__AXStudio.auxBL.delta);
    __AXDepopFadeMain(&__AXSpbABR, &__AXStudio.auxBR.value, &__AXStudio.auxBR.delta);
    __AXDepopFadeMain(&__AXSpbABS, &__AXStudio.auxBS.value, &__AXStudio.auxBS.delta);
    __AXDepopFadeMain(&__AXSpbACL, &__AXStudio.auxCL.value, &__AXStudio.auxCL.delta);
    __AXDepopFadeMain(&__AXSpbACR, &__AXStudio.auxCR.value, &__AXStudio.auxCR.delta);
    __AXDepopFadeMain(&__AXSpbACS, &__AXStudio.auxCS.value, &__AXStudio.auxCS.delta);

    __AXDepopFadeRmt(&__AXSpbMain0, &__AXStudio.main0.value, &__AXStudio.main0.delta);
    __AXDepopFadeRmt(&__AXSpbMain1, &__AXStudio.main1.value, &__AXStudio.main1.delta);
    __AXDepopFadeRmt(&__AXSpbMain2, &__AXStudio.main2.value, &__AXStudio.main2.delta);
    __AXDepopFadeRmt(&__AXSpbMain3, &__AXStudio.main3.value, &__AXStudio.main3.delta);
    __AXDepopFadeRmt(&__AXSpbAux0, &__AXStudio.aux0.value, &__AXStudio.aux0.delta);
    __AXDepopFadeRmt(&__AXSpbAux1, &__AXStudio.aux1.value, &__AXStudio.aux1.delta);
    __AXDepopFadeRmt(&__AXSpbAux2, &__AXStudio.aux2.value, &__AXStudio.aux2.delta);
    __AXDepopFadeRmt(&__AXSpbAux3, &__AXStudio.aux3.value, &__AXStudio.aux3.delta);

    DCFlushRange(&__AXStudio, sizeof(__AXStudio));
}

void __AXSPBInit(void) {
    __AXSpbAux3 = 0;
    __AXSpbAux2 = 0;
    __AXSpbAux1 = 0;
    __AXSpbAux0 = 0;
    __AXSpbMain3 = 0;
    __AXSpbMain2 = 0;
    __AXSpbMain1 = 0;
    __AXSpbMain0 = 0;
    __AXSpbACS = 0;
    __AXSpbACR = 0;
    __AXSpbACL = 0;
    __AXSpbABS = 0;
    __AXSpbABR = 0;
    __AXSpbABL = 0;
    __AXSpbAAS = 0;
    __AXSpbAAR = 0;
    __AXSpbAAL = 0;
    __AXSpbAS = 0;
    __AXSpbAR = 0;
    __AXSpbAL = 0;
}

void __AXDepopVoice(AXPB* pb) {
    __AXSpbAL += pb->dpop.aL;
    __AXSpbAAL += pb->dpop.aAuxAL;
    __AXSpbABL += pb->dpop.aAuxBL;
    __AXSpbACL += pb->dpop.aAuxCL;
    __AXSpbAR += pb->dpop.aR;
    __AXSpbAAR += pb->dpop.aAuxAR;
    __AXSpbABR += pb->dpop.aAuxBR;
    __AXSpbACR += pb->dpop.aAuxCR;
    __AXSpbAS += pb->dpop.aS;
    __AXSpbAAS += pb->dpop.aAuxAS;
    __AXSpbABS += pb->dpop.aAuxBS;
    __AXSpbACS += pb->dpop.aAuxCS;

    __AXSpbMain0 += pb->rmtDpop.aMain0;
    __AXSpbMain1 += pb->rmtDpop.aMain1;
    __AXSpbMain2 += pb->rmtDpop.aMain2;
    __AXSpbMain3 += pb->rmtDpop.aMain3;
    __AXSpbAux0 += pb->rmtDpop.aAux0;
    __AXSpbAux1 += pb->rmtDpop.aAux1;
    __AXSpbAux2 += pb->rmtDpop.aAux2;
    __AXSpbAux3 += pb->rmtDpop.aAux3;
}
