#ifndef REVOLUTION_AX_H
#define REVOLUTION_AX_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AX_MAX_VOICES 96
#define AX_MAX_VOLUME 0x8000
#define AX_SAMPLE_RATE 32000

// The mixer works 3 ms at a time. The speaker of the remote has a lower rate.
#define AX_SAMPLES_PER_FRAME 96
#define AX_FRAME_SIZE (AX_SAMPLES_PER_FRAME * sizeof(s32))
#define AX_REMOTE_SAMPLES_PER_FRAME 18

#define AX_PRIORITY_FREE 0
#define AX_PRIORITY_MIN 1
#define AX_PRIORITY_MAX 31

#define AX_VOICE_STOP 0
#define AX_VOICE_RUN 1

#define AX_FORMAT_ADPCM 0
#define AX_FORMAT_PCM16 10
#define AX_FORMAT_PCM8 25

#define AX_MODE_STEREO 0
#define AX_MODE_SURROUND 1
#define AX_MODE_DPL2 2

// Values of `on` in the filters. The remote has only one filter, and this tells which.
#define AX_FILTER_OFF 0
#define AX_FILTER_LPF 1
#define AX_FILTER_BIQUAD 2

// Parts of AXPBMIX that are not zero (AXPB.mixerCtrl)
#define AX_MIXER_CTRL_L 0x00000001
#define AX_MIXER_CTRL_R 0x00000002
#define AX_MIXER_CTRL_DELTA 0x00000004
#define AX_MIXER_CTRL_S 0x00000008
#define AX_MIXER_CTRL_DELTA_S 0x00000010
#define AX_MIXER_CTRL_AL 0x00010000
#define AX_MIXER_CTRL_AR 0x00020000
#define AX_MIXER_CTRL_DELTA_A 0x00040000
#define AX_MIXER_CTRL_AS 0x00080000
#define AX_MIXER_CTRL_DELTA_AS 0x00100000
#define AX_MIXER_CTRL_BL 0x00200000
#define AX_MIXER_CTRL_BR 0x00400000
#define AX_MIXER_CTRL_DELTA_B 0x00800000
#define AX_MIXER_CTRL_BS 0x01000000
#define AX_MIXER_CTRL_DELTA_BS 0x02000000
#define AX_MIXER_CTRL_CL 0x04000000
#define AX_MIXER_CTRL_CR 0x08000000
#define AX_MIXER_CTRL_DELTA_C 0x10000000
#define AX_MIXER_CTRL_CS 0x20000000
#define AX_MIXER_CTRL_DELTA_CS 0x40000000
#define AX_MIXER_CTRL_DPL2 0x80000000

// The same for AXPBRMTMIX (AXPB.rmtMixerCtrl), for each remote from 0 to 3
#define AX_REMOTE_CTRL_MAIN(remote) (1 << ((remote) * 4))
#define AX_REMOTE_CTRL_DELTA_MAIN(remote) (2 << ((remote) * 4))
#define AX_REMOTE_CTRL_AUX(remote) (4 << ((remote) * 4))
#define AX_REMOTE_CTRL_DELTA_AUX(remote) (8 << ((remote) * 4))

// Parts of a voice that changed and have to be copied to the DSP (AXVPB.sync)
#define AX_SYNC_SELECT 0x00000001
#define AX_SYNC_MIXER_CTRL 0x00000002
#define AX_SYNC_STATE 0x00000004
#define AX_SYNC_TYPE 0x00000008
#define AX_SYNC_MIX 0x00000010
#define AX_SYNC_ITD 0x00000020
#define AX_SYNC_ITD_SHIFT 0x00000040
#define AX_SYNC_DPOP 0x00000080
#define AX_SYNC_VE 0x00000100
#define AX_SYNC_VE_DELTA 0x00000200
#define AX_SYNC_ADDR 0x00000400
#define AX_SYNC_LOOP_FLAG 0x00000800
#define AX_SYNC_LOOP_ADDR 0x00001000
#define AX_SYNC_END_ADDR 0x00002000
#define AX_SYNC_CURRENT_ADDR 0x00004000
#define AX_SYNC_ADPCM 0x00008000
#define AX_SYNC_SRC 0x00010000
#define AX_SYNC_SRC_RATIO 0x00020000
#define AX_SYNC_ADPCM_LOOP 0x00040000
#define AX_SYNC_LPF 0x00080000
#define AX_SYNC_LPF_COEFS 0x00100000
#define AX_SYNC_BIQUAD 0x00200000
#define AX_SYNC_BIQUAD_COEFS 0x00400000
#define AX_SYNC_REMOTE 0x00800000
#define AX_SYNC_REMOTE_MIXER_CTRL 0x01000000
#define AX_SYNC_REMOTE_MIX 0x02000000
#define AX_SYNC_REMOTE_DPOP 0x04000000
#define AX_SYNC_REMOTE_SRC 0x08000000
#define AX_SYNC_REMOTE_IIR 0x10000000
#define AX_SYNC_REMOTE_LPF_COEFS 0x20000000
#define AX_SYNC_REMOTE_BIQUAD_COEFS 0x40000000
#define AX_SYNC_ALL 0x80000000

