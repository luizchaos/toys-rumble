#include "revolution/ax.h"
#include "revolution/hbm/mix.h"
#include "revolution/hbm/synprivate.h"

// AX took the voice back, to give it to another sound
void __HBMSYNClearVoiceReferences(void* freed) {
    AXVPB* axvpb;
    HBMSYNSYNTH* synth;
    HBMSYNVOICE* voice;
    int index;

    axvpb = (AXVPB*)freed;
    synth = (HBMSYNSYNTH*)axvpb->userContext;
    index = HBMGetIndex(axvpb->index);
    HBMFreeIndex(index);
    voice = __HBMSYNVoice + index;
    HBMMIXReleaseChannel(axvpb);
    if (synth->voice[voice->midiChannel][voice->keyNum] == voice) {
        synth->voice[voice->midiChannel][voice->keyNum] = NULL;
    }
    voice->synth = NULL;
    synth->notes--;
}

void __HBMSYNSetVoiceToRelease(HBMSYNVOICE* voice) {
    voice->veState = HBMSYN_VE_RELEASE;
}

void __HBMSYNServiceVoice(int index) {
    HBMSYNVOICE* voice = __HBMSYNVoice + index;
    HBMSYNSYNTH* synth = voice->synth;

    if (synth == NULL) {
        return;
    }

    if (voice->type == HBMSYN_VOICE_ONESHOT && voice->axvpb->pb.state == AX_VOICE_STOP) {
        if (synth->voice[voice->midiChannel][voice->keyNum] == voice) {
            synth->voice[voice->midiChannel][voice->keyNum] = NULL;
        }
        voice->veState = HBMSYN_VE_END;
    }
    __HBMSYNRunVolumeEnvelope(voice);
    if (voice->veState == HBMSYN_VE_END) {
        voice->synth = NULL;
        HBMMIXReleaseChannel(voice->axvpb);
        HBMFreeIndexByKey(voice->axvpb->index);
        AXFreeVoice(voice->axvpb);
        synth->notes--;
    } else {
        __HBMSYNUpdateMix(voice);
        __HBMSYNUpdateSrc(voice);
    }
}
