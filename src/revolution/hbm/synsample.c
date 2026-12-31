#include "revolution/hbm/synprivate.h"

enum {
    SAMPLE_ADPCM,
    SAMPLE_PCM16,
    SAMPLE_PCM8,
};

// The first word of AXPBADDR has the flag and then the format
#define LOOP_FLAG 0x10000

// The gain of a format without compression, in the first half of the word
#define PCM16_GAIN (0x0800 << 16)
#define PCM8_GAIN (0x0100 << 16)

#define SAMPLES_PER_BLOCK 14
#define NIBBLES_PER_BLOCK 16

// Each block starts with a header of 2 nibbles
static u32 __HBMSYNGetNibbleAddress(u32 sample) {
    u32 blocks = sample / SAMPLES_PER_BLOCK;
    u32 rest = sample % SAMPLES_PER_BLOCK;

    return 2 + blocks * NIBBLES_PER_BLOCK + rest;
}

static void __HBMSYNSetupAdpcm(HBMSYNVOICE* voice) {
    AXVPB* axvpb = voice->axvpb;

    if (voice->region->loopStart + voice->region->loopLength != 0) {
        u32 start;
        u32 loop;
        u32 end;
        u32* addr;
        u32* adpcm;
        u16* adpcmLoop;

        adpcm = (u32*)voice->adpcm;
        voice->type = HBMSYN_VOICE_LOOPED;
        start = voice->synth->samplesBaseNibble + voice->sample->offset;
        loop = start + __HBMSYNGetNibbleAddress(voice->region->loopStart);
        end = start + __HBMSYNGetNibbleAddress(voice->region->loopStart + voice->region->loopLength - 1);
        start += 2;
        addr = (u32*)&axvpb->pb.addr;
        *addr++ = LOOP_FLAG | AX_FORMAT_ADPCM;
        *addr++ = loop;
        *addr++ = end;
        *addr++ = start;
        *addr++ = *adpcm++;
        *addr++ = *adpcm++;
        *addr++ = *adpcm++;
        *addr++ = *adpcm++;
        *addr++ = *adpcm++;
        *addr++ = *adpcm++;
        *addr++ = *adpcm++;
        *addr++ = *adpcm++;
        *addr++ = *adpcm++;
        *addr = *adpcm;
        adpcmLoop = (u16*)++adpcm;
        axvpb->pb.adpcmLoop.predScale = *adpcmLoop++;
        axvpb->pb.adpcmLoop.yn1 = *adpcmLoop++;
        axvpb->pb.adpcmLoop.yn2 = *adpcmLoop;
        axvpb->sync &= ~(AX_SYNC_LOOP_FLAG | AX_SYNC_LOOP_ADDR | AX_SYNC_END_ADDR | AX_SYNC_CURRENT_ADDR);
        axvpb->sync |= AX_SYNC_ADDR | AX_SYNC_ADPCM | AX_SYNC_ADPCM_LOOP;
    } else {
        u32 start;
        u32 loop;
        u32 end;
        u32* addr;
        u32* adpcm;

        adpcm = (u32*)voice->adpcm;
        voice->type = HBMSYN_VOICE_ONESHOT;
        start = voice->synth->samplesBaseNibble + voice->sample->offset;
        loop = voice->synth->samplesBaseNibble + voice->sample->offset;
        end = start + __HBMSYNGetNibbleAddress(voice->sample->length - 1);
        start += 2;
        addr = (u32*)&axvpb->pb.addr;
        *addr++ = AX_FORMAT_ADPCM;
        *addr++ = loop;
        *addr++ = end;
        *addr++ = start;
        *addr++ = *adpcm++;
        *addr++ = *adpcm++;
        *addr++ = *adpcm++;
        *addr++ = *adpcm++;
        *addr++ = *adpcm++;
        *addr++ = *adpcm++;
        *addr++ = *adpcm++;
        *addr++ = *adpcm++;
        *addr++ = *adpcm++;
        *addr = *adpcm;
        axvpb->sync &= ~(AX_SYNC_LOOP_FLAG | AX_SYNC_LOOP_ADDR | AX_SYNC_END_ADDR | AX_SYNC_CURRENT_ADDR);
        axvpb->sync |= AX_SYNC_ADDR | AX_SYNC_ADPCM;
    }
}