// Volume in each output bus, and how much it changes per sample. The buses are the main one and three for effects (Aux
// A to C), each with left, right and surround.
typedef struct AXPBMIX {
    u16 vL;
    u16 vDeltaL;
    u16 vR;
    u16 vDeltaR;
    u16 vAuxAL;
    u16 vDeltaAuxAL;
    u16 vAuxAR;
    u16 vDeltaAuxAR;
    u16 vAuxBL;
    u16 vDeltaAuxBL;
    u16 vAuxBR;
    u16 vDeltaAuxBR;
    u16 vAuxCL;
    u16 vDeltaAuxCL;
    u16 vAuxCR;
    u16 vDeltaAuxCR;
    u16 vS;
    u16 vDeltaS;
    u16 vAuxAS;
    u16 vDeltaAuxAS;
    u16 vAuxBS;
    u16 vDeltaAuxBS;
    u16 vAuxCS;
    u16 vDeltaAuxCS;
} AXPBMIX;

// Delay between the left and right ears
typedef struct AXPBITD {
    u16 on;
    u16 bufferHi;
    u16 bufferLo;
    u16 shiftL;
    u16 shiftR;
    u16 targetShiftL;
    u16 targetShiftR;
} AXPBITD;

// Last value sent to each bus, to be faded out when the voice stops
typedef struct AXPBDPOP {
    s16 aL;
    s16 aAuxAL;
    s16 aAuxBL;
    s16 aAuxCL;
    s16 aR;
    s16 aAuxAR;
    s16 aAuxBR;
    s16 aAuxCR;
    s16 aS;
    s16 aAuxAS;
    s16 aAuxBS;
    s16 aAuxCS;
} AXPBDPOP;

// Volume envelope
typedef struct AXPBVE {
    u16 currentVolume;
    s16 currentDelta;
} AXPBVE;

typedef struct AXPBADDR {
    u16 loopFlag;
    u16 format;
    u16 loopAddressHi;
    u16 loopAddressLo;
    u16 endAddressHi;
    u16 endAddressLo;
    u16 currentAddressHi;
    u16 currentAddressLo;
} AXPBADDR;

typedef struct AXPBADPCM {
    u16 coefs[8][2];
    u16 gain;
    u16 predScale;
    u16 yn1;
    u16 yn2;
} AXPBADPCM;

// Sample rate converter
typedef struct AXPBSRC {
    u16 ratioHi;
    u16 ratioLo;
    u16 currentAddressFrac;
    u16 lastSamples[4];
} AXPBSRC;

typedef struct AXPBADPCMLOOP {
    u16 predScale;
    u16 yn1;
    u16 yn2;
} AXPBADPCMLOOP;

typedef struct AXPBLPF {
    u16 on;
    u16 yn1;
    u16 a0;
    u16 b0;
} AXPBLPF;

typedef struct AXPBBIQUAD {
    u16 on;
    u16 xn1;
    u16 xn2;
    u16 yn1;
    u16 yn2;
    u16 b0;
    u16 b1;
    u16 b2;
    u16 a1;
    u16 a2;
} AXPBBIQUAD;

