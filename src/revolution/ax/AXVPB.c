#include "revolution/ax/AXInternal.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSInterrupt.h"
#include <math.h>
#include <string.h>

#define PI 3.14159265358979323846f

#define ADDRESS_HIGH(address) (((u32)(address) >> 16) & 0xFFFF)
#define ADDRESS_LOW(address) ((u32)(address) & 0xFFFF)

#define COPY_PARAMETERS(target, source, type) \
    do { \
        type* to = (type*)&(target); \
        type* from = (type*)&(source); \
        u16 i; \
\
        for (i = 0; i < sizeof(target) / sizeof(type); i++) { \
            *to = *from; \
            to++; \
            from++; \
        } \
    } while (0)

// Samples that are late for one of the ears
typedef struct AXITDBuffer {
    u32 samples[16];
} AXITDBuffer;

// Parameters that the DSP reads
static AXPB* __AXPB = NULL;
static __declspec(align(32)) AXPB __s_AXPB[AX_MAX_VOICES];

static AXITDBuffer* __AXITD = NULL;
static __declspec(align(32)) AXITDBuffer __s_AXITD[AX_MAX_VOICES];

// Voices that the game uses
static AXVPB* __AXVPB = NULL;
static AXVPB __s_AXVPB[AX_MAX_VOICES];

s32 __AXMaxVoices = 0;
static s32 __AXNumVoices = 0;
static u32 __AXRecDspCycles = 0;
static u32 __AXMaxDspCycles = 0;

// Time that the DSP takes to mix a voice, by the bits of the mixer control of each bus
static u32 __AXMixCycles[] = {
    2,   408,  408,  810,  1404, 1404, 1404, 1404, 408, 816,  816,  1218, 1812, 1812, 1812, 1812,
    707, 1115, 1115, 1517, 2111, 2111, 2111, 2111, 707, 1115, 1115, 1517, 2111, 2111, 2111, 2111,
};
static u32 __AXRmtMixCycles[] = {4, 86, 151, 151};

static void __AXVPBInitCommon(void);
static u32 GetSrcCycles(u16 select, const AXPBSRC* src);

s32 __AXGetNumVoices(void) {
    return __AXNumVoices;
}

