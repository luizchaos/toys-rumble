#ifndef REVOLUTION_AX_AXINTERNAL_H
#define REVOLUTION_AX_AXINTERNAL_H

#include "revolution/ax.h"
#include "revolution/os/OSTime.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AX_MAX_REMOTES 4

// Size of a list of commands for the DSP
#define AX_COMMAND_LIST_SIZE 128

// Buses at the start of a frame: the value to fade out and how much it changes per sample
#pragma pack(push, 1)
typedef struct AXDepopValue {
    s32 value;
    s16 delta;
} AXDepopValue;

typedef struct AXSTUDIO {
    AXDepopValue l;
    AXDepopValue r;
    AXDepopValue s;
    AXDepopValue auxAL;
    AXDepopValue auxAR;
    AXDepopValue auxAS;
    AXDepopValue auxBL;
    AXDepopValue auxBR;
    AXDepopValue auxBS;
    AXDepopValue auxCL;
    AXDepopValue auxCR;
    AXDepopValue auxCS;
    AXDepopValue main0;
    AXDepopValue aux0;
    AXDepopValue main1;
    AXDepopValue aux1;
    AXDepopValue main2;
    AXDepopValue aux2;
    AXDepopValue main3;
    AXDepopValue aux3;
} AXSTUDIO;
#pragma pack(pop)

// Times of the parts of a frame
typedef struct AXPROFILE {
    OSTime frameStart;
    OSTime auxStart;
    OSTime auxEnd;
    OSTime userCallbackStart;
    OSTime userCallbackEnd;
    OSTime frameEnd;
    s32 voiceCount;
} AXPROFILE;

extern u32 __AXClMode;
extern s32 __AXMaxVoices;
extern const u16 __AXCompressorTable[];

// Program of the DSP and its entry points
extern u16 axDspSlave[];
extern u16 axDspInitVector;
extern u16 axDspResumeVector;
extern u16 axDspSlaveLength;

void __AXAllocInit(void);
AXVPB* __AXGetStackHead(u32 priority);
void __AXServiceCallbackStack(void);
void __AXPushFreeStack(AXVPB* voice);
void __AXPushCallbackStack(AXVPB* voice);
void __AXRemoveFromStack(AXVPB* voice);

void __AXAuxInit(void);
void __AXProcessAux(void);
void __AXGetAuxAInput(void** out);
void __AXGetAuxAOutput(void** out);
void __AXGetAuxAInputDpl2(void** out);
void __AXGetAuxAOutputDpl2R(void** out);
void __AXGetAuxAOutputDpl2Ls(void** out);
void __AXGetAuxAOutputDpl2Rs(void** out);
void __AXGetAuxBInput(void** out);
void __AXGetAuxBOutput(void** out);
void __AXGetAuxBInputDpl2(void** out);
void __AXGetAuxBOutputDpl2R(void** out);
void __AXGetAuxBOutputDpl2Ls(void** out);
void __AXGetAuxBOutputDpl2Rs(void** out);
void __AXGetAuxCInput(void** out);
void __AXGetAuxCOutput(void** out);

void __AXClInit(void);
u32 __AXGetCommandListCycles(void);
void* __AXGetCommandListAddress(void);
void __AXNextFrame(void* surround, void* leftRight, void* remotes);

void __AXOutInit(u32 mode);

AXPROFILE* __AXGetCurrentProfile(void);

void __AXSPBInit(void);
AXSTUDIO* __AXGetStudio(void);
void __AXPrintStudio(void);
void __AXDepopVoice(AXPB* pb);

void __AXVPBInit(void);
s32 __AXGetNumVoices(void);
void __AXSyncPBs(u32 usedCycles);
AXPB* __AXGetPBs(void);
void __AXSetPBDefault(AXVPB* voice);

#ifdef __cplusplus
}
#endif

#endif