// The same for the speakers of the four remotes, each with a main bus and one for effects
typedef struct AXPBRMTMIX {
    u16 vMain0;
    u16 vDeltaMain0;
    u16 vAux0;
    u16 vDeltaAux0;
    u16 vMain1;
    u16 vDeltaMain1;
    u16 vAux1;
    u16 vDeltaAux1;
    u16 vMain2;
    u16 vDeltaMain2;
    u16 vAux2;
    u16 vDeltaAux2;
    u16 vMain3;
    u16 vDeltaMain3;
    u16 vAux3;
    u16 vDeltaAux3;
} AXPBRMTMIX;

typedef struct AXPBRMTDPOP {
    s16 aMain0;
    s16 aMain1;
    s16 aMain2;
    s16 aMain3;
    s16 aAux0;
    s16 aAux1;
    s16 aAux2;
    s16 aAux3;
} AXPBRMTDPOP;

typedef struct AXPBRMTSRC {
    u16 currentAddressFrac;
    u16 lastSamples[4];
} AXPBRMTSRC;

typedef union AXPBRMTIIR {
    AXPBLPF lpf;
    AXPBBIQUAD biquad;
} AXPBRMTIIR;

// Parameters of a voice, in the format that the DSP reads
typedef struct AXPB {
    u16 nextHi;
    u16 nextLo;
    u16 currHi;
    u16 currLo;
    u16 srcSelect;
    u16 coefSelect;
    u32 mixerCtrl;
    u16 state;
    u16 type;
    AXPBMIX mix;
    AXPBITD itd;
    AXPBDPOP dpop;
    AXPBVE ve;
    AXPBADDR addr;
    AXPBADPCM adpcm;
    AXPBSRC src;
    AXPBADPCMLOOP adpcmLoop;
    AXPBLPF lpf;
    AXPBBIQUAD biquad;
    u16 remote;
    u16 rmtMixerCtrl;
    AXPBRMTMIX rmtMix;
    AXPBRMTDPOP rmtDpop;
    AXPBRMTSRC rmtSrc;
    AXPBRMTIIR rmtIIR;
    u8 padding[24];
} AXPB;

struct AXVPB;
typedef void (*AXVoiceCallback)(struct AXVPB* voice);

// A voice as the game sees it, with its own copy of the parameters
typedef struct AXVPB {
    struct AXVPB* next;
    struct AXVPB* prev;
    struct AXVPB* nextCallback;
    u32 priority;
    AXVoiceCallback callback;
    u32 userContext;
    u32 index;
    u32 sync;
    u32 depop;
    void* itdBuffer;
    AXPB pb;
} AXVPB;

typedef void (*AXFrameCallback)(void);
typedef void (*AXAuxCallback)(void* channels, void* context);

void AXInit(void);
BOOL AXIsInit(void);

AXVPB* AXAcquireVoice(u32 priority, AXVoiceCallback callback, u32 userContext);
void AXFreeVoice(AXVPB* voice);
void AXSetVoicePriority(AXVPB* voice, u32 priority);
void AXSetVoiceState(AXVPB* voice, u16 state);
void AXSetVoiceAddr(AXVPB* voice, AXPBADDR* addr);
void AXGetLpfCoefs(u16 frequency, u16* a0, u16* b0);
void AXSetMaxDspCycles(u32 cycles);
s32 AXGetMaxVoices(void);

void AXRegisterAuxACallback(AXAuxCallback callback, void* context);
void AXRegisterAuxBCallback(AXAuxCallback callback, void* context);
void AXRegisterAuxCCallback(AXAuxCallback callback, void* context);
void AXGetAuxACallback(AXAuxCallback* callback, void** context);
void AXGetAuxBCallback(AXAuxCallback* callback, void** context);
void AXGetAuxCCallback(AXAuxCallback* callback, void** context);

void AXSetMode(u32 mode);
u16 AXGetAuxAReturnVolume(void);
u16 AXGetAuxBReturnVolume(void);
u16 AXGetAuxCReturnVolume(void);
void AXSetMasterVolume(u16 volume);
void AXSetAuxAReturnVolume(u16 volume);
void AXSetAuxBReturnVolume(u16 volume);
void AXSetAuxCReturnVolume(u16 volume);

AXFrameCallback AXRegisterCallback(AXFrameCallback callback);
s32 AXRmtGetSamplesLeft(void);
s32 AXRmtGetSamples(s32 chan, s16* samples, s32 count);
s32 AXRmtAdvancePtr(s32 count);

#ifdef __cplusplus
}
#endif

#endif
