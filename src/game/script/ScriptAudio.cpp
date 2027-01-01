// The functions that the scripts use for the sound
#include "game/audio/BSoundSource.h"
#include "game/audio/Sound.h"
#include "game/script/CPpuEngine.h"
#include "game/script/ScriptArguments.h"
#include "game/toys/PiiSpeciesData.h"
#include "game/world/BWorldObj.h"
#include "nw4r/snd_archive_player.h"

// The scripts can use the number of a sound, or its name in the sound archive
static inline u32 PopSoundID(NPpu::CEngine* engine) {
    u32 id = 0;
    if (engine->IsIntArgument()) {
        id = engine->PopInt();
    } else if (engine->IsStringArgument()) {
        nw4r::snd::SoundArchivePlayer& player = GetSoundArchivePlayer();
        const char* name = PopText(engine);
        id = player.GetSoundArchive().ConvertLabelStringToSoundId(name);
    } else {
        engine->PopReference();
    }
    return id;
}

int ScriptChangeBGM(NPpu::CEngine* engine) {
    ChangeBGM(PopSoundID(engine));
    engine->PushNull();
    return 0;
}

int ScriptPlaySE(NPpu::CEngine* engine) {
    PlaySE(engine->PopInt());
    engine->PushNull();
    return 0;
}

int ScriptContinueBGM(NPpu::CEngine* engine) {
    ContinueBGM(PopSoundID(engine));
    engine->PushNull();
    return 0;
}

int ScriptStopBGM(NPpu::CEngine* engine) {
    StopBGM(0.1f);
    engine->PushNull();
    return 0;
}

int StartObjectSE(NPpu::CEngine* engine) {
    u32 id = engine->PopInt();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        BSoundSource* source = dynamic_cast<BSoundSource*>(object);
        if (source != NULL) {
            source->StartSE(id);
        }
    }
    engine->PushNull();
    return 0;
}

int StopObjectSE(NPpu::CEngine* engine) {
    float fadeTime = 0.0f;
    if (engine->FetchArgumentCount() > 1) {
        fadeTime = engine->PopFloat();
    }
    BSoundSource* source = dynamic_cast<BSoundSource*>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (source != NULL) {
        source->StopSE(fadeTime);
    }
    engine->PushNull();
    return 0;
}

int GetObjectPitch(NPpu::CEngine* engine) {
    float pitch = 1.0f;
    BSoundSource* source = dynamic_cast<BSoundSource*>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (source != NULL) {
        pitch = source->GetPitch();
    }
    engine->PushFloat(pitch);
    return 0;
}

int SetObjectPitch(NPpu::CEngine* engine) {
    float pitch = engine->PopFloat();
    BSoundSource* source = dynamic_cast<BSoundSource*>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (source != NULL) {
        source->SetPitch(pitch);
    }
    engine->PushNull();
    return 0;
}

int GetScriptVoiceID(NPpu::CEngine* engine) {
    u16 form = engine->PopInt();
    u16 species = engine->PopInt();
    engine->PushInt(GetVoiceID(species, form));
    return 0;
}
