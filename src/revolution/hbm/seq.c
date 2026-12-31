#include "revolution/ax.h"
#include "revolution/hbm/seq.h"
#include "revolution/hbm/syn.h"
#include "revolution/os.h"
#include "revolution/os/OSInterrupt.h"

// It does nothing in a release, but it still counts for the size that decides the inlining
#define ASSERT(condition) ((void)0)

#define TRACK_MAGIC 'MTrk'

enum {
    MIDI_CONTROL_CHANGE = 0xB0,
    MIDI_SYSEX_BEGIN = 0xF0,
    MIDI_SYSEX_END = 0xF7,
    MIDI_META_EVENT = 0xFF,
};

enum {
    META_END_OF_TRACK = 0x2F,
    META_SET_TEMPO = 0x51,
};

enum {
    CONTROLLER_ALL_NOTES_OFF = 0x7B,
};

enum {
    TRACK_STATE_STOP,
    TRACK_STATE_RUN,
    TRACK_STATE_RUNLOOPED,
};

// The bytes of data after each status, from 0x80
static u8 __HBMSEQMidiEventLength[128] = {
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    0, 0, 2, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

static HBMSEQSEQUENCE* __HBMSEQSequenceList;
static BOOL sInitialized;

static void __HBMSEQPushSequenceList(HBMSEQSEQUENCE* sequence) {
    BOOL enabled = OSDisableInterrupts();

    if (__HBMSEQSequenceList != NULL) {
        sequence->next = __HBMSEQSequenceList;
    } else {
        sequence->next = NULL;
    }
    __HBMSEQSequenceList = sequence;
    OSRestoreInterrupts(enabled);
}

static void __HBMSEQRemoveSequenceFromList(HBMSEQSEQUENCE* sequence) {
    BOOL enabled = OSDisableInterrupts();
    HBMSEQSEQUENCE* it = __HBMSEQSequenceList;

    __HBMSEQSequenceList = NULL;
    while (it != NULL) {
        HBMSEQSEQUENCE* next = it->next;
        if (it != sequence) {
            __HBMSEQPushSequenceList(it);
        }
        it = next;
    }
    OSRestoreInterrupts(enabled);
}

// A number of variable length: 7 bits in each byte, and the last bit tells if there are more
static u32 __HBMSEQGetIntTrack(HBMSEQTRACK* track) {
    u32 value;

    ASSERT(track);
    value = *track->current & 0x7F;
    while (*track->current & 0x80) {
        track->current++;
        value = (value << 7) + (*track->current & 0x7F);
    }
    track->current++;
    return value;
}

static void __HBMSEQHandleSysExEvent(HBMSEQTRACK* track) {
    u32 length;

    ASSERT(track);
    length = __HBMSEQGetIntTrack(track);
    track->current += length;
}

static void __HBMSEQSetTicksPerFrame(HBMSEQTRACK* track, f32 beatsPerSec) {
    HBMSEQSEQUENCE* sequence;

    ASSERT(track);
    sequence = track->sequence;
    track->beatsPerSec = beatsPerSec;
    track->ticksPerFrame =
        AX_SAMPLES_PER_FRAME / ((f32)AX_SAMPLE_RATE / beatsPerSec / sequence->timeFormat) * 65536.0f;
}

static void __HBMSEQTempoMetaEvent(HBMSEQTRACK* track) {
    u32 data; // Microseconds of a beat
    f32 beatsPerSec;

    data = *track->current;
    track->current++;
    data = (data << 8) + *track->current;
    track->current++;
    data = (data << 8) + *track->current;
    track->current++;
    beatsPerSec = 1000000.0f / data;
    __HBMSEQSetTicksPerFrame(track, beatsPerSec);
}

static void __HBMSEQTrackEnd(HBMSEQTRACK* track) {
    HBMSEQSEQUENCE* sequence;

    ASSERT(track);
    sequence = track->sequence;
    sequence->tracksRunning--;
    track->state = TRACK_STATE_STOP;
    if (sequence->tracksRunning == 0) {
        sequence->end = TRUE;
    }
}

static void __HBMSEQHandleMetaEvent(HBMSEQTRACK* track) {
    u8 type;
    u32 length;

    ASSERT(track);
    type = *track->current;
    track->current++;
    switch (type) {
    case META_END_OF_TRACK:
        __HBMSEQTrackEnd(track);
        break;
    case META_SET_TEMPO:
        length = __HBMSEQGetIntTrack(track);
        __HBMSEQTempoMetaEvent(track);
        break;
    default:
        length = __HBMSEQGetIntTrack(track);
        track->current += length;
        break;
    }
}

static void __HBMSEQHandleSynthEvent(HBMSYNSYNTH* synth, HBMSEQTRACK* track) {
    u8 message[3];
    u32 length;

    length = __HBMSEQMidiEventLength[track->status - 0x80];
    message[0] = track->status;
    switch (length) {
    case 0:
        break;
    case 1:
        message[1] = *track->current;
        track->current++;
        break;
    case 2:
        message[1] = *track->current;
        track->current++;
        message[2] = *track->current;
        track->current++;
        break;
    }
    HBMSYNMidiInput(synth, message);
}

static void __HBMSEQRunEvent(HBMSYNSYNTH* synth, HBMSEQTRACK* track) {
    u8 event;

    ASSERT(synth);
    ASSERT(track);
    // Without a status, the event uses the one of the last event
    event = *track->current;
    if (event >= 0x80) {
        track->status = event;
        track->current++;
    }
    switch (track->status) {
    case MIDI_SYSEX_BEGIN:
    case MIDI_SYSEX_END:
        __HBMSEQHandleSysExEvent(track);
        break;
    case MIDI_META_EVENT:
        __HBMSEQHandleMetaEvent(track);
        break;
    default:
        __HBMSEQHandleSynthEvent(synth, track);
        break;
    }
    if (track->current >= track->end) {
        __HBMSEQTrackEnd(track);
    }
}

static void __HBMSEQInitTracks(HBMSEQSEQUENCE* sequence, u8* data, int numTracks) {
    int i = 0;
    u8* p = data;

    for (; numTracks != 0; numTracks--, i++) {
        u32 magic;
        u32 size;
    nextChunk:
        magic = *(u32*)p;
        p += sizeof(u32);
        size = *(u32*)p;
        p += sizeof(u32);
        if (magic == TRACK_MAGIC) {
            HBMSEQTRACK* track = sequence->track + i;
            track->sequence = sequence;
            track->start = p;
            track->end = p + size;
            track->current = p;
            // 120 beats in a minute
            track->defaultTicksPerFrame = AX_SAMPLES_PER_FRAME / (16000.0f / sequence->timeFormat) * 65536.0f;
            track->state = TRACK_STATE_STOP;
            p += size;
        } else {
            p += size;
            goto nextChunk;
        }
    }
}

static void __HBMSEQReadHeader(HBMSEQSEQUENCE* sequence, u8* midi) {
    u8* p = midi;
    u32 size;
    u32 type;

    ASSERT(*(u32*)p == 'MThd');
    p += sizeof(u32);
    size = *(u32*)p;
    p += sizeof(u32);
    type = *(u16*)p;
    p += sizeof(u16);
    sequence->numTracks = *(u16*)p;
    p += sizeof(u16);
    sequence->timeFormat = *(s16*)p;
    p += sizeof(s16);
    ASSERT(sequence->timeFormat >= 0);
    size -= sizeof(u16) + sizeof(u16) + sizeof(s16);
    p += size;
    switch (type) {
    case 0:
        sequence->numTracks = 1;
        __HBMSEQInitTracks(sequence, p, 1);
        break;
    case 1:
        ASSERT(sequence->numTracks < HBMSEQ_MAX_TRACKS);
        __HBMSEQInitTracks(sequence, p, sequence->numTracks);
        break;
    default:
        ASSERT(FALSE);
        break;
    }
    sequence->tracksRunning = sequence->numTracks;
}

void HBMSEQInit(void) {
    if (!sInitialized) {
        __HBMSEQSequenceList = NULL;
        sInitialized = TRUE;
    }
}

void HBMSEQQuit(void) {
    __HBMSEQSequenceList = NULL;
    sInitialized = FALSE;
}

void HBMSEQRunAudioFrame(void) {
    HBMSEQSEQUENCE* sequence = __HBMSEQSequenceList;

    if (!sInitialized) {
        return;
    }
    for (; sequence != NULL; sequence = sequence->next) {
        if (sequence->state == HBMSEQ_STATE_RUN || sequence->state == HBMSEQ_STATE_RUNLOOPED) {
            for (u32 i = 0; i < sequence->numTracks; i++) {
                HBMSEQTRACK* track = &sequence->track[i];
                if (track->state == TRACK_STATE_RUN || track->state == TRACK_STATE_RUNLOOPED) {
                    u32 ticks = track->ticksPerFrame;
                    if (track->delay > ticks) {
                        track->delay -= ticks;
                        continue;
                    }
                    while (ticks >= track->delay) {
                        ticks -= track->delay;
                        __HBMSEQRunEvent(&sequence->synth, track);
                        if (track->state == TRACK_STATE_STOP) {
                            break;
                        }
                        track->delay = __HBMSEQGetIntTrack(track) << 16;
                    }
                    track->delay -= ticks;
                }
            }
        }
        if (sequence->end) {
            if (sequence->state == HBMSEQ_STATE_RUNLOOPED) {
                HBMSEQSetState(sequence, HBMSEQ_STATE_STOP);
                HBMSEQSetState(sequence, HBMSEQ_STATE_RUNLOOPED);
            } else {
                HBMSEQSetState(sequence, HBMSEQ_STATE_STOP);
            }
        }
    }
}

void HBMSEQAddSequence(HBMSEQSEQUENCE* sequence, u8* midi, u8* wavetable, u8* samples, u8* zeros) {
    ASSERT(sequence);
    ASSERT(midi);
    ASSERT(wavetable);
    ASSERT(samples);
    HBMSYNInitSynth(&sequence->synth, wavetable, samples, zeros);
    sequence->state = HBMSEQ_STATE_STOP;
    __HBMSEQReadHeader(sequence, midi);
    __HBMSEQPushSequenceList(sequence);
}

void HBMSEQRemoveSequence(HBMSEQSEQUENCE* sequence) {
    ASSERT(sequence);
    __HBMSEQRemoveSequenceFromList(sequence);
    HBMSYNQuitSynth(&sequence->synth);
}

void HBMSEQSetState(HBMSEQSEQUENCE* sequence, HBMSEQSTATE state) {
    int i;

    ASSERT(sequence);
    switch (state) {
    case HBMSEQ_STATE_RUN:
    case HBMSEQ_STATE_RUNLOOPED:
        if (sequence->state == HBMSEQ_STATE_STOP) {
            BOOL enabled = OSDisableInterrupts();
            for (i = 0; i < sequence->numTracks; i++) {
                HBMSEQTRACK* track = &sequence->track[i];
                track->current = track->start;
                track->ticksPerFrame = track->defaultTicksPerFrame;
                track->delay = __HBMSEQGetIntTrack(track) << 16;
                track->state = TRACK_STATE_RUN;
            }
            sequence->tracksRunning = sequence->numTracks;
            OSRestoreInterrupts(enabled);
        }
        sequence->end = FALSE;
        break;

    case HBMSEQ_STATE_STOP:
    case HBMSEQ_STATE_PAUSE:
        for (i = 0; i < HBMSYN_NUM_MIDI_CHANNELS; i++) {
            BOOL enabled = OSDisableInterrupts();
            u8 message[3];
            message[0] = MIDI_CONTROL_CHANGE | i;
            message[1] = CONTROLLER_ALL_NOTES_OFF;
            message[2] = 0;
            HBMSYNMidiInput(&sequence->synth, message);
            OSRestoreInterrupts(enabled);
        }
        break;
    }
    sequence->state = state;
}

HBMSEQSTATE HBMSEQGetState(HBMSEQSEQUENCE* sequence) {
    ASSERT(sequence);
    return sequence->state;
}

void HBMSEQSetVolume(HBMSEQSEQUENCE* sequence, s32 volume) {
    ASSERT(sequence);
    HBMSYNSetMasterVolume(&sequence->synth, volume);
}