static void __HBMSYNSetupPcm16(HBMSYNVOICE* voice) {
    AXVPB* axvpb = voice->axvpb;

    if (voice->region->loopStart + voice->region->loopLength != 0) {
        u32 start;
        u32 loop;
        u32 end;
        u32* addr;

        voice->type = HBMSYN_VOICE_LOOPED;
        start = voice->synth->samplesBaseWord + voice->sample->offset;
        loop = start + voice->region->loopStart;
        end = loop + voice->region->loopLength - 1;
        addr = (u32*)&axvpb->pb.addr;
        *addr++ = LOOP_FLAG | AX_FORMAT_PCM16;
        *addr++ = loop;
        *addr++ = end;
        *addr++ = start;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = PCM16_GAIN;
        *addr = 0;
    } else {
        u32 start;
        u32 loop;
        u32 end;
        u32* addr;

        voice->type = HBMSYN_VOICE_ONESHOT;
        start = voice->synth->samplesBaseWord + voice->sample->offset;
        loop = voice->synth->samplesBaseWord + voice->sample->offset;
        end = start + voice->sample->length - 1;
        addr = (u32*)&axvpb->pb.addr;
        *addr++ = AX_FORMAT_PCM16;
        *addr++ = loop;
        *addr++ = end;
        *addr++ = start;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = PCM16_GAIN;
        *addr = 0;
    }
    axvpb->sync &= ~(AX_SYNC_LOOP_FLAG | AX_SYNC_LOOP_ADDR | AX_SYNC_END_ADDR | AX_SYNC_CURRENT_ADDR);
    axvpb->sync |= AX_SYNC_ADDR | AX_SYNC_ADPCM;
}

static void __HBMSYNSetupPcm8(HBMSYNVOICE* voice) {
    AXVPB* axvpb = voice->axvpb;

    if (voice->region->loopStart + voice->region->loopLength != 0) {
        u32 start;
        u32 loop;
        u32 end;
        u32* addr;

        voice->type = HBMSYN_VOICE_LOOPED;
        start = voice->synth->samplesBaseByte + voice->sample->offset;
        loop = start + voice->region->loopStart;
        end = loop + voice->region->loopLength - 1;
        addr = (u32*)&axvpb->pb.addr;
        *addr++ = LOOP_FLAG | AX_FORMAT_PCM8;
        *addr++ = loop;
        *addr++ = end;
        *addr++ = start;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = PCM8_GAIN;
        *addr = 0;
    } else {
        u32 start;
        u32 loop;
        u32 end;
        u32* addr;

        voice->type = HBMSYN_VOICE_ONESHOT;
        start = voice->synth->samplesBaseByte + voice->sample->offset;
        loop = voice->synth->samplesBaseByte + voice->sample->offset;
        end = start + voice->sample->length - 1;
        addr = (u32*)&axvpb->pb.addr;
        *addr++ = AX_FORMAT_PCM8;
        *addr++ = loop;
        *addr++ = end;
        *addr++ = start;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = 0;
        *addr++ = PCM8_GAIN;
        *addr = 0;
    }
    axvpb->sync &= ~(AX_SYNC_LOOP_FLAG | AX_SYNC_LOOP_ADDR | AX_SYNC_END_ADDR | AX_SYNC_CURRENT_ADDR);
    axvpb->sync |= AX_SYNC_ADDR | AX_SYNC_ADPCM;
}

void __HBMSYNSetupSample(HBMSYNVOICE* voice) {
    switch (voice->sample->format) {
    case SAMPLE_ADPCM:
        __HBMSYNSetupAdpcm(voice);
        break;
    case SAMPLE_PCM16:
        __HBMSYNSetupPcm16(voice);
        break;
    case SAMPLE_PCM8:
        __HBMSYNSetupPcm8(voice);
        break;
    }
}