// Copies to the DSP what the game changed in a voice, and back what the DSP changes
void __AXServiceVPB(AXVPB* voice) {
    AXPB* target;
    AXPB* source;
    u32 sync;

    __AXNumVoices++;

    target = &__AXPB[voice->index];
    source = &voice->pb;
    sync = voice->sync;

    if (sync == 0) {
        source->state = target->state;
        source->ve.currentVolume = target->ve.currentVolume;
        source->addr.currentAddressHi = target->addr.currentAddressHi;
        source->addr.currentAddressLo = target->addr.currentAddressLo;
        return;
    }

    if (sync & AX_SYNC_ALL) {
        memcpy(target, source, sizeof(AXPB));
        return;
    }

    if (sync & AX_SYNC_SELECT) {
        target->srcSelect = source->srcSelect;
        target->coefSelect = source->coefSelect;
    }

    if (sync & AX_SYNC_MIXER_CTRL) {
        target->mixerCtrl = source->mixerCtrl;
    }

    if (sync & AX_SYNC_STATE) {
        target->state = source->state;
    } else {
        source->state = target->state;
    }

    if (sync & AX_SYNC_TYPE) {
        target->type = source->type;
    }

    if (sync & AX_SYNC_MIX) {
        memcpy(&target->mix, &source->mix, sizeof(AXPBMIX));
    }

    if (sync & AX_SYNC_ITD_SHIFT) {
        target->itd.targetShiftL = source->itd.targetShiftL;
        target->itd.targetShiftR = source->itd.targetShiftR;
    } else if (sync & AX_SYNC_ITD) {
        u32* samples;
        u32 i;

        COPY_PARAMETERS(target->itd, source->itd, u16);
        samples = voice->itdBuffer;
        for (i = 0; i < sizeof(AXITDBuffer) / sizeof(u32); i++) {
            *samples = 0;
            samples++;
        }
    }

    if (sync & AX_SYNC_DPOP) {
        memcpy(&target->dpop, &source->dpop, sizeof(AXPBDPOP));
    }

    if (sync & AX_SYNC_VE_DELTA) {
        source->ve.currentVolume = target->ve.currentVolume;
        target->ve.currentDelta = source->ve.currentDelta;
    } else if (sync & AX_SYNC_VE) {
        target->ve.currentVolume = source->ve.currentVolume;
        target->ve.currentDelta = source->ve.currentDelta;
    }

    if (sync & (AX_SYNC_LOOP_FLAG | AX_SYNC_LOOP_ADDR | AX_SYNC_END_ADDR | AX_SYNC_CURRENT_ADDR)) {
        if (sync & AX_SYNC_LOOP_FLAG) {
            target->addr.loopFlag = source->addr.loopFlag;
        }
        if (sync & AX_SYNC_LOOP_ADDR) {
            *(u32*)&target->addr.loopAddressHi = *(u32*)&source->addr.loopAddressHi;
        }
        if (sync & AX_SYNC_END_ADDR) {
            *(u32*)&target->addr.endAddressHi = *(u32*)&source->addr.endAddressHi;
        }
        if (sync & AX_SYNC_CURRENT_ADDR) {
            *(u32*)&target->addr.currentAddressHi = *(u32*)&source->addr.currentAddressHi;
        } else {
            *(u32*)&source->addr.currentAddressHi = *(u32*)&target->addr.currentAddressHi;
        }
    } else if (sync & AX_SYNC_ADDR) {
        COPY_PARAMETERS(target->addr, source->addr, u32);
    } else {
        source->addr.currentAddressHi = target->addr.currentAddressHi;
        source->addr.currentAddressLo = target->addr.currentAddressLo;
    }

    if (sync & AX_SYNC_ADPCM) {
        COPY_PARAMETERS(target->adpcm, source->adpcm, u32);
    }

    if (sync & AX_SYNC_SRC_RATIO) {
        target->src.ratioHi = source->src.ratioHi;
        target->src.ratioLo = source->src.ratioLo;
    } else if (sync & AX_SYNC_SRC) {
        COPY_PARAMETERS(target->src, source->src, u16);
    }

    if (sync & AX_SYNC_ADPCM_LOOP) {
        COPY_PARAMETERS(target->adpcmLoop, source->adpcmLoop, u16);
    }

    if (sync & AX_SYNC_LPF_COEFS) {
        target->lpf.a0 = source->lpf.a0;
        target->lpf.b0 = source->lpf.b0;
    } else if (sync & AX_SYNC_LPF) {
        COPY_PARAMETERS(target->lpf, source->lpf, u16);
    }

    if (sync & AX_SYNC_BIQUAD_COEFS) {
        target->biquad.b0 = source->biquad.b0;
        target->biquad.b1 = source->biquad.b1;
        target->biquad.b2 = source->biquad.b2;
        target->biquad.a1 = source->biquad.a1;
        target->biquad.a2 = source->biquad.a2;
    } else if (sync & AX_SYNC_BIQUAD) {
        COPY_PARAMETERS(target->biquad, source->biquad, u16);
    }

    if (sync & AX_SYNC_REMOTE) {
        target->remote = source->remote;
    }

    if (sync & AX_SYNC_REMOTE_MIXER_CTRL) {
        target->rmtMixerCtrl = source->rmtMixerCtrl;
    }

    if (sync & AX_SYNC_REMOTE_MIX) {
        memcpy(&target->rmtMix, &source->rmtMix, sizeof(AXPBRMTMIX));
    }

    if (sync & AX_SYNC_REMOTE_DPOP) {
        memcpy(&target->rmtDpop, &source->rmtDpop, sizeof(AXPBRMTDPOP));
    }

    if (sync & AX_SYNC_REMOTE_SRC) {
        memcpy(&target->rmtSrc, &source->rmtSrc, sizeof(AXPBRMTSRC));
    }

    if (sync & AX_SYNC_REMOTE_LPF_COEFS) {
        target->rmtIIR.lpf.a0 = source->rmtIIR.lpf.a0;
        target->rmtIIR.lpf.b0 = source->rmtIIR.lpf.b0;
    } else if (sync & AX_SYNC_REMOTE_BIQUAD_COEFS) {
        target->rmtIIR.biquad.b0 = source->rmtIIR.biquad.b0;
        target->rmtIIR.biquad.b1 = source->rmtIIR.biquad.b1;
        target->rmtIIR.biquad.b2 = source->rmtIIR.biquad.b2;
        target->rmtIIR.biquad.a1 = source->rmtIIR.biquad.a1;
        target->rmtIIR.biquad.a2 = source->rmtIIR.biquad.a2;
    } else if (sync & AX_SYNC_REMOTE_IIR) {
        COPY_PARAMETERS(target->rmtIIR, source->rmtIIR, u16);
    }
}

