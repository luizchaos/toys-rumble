#include "revolution/ax.h"
#include "revolution/hbm/mix.h"
#include "revolution/hbm/synprivate.h"
#include "revolution/os.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSAddress.h"

static HBMSYNSYNTH* __HBMSYNSynthList;
HBMSYNVOICE* __HBMSYNVoice;
static HBMSYNVOICE sVoices[HBMSYN_MAX_VOICES];
static BOOL sInitialized;

static void __HBMSYNAddSynthToList(HBMSYNSYNTH* synth) {
    BOOL enabled = OSDisableInterrupts();

    if (__HBMSYNSynthList != NULL) {
        synth->next = __HBMSYNSynthList;
    } else {
        synth->next = NULL;
    }
    __HBMSYNSynthList = synth;
    OSRestoreInterrupts(enabled);
}

static void __HBMSYNRemoveSynthFromList(HBMSYNSYNTH* synth) {
    HBMSYNSYNTH* head;
    HBMSYNSYNTH* tail;
    HBMSYNSYNTH* it;
    BOOL enabled = OSDisableInterrupts();

    head = NULL;
    tail = NULL;
    for (it = __HBMSYNSynthList; it != NULL; it = it->next) {
        if (it != synth) {
            if (head != NULL) {
                tail->next = it;
                tail = it;
            } else {
                tail = it;
                head = tail;
            }
        }
    }
    if (tail != NULL) {
        tail->next = NULL;
    }
    __HBMSYNSynthList = head;
    OSRestoreInterrupts(enabled);
}

void HBMSYNInit(void) {
    int i;

    if (AXIsInit() && !sInitialized) {
        __HBMSYNVoice = sVoices;
        for (i = 0; i < HBMSYN_MAX_VOICES; i++) {
            __HBMSYNVoice[i].synth = NULL;
        }
        __HBMSYNSynthList = NULL;
        sInitialized = TRUE;
    }
}

void HBMSYNQuit(void) {
    __HBMSYNVoice = NULL;
    sInitialized = FALSE;
}

void HBMSYNRunAudioFrame(void) {
    int i;
    HBMSYNSYNTH* synth;

    if (!sInitialized) {
        return;
    }
    for (i = 0; i < HBMSYN_MAX_VOICES; i++) {
        __HBMSYNServiceVoice(i);
    }
    for (synth = __HBMSYNSynthList; synth != NULL; synth = synth->next) {
        __HBMSYNRunInputBufferEvents(synth);
    }
}

void HBMSYNInitSynth(HBMSYNSYNTH* synth, u8* wavetable, u8* samples, u8* zeros) {
    u32* offset;
    u32 address;
    u32 midiChannel;
    u32 note;

    offset = (u32*)wavetable;
    address = OSCachedToPhysical(samples);
    synth->percussiveInst = (WTINST*)(wavetable + *offset);
    offset++;
    synth->melodicInst = (WTINST*)(wavetable + *offset);
    offset++;
    synth->region = (WTREGION*)(wavetable + *offset);
    offset++;
    synth->art = (WTART*)(wavetable + *offset);
    offset++;
    synth->sample = (WTSAMPLE*)(wavetable + *offset);
    offset++;
    synth->adpcm = (WTADPCM*)(wavetable + *offset);
    offset++;
    synth->samplesBaseWord = address >> 1;
    synth->samplesBaseByte = address;
    synth->samplesBaseNibble = address << 1;
    synth->masterVolume = 0;
    __HBMSYNResetAllControllers(synth);
    synth->inputPosition = *synth->input;
    synth->inputCounter = 0;
    synth->notes = 0;
    for (midiChannel = 0; midiChannel < HBMSYN_NUM_MIDI_CHANNELS; midiChannel++) {
        for (note = 0; note < HBMSYN_NUM_MIDI_NOTES; note++) {
            synth->voice[midiChannel][note] = NULL;
        }
    }
    __HBMSYNAddSynthToList(synth);
}

void HBMSYNQuitSynth(HBMSYNSYNTH* synth) {
    int i;
    BOOL enabled = OSDisableInterrupts();

    if (synth->notes != 0) {
        for (i = 0; i < HBMSYN_MAX_VOICES; i++) {
            HBMSYNVOICE* voice = __HBMSYNVoice + i;
            if (voice->synth == synth) {
                HBMMIXReleaseChannel(voice->axvpb);
                HBMFreeIndexByKey(voice->axvpb->index);
                AXFreeVoice(voice->axvpb);
                voice->synth = NULL;
            }
        }
    }
    __HBMSYNRemoveSynthFromList(synth);
    OSRestoreInterrupts(enabled);
}

void HBMSYNMidiInput(HBMSYNSYNTH* synth, u8* input) {
    u8* from = input;

    *synth->inputPosition = *from;
    synth->inputPosition++;
    from++;
    *synth->inputPosition = *from;
    synth->inputPosition++;
    from++;
    *synth->inputPosition = *from;
    synth->inputPosition++;
    from++;
    synth->inputCounter++;
}

void HBMSYNSetMasterVolume(HBMSYNSYNTH* synth, s32 volume) {
    synth->masterVolume = volume << 16;
}