// Stops a voice that does not fit in the time of the DSP
static void DumpVPB(AXVPB* voice) {
    AXPB* pb = &__AXPB[voice->index];

    if (pb->state == AX_VOICE_RUN) {
        __AXDepopVoice(pb);
    }
    voice->pb.state = AX_VOICE_STOP;
    pb->state = AX_VOICE_STOP;
    __AXPushCallbackStack(voice);
}

void __AXSyncPBs(u32 usedCycles) {
    u32 cycles;
    u32 priority;
    AXVPB* voice;

    __AXNumVoices = 0;

    DCInvalidateRange(__AXPB, __AXMaxVoices * sizeof(AXPB));
    DCInvalidateRange(__AXITD, __AXMaxVoices * sizeof(AXITDBuffer));

    cycles = 32 + __AXGetCommandListCycles() + __AXMaxVoices * 600 + usedCycles;

    for (priority = AX_PRIORITY_MAX; priority > AX_PRIORITY_FREE; priority--) {
        for (voice = __AXGetStackHead(priority); voice != NULL; voice = voice->next) {
            if (voice->pb.itd.on == TRUE) {
                cycles += 129;
            }

            if (voice->depop) {
                __AXDepopVoice(&__AXPB[voice->index]);
            }

            if (voice->pb.state == AX_VOICE_RUN) {
                cycles += 387;
                if (voice->pb.lpf.on) {
                    cycles += 309;
                }
                if (voice->pb.biquad.on) {
                    cycles += 1024;
                }
                if (voice->pb.itd.on == TRUE) {
                    cycles += 27;
                }

                cycles += GetSrcCycles(voice->pb.srcSelect, &voice->pb.src);
                cycles += __AXMixCycles[voice->pb.mixerCtrl & 31] + __AXMixCycles[(voice->pb.mixerCtrl >> 16) & 31] +
                          __AXMixCycles[(voice->pb.mixerCtrl >> 21) & 31] +
                          __AXMixCycles[(voice->pb.mixerCtrl >> 26) & 31];

                if (voice->pb.remote == TRUE) {
                    cycles += 613;
                    if (voice->pb.rmtIIR.lpf.on == AX_FILTER_LPF) {
                        cycles += 118;
                    } else if (voice->pb.rmtIIR.biquad.on == AX_FILTER_BIQUAD) {
                        cycles += 834;
                    }
                    cycles += __AXRmtMixCycles[voice->pb.rmtMixerCtrl & 3] +
                              __AXRmtMixCycles[(voice->pb.rmtMixerCtrl >> 2) & 3] +
                              __AXRmtMixCycles[(voice->pb.rmtMixerCtrl >> 4) & 3] +
                              __AXRmtMixCycles[(voice->pb.rmtMixerCtrl >> 6) & 3] +
                              __AXRmtMixCycles[(voice->pb.rmtMixerCtrl >> 8) & 3] +
                              __AXRmtMixCycles[(voice->pb.rmtMixerCtrl >> 10) & 3] +
                              __AXRmtMixCycles[(voice->pb.rmtMixerCtrl >> 12) & 3] +
                              __AXRmtMixCycles[(voice->pb.rmtMixerCtrl >> 14) & 3];
                }

                if (__AXMaxDspCycles > cycles) {
                    __AXServiceVPB(voice);
                } else {
                    DumpVPB(voice);
                }
            } else {
                __AXServiceVPB(voice);
            }

            voice->sync = 0;
            voice->depop = FALSE;
        }
    }

    __AXRecDspCycles = cycles;

    for (voice = __AXGetStackHead(AX_PRIORITY_FREE); voice != NULL; voice = voice->next) {
        if (voice->depop) {
            __AXDepopVoice(&__AXPB[voice->index]);
        }
        voice->depop = FALSE;
        __AXPB[voice->index].state = AX_VOICE_STOP;
    }

    DCFlushRange(__AXPB, __AXMaxVoices * sizeof(AXPB));
    DCFlushRange(__AXITD, __AXMaxVoices * sizeof(AXITDBuffer));
}

AXPB* __AXGetPBs(void) {
    return __AXPB;
}

void __AXSetPBDefault(AXVPB* voice) {
    voice->pb.state = AX_VOICE_STOP;
    voice->pb.itd.on = FALSE;
    voice->sync = AX_SYNC_STATE | AX_SYNC_ITD | AX_SYNC_LPF | AX_SYNC_BIQUAD | AX_SYNC_REMOTE | AX_SYNC_REMOTE_SRC |
                  AX_SYNC_REMOTE_IIR;
    voice->pb.lpf.on = AX_FILTER_OFF;
    voice->pb.biquad.on = AX_FILTER_OFF;
    voice->pb.remote = FALSE;
    voice->pb.rmtIIR.lpf.on = AX_FILTER_OFF;
    voice->pb.rmtSrc.currentAddressFrac = 0;
    voice->pb.rmtSrc.lastSamples[0] = 0;
    voice->pb.rmtSrc.lastSamples[1] = 0;
    voice->pb.rmtSrc.lastSamples[2] = 0;
    voice->pb.rmtSrc.lastSamples[3] = 0;
}

static u32 GetSrcCycles(u16 select, const AXPBSRC* src) {
    u32 ratio = src->ratioHi << 16 | src->ratioLo;

    if (select == 0) {
        return (ratio * 512 + 0x8000) / 0x10000 + 1561;
    }
    if (select == 1) {
        return (ratio * 512 + 0x8000) / 0x10000 + 1466;
    }
    return 605;
}

void __AXVPBInit(void) {
    __AXMaxVoices = AX_MAX_VOICES;
    __AXPB = __s_AXPB;
    __AXITD = __s_AXITD;
    __AXVPB = __s_AXVPB;
    __AXVPBInitCommon();
}

static void __AXVPBInitCommon(void) {
    u32 i;
    u32* clear;

    __AXMaxDspCycles = OS_BUS_CLOCK / 667;
    __AXRecDspCycles = 0;

    for (clear = (u32*)__AXPB, i = __AXMaxVoices * (sizeof(AXPB) / sizeof(u32)); i > 0; i--) {
        *clear++ = 0;
    }
    for (clear = (u32*)__AXITD, i = __AXMaxVoices * (sizeof(AXITDBuffer) / sizeof(u32)); i > 0; i--) {
        *clear++ = 0;
    }
    for (clear = (u32*)__AXVPB, i = __AXMaxVoices * (sizeof(AXVPB) / sizeof(u32)); i > 0; i--) {
        *clear++ = 0;
    }

    for (i = 0; i < __AXMaxVoices; i++) {
        AXPB* pb = &__AXPB[i];
        AXITDBuffer* itd = &__AXITD[i];
        AXVPB* voice = &__AXVPB[i];

        voice->index = i;
        voice->itdBuffer = itd;
        __AXSetPBDefault(voice);

        if (i == __AXMaxVoices - 1) {
            pb->nextHi = pb->nextLo = 0;
            voice->pb.nextHi = voice->pb.nextLo = 0;
        } else {
            voice->pb.nextHi = ADDRESS_HIGH((u32)pb + sizeof(AXPB));
            voice->pb.nextLo = ADDRESS_LOW((u32)pb + sizeof(AXPB));
            pb->nextHi = ADDRESS_HIGH((u32)pb + sizeof(AXPB));
            pb->nextLo = ADDRESS_LOW((u32)pb + sizeof(AXPB));
        }

        voice->pb.currHi = ADDRESS_HIGH(pb);
        voice->pb.currLo = ADDRESS_LOW(pb);
        pb->currHi = ADDRESS_HIGH(pb);
        pb->currLo = ADDRESS_LOW(pb);

        voice->pb.itd.bufferHi = ADDRESS_HIGH(itd);
        voice->pb.itd.bufferLo = ADDRESS_LOW(itd);
        pb->itd.bufferHi = ADDRESS_HIGH(itd);
        pb->itd.bufferLo = ADDRESS_LOW(itd);

        voice->priority = AX_PRIORITY_MIN;
        __AXPushFreeStack(voice);
    }

    DCFlushRange(__AXPB, __AXMaxVoices * sizeof(AXPB));
}

void AXSetVoiceState(AXVPB* voice, u16 state) {
    BOOL enabled = OSDisableInterrupts();

    if (voice->pb.state == state) {
        OSRestoreInterrupts(enabled);
        return;
    }

    voice->pb.state = state;
    voice->sync |= AX_SYNC_STATE;
    if (state == AX_VOICE_STOP) {
        voice->depop = TRUE;
    }

    OSRestoreInterrupts(enabled);
}

// Sets which samples to play. The parameters of the decoder come right after the addresses, and for samples that are
// not compressed the only one that is not zero is the gain.
void AXSetVoiceAddr(AXVPB* voice, AXPBADDR* addr) {
    BOOL enabled = OSDisableInterrupts();
    u32* target = (u32*)&voice->pb.addr;
    const u32* source = (u32*)addr;

    *target = *source;
    target++;
    source++;
    *target = *source;
    target++;
    source++;
    *target = *source;
    target++;
    source++;
    *target = *source;

    switch (addr->format) {
        case AX_FORMAT_PCM16:
            target++;
            *target++ = 0;
            *target++ = 0;
            *target++ = 0;
            *target++ = 0;
            *target++ = 0;
            *target++ = 0;
            *target++ = 0;
            *target++ = 0;
            *target++ = 0x08000000;
            *target = 0;
            break;
        case AX_FORMAT_PCM8:
            target++;
            *target++ = 0;
            *target++ = 0;
            *target++ = 0;
            *target++ = 0;
            *target++ = 0;
            *target++ = 0;
            *target++ = 0;
            *target++ = 0;
            *target++ = 0x01000000;
            *target = 0;
            break;
        case AX_FORMAT_ADPCM:
        default:
            break;
    }

    voice->sync &= ~(AX_SYNC_LOOP_FLAG | AX_SYNC_LOOP_ADDR | AX_SYNC_END_ADDR | AX_SYNC_CURRENT_ADDR);
    voice->sync |= AX_SYNC_ADDR | AX_SYNC_ADPCM;

    OSRestoreInterrupts(enabled);
}

// Calculates a low-pass filter that starts at the given frequency
void AXGetLpfCoefs(u16 frequency, u16* a0, u16* b0) {
    f32 term = 2.0f - (f32)cos(2 * PI * frequency / AX_SAMPLE_RATE);
    f32 pole = (f32)sqrt(term * term - 1.0f) - term;

    *b0 = 32768 * -pole;
    *a0 = 32767 - *b0;
}

void AXSetMaxDspCycles(u32 cycles) {
    __AXMaxDspCycles = cycles;
}

s32 AXGetMaxVoices(void) {
    return __AXMaxVoices;
}
