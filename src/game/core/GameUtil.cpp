#include "game/audio/PauseSounds.h"
#include "game/audio/Sound.h"
#include "game/toys/PiiSpeciesData.h"
#include "game/world/MapIndex.h"
#include "game/world/StageDesc.h"
#include "nw4r/snd_archive_player.h"

using nw4r::snd::AuxBus;
using nw4r::snd::detail::AxManager;

namespace {

const int BATTLE_ROYAL_STAGE = 7;
const int TYPE_COUNT = 18;
const int MENU_SOUND_PLAYER = 2; // Its sounds never stop

const int EFFECTS_PER_BUS = 3;
const int EFFECT_SET_COUNT = 10;

enum EffectKind {
    EFFECT_NONE = 0,
    EFFECT_REVERB = 2,
    EFFECT_CHORUS = 3,
    EFFECT_DELAY = 4,
};

// The sound effects for some music
struct EffectSet {
    nw4r::snd::detail::FxReverbStdParam reverb;
    nw4r::snd::detail::FxDelayParam delay;
    nw4r::snd::detail::FxChorusParam chorus;
    int kinds[nw4r::snd::AUX_BUS_NUM][EFFECTS_PER_BUS];
};

} // namespace

// The type of the attack, and then the one of the target
static const s8 sTypeEffects[TYPE_COUNT][TYPE_COUNT] = {
    {3, 3, 3, 3, 3, 2, 3, 0, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3},
    {4, 3, 2, 2, 3, 4, 2, 0, 4, 3, 3, 3, 3, 3, 2, 4, 3, 4},
    {3, 4, 3, 3, 3, 2, 4, 3, 2, 3, 3, 3, 4, 2, 3, 3, 3, 3},
    {3, 3, 3, 2, 2, 2, 3, 2, 0, 3, 3, 3, 4, 3, 3, 3, 3, 3},
    {3, 3, 0, 4, 3, 4, 2, 3, 4, 3, 4, 3, 2, 4, 3, 3, 3, 3},
    {3, 2, 4, 3, 2, 3, 4, 3, 2, 3, 4, 3, 3, 3, 3, 4, 3, 3},
    {3, 2, 2, 2, 3, 3, 3, 2, 2, 3, 2, 3, 4, 3, 4, 3, 3, 4},
    {0, 3, 3, 3, 3, 3, 3, 4, 2, 3, 3, 3, 3, 3, 4, 3, 3, 2},
    {3, 3, 3, 3, 3, 4, 3, 3, 2, 3, 2, 2, 3, 2, 3, 4, 3, 3},
    {3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3},
    {3, 3, 3, 3, 3, 2, 4, 3, 4, 3, 2, 2, 4, 3, 3, 4, 2, 3},
    {3, 3, 3, 3, 4, 4, 3, 3, 3, 3, 4, 2, 2, 3, 3, 3, 2, 3},
    {3, 3, 2, 2, 4, 4, 2, 3, 2, 3, 2, 4, 2, 3, 3, 3, 2, 3},
    {3, 3, 4, 3, 0, 3, 3, 3, 3, 3, 3, 4, 2, 2, 3, 3, 2, 3},
    {3, 4, 3, 4, 3, 3, 3, 3, 2, 3, 3, 3, 3, 3, 2, 3, 3, 0},
    {3, 3, 4, 3, 4, 3, 3, 3, 2, 3, 2, 2, 4, 3, 3, 2, 4, 3},
    {3, 3, 3, 3, 3, 3, 3, 3, 2, 3, 3, 3, 3, 3, 3, 3, 4, 3},
    {3, 2, 3, 3, 3, 3, 3, 4, 2, 3, 3, 3, 3, 3, 4, 3, 3, 2},
};

static EffectSet sEffectSets[EFFECT_SET_COUNT] = {
    {},
    {{}, {}, {}, {{EFFECT_REVERB}}},
    {{}, {}, {}, {{EFFECT_REVERB}, {EFFECT_DELAY}}},
    {{}, {}, {}, {{EFFECT_REVERB}, {EFFECT_DELAY}}},
    {{}, {}, {}, {{EFFECT_REVERB}, {EFFECT_DELAY}, {EFFECT_CHORUS}}},
    {{}, {}, {}, {{EFFECT_REVERB}, {EFFECT_DELAY}, {EFFECT_CHORUS}}},
    {{}, {}, {}, {{EFFECT_REVERB}, {EFFECT_DELAY}, {EFFECT_CHORUS}}},
    {{}, {}, {}, {{EFFECT_REVERB}, {EFFECT_DELAY}}},
    {{}, {}, {}, {{EFFECT_REVERB}, {EFFECT_DELAY}}},
    {{}, {}, {}, {{EFFECT_REVERB}, {EFFECT_DELAY}, {EFFECT_CHORUS}}},
};

static bool sAreEffectSetsReady;
static u32 sCurrentEffectSet;
static int sPauseCount;

bool IsBattleRoyalMap(MapIndex index) {
    return index.stage == BATTLE_ROYAL_STAGE && index.map % 2 == 0;
}

bool IsFirstBattleRoyalMap(MapIndex index) {
    return index.map < 3;
}

bool IsLobbyMap(MapIndex index) {
    return index.stage == BATTLE_ROYAL_STAGE && index.map % 2 == 1;
}

void StageDesc::Init(MapIndex newIndex) {
    index = newIndex;
    params.Clear();
    std::vector<std::tr1::shared_ptr<MapDesc> > empty;
    maps.swap(empty);
}

int GetTypeEffect(int attackType, int defenseType) {
    return sTypeEffects[attackType][defenseType];
}

inline void SetReverb(nw4r::snd::detail::FxReverbStdParam& param, float time, float damping, u32 mode) {
    float preDelayTime = 0.02f;
    preDelayTime = static_cast<float>(preDelayTime);
    param.preDelayTime = preDelayTime;
    param.fusedTime = time;
    param.coloration = 0.6f;
    param.damping = damping;
    param.outGain = 1.0f;
    param.earlyMode = 5;
    param.preDelayTimeMax = 0.15f;
    param.fusedMode = mode;
    param.earlyGain = 0.0f;
    param.fusedGain = 1.0f;
}

inline void SetDelay(nw4r::snd::detail::FxDelayParam& param, float delay, float feedback) {
    feedback = static_cast<float>(feedback);
    param.delay = delay;
    param.feedback = feedback;
    param.outGain = 1.0f;
    param.maxDelay = 500.0f;
    param.lpf = 1.0f;
}

inline void SetChorus(nw4r::snd::detail::FxChorusParam& param) {
    param.delayTime = 0.8f;
    param.depth = 0.9f;
    param.rate = 0.5f;
    param.feedback = 0.9f;
    param.outGain = 1.0f;
}

static void InitEffectSets() {
    if (sAreEffectSetsReady) {
        return;
    }
    sAreEffectSetsReady = true;

    SetReverb(sEffectSets[1].reverb, 3.0f, 0.4f, 0);

    SetReverb(sEffectSets[2].reverb, 3.0f, 0.4f, 0);
    SetDelay(sEffectSets[2].delay, 176.47f, 0.4f);

    SetReverb(sEffectSets[3].reverb, 2.5f, 0.2f, 4);
    SetDelay(sEffectSets[3].delay, 166.66f, 0.4f);

    SetReverb(sEffectSets[4].reverb, 2.5f, 0.2f, 4);
    SetDelay(sEffectSets[4].delay, 176.47f, 0.4f);
    SetChorus(sEffectSets[4].chorus);

    SetReverb(sEffectSets[5].reverb, 2.5f, 0.2f, 4);
    SetDelay(sEffectSets[5].delay, 222.22f, 0.8f);
    SetChorus(sEffectSets[5].chorus);

    SetReverb(sEffectSets[6].reverb, 2.5f, 0.2f, 4);
    SetDelay(sEffectSets[6].delay, 300.0f, 0.8f);
    SetChorus(sEffectSets[6].chorus);

    SetReverb(sEffectSets[7].reverb, 2.5f, 0.2f, 4);
    SetDelay(sEffectSets[7].delay, 437.5f, 0.4f);

    SetReverb(sEffectSets[8].reverb, 3.0f, 0.4f, 0);
    SetDelay(sEffectSets[8].delay, 437.5f, 0.4f);

    SetReverb(sEffectSets[9].reverb, 2.5f, 0.2f, 4);
    SetDelay(sEffectSets[9].delay, 273.0f, 0.6f);
    SetChorus(sEffectSets[9].chorus);
}

static void StartEffects(u32 id) {
    if (id != 0) {
        EffectSet& set = sEffectSets[id];
        bool hasReverb = false;
        bool hasChorus = false;
        bool hasDelay = false;
        for (int bus = 0; bus < nw4r::snd::AUX_BUS_NUM; bus++) {
            for (int i = 0; i < EFFECTS_PER_BUS; i++) {
                switch (set.kinds[bus][i]) {
                case EFFECT_REVERB:
                    hasReverb = true;
                    break;
                case EFFECT_CHORUS:
                    hasChorus = true;
                    break;
                case EFFECT_DELAY:
                    hasDelay = true;
                    break;
                }
            }
        }

        if (hasReverb) {
            GetFxReverb().SetParam(set.reverb);
        }
        if (hasChorus) {
            GetFxChorus().SetParam(set.chorus);
        }
        if (hasDelay) {
            GetFxDelay().SetParam(set.delay);
        }

        for (int bus = 0; bus <= nw4r::snd::AUX_C; bus++) {
            for (int i = 0; i < EFFECTS_PER_BUS; i++) {
                switch (set.kinds[bus][i]) {
                case EFFECT_REVERB:
                    AxManager::GetInstance().AppendEffect(static_cast<AuxBus>(bus), &GetFxReverb());
                    break;
                case EFFECT_CHORUS:
                    AxManager::GetInstance().AppendEffect(static_cast<AuxBus>(bus), &GetFxChorus());
                    break;
                case EFFECT_DELAY:
                    AxManager::GetInstance().AppendEffect(static_cast<AuxBus>(bus), &GetFxDelay());
                    break;
                }
            }
        }
    }
    sCurrentEffectSet = id;
}

// The sound archive has the number of the effects for each music
static void ChangeEffects(u32 bgm) {
    u32 id = GetSoundArchivePlayer().GetSoundArchive().GetSoundUserParam(bgm);
    if (id != sCurrentEffectSet) {
        ClearSoundEffects();
        StartEffects(id);
    }
}

void ChangeBGM(u32 id) {
    InitEffectSets();
    if (id != GetBGMId()) {
        ChangeEffects(id);
        PlayBGM(id, 0.0f, false);
    }
}

void ContinueBGM(u32 id) {
    if (id != GetBGMId()) {
        ChangeEffects(id);
        ResumeBGM(id, SOUND_DEFAULT_FADE_TIME);
    }
}

void PauseSounds() {
    if (sPauseCount++ <= 0) {
        u32 count = GetSoundArchivePlayer().GetSoundPlayerCount();
        for (int i = 0; i < count; i++) {
            if (i != MENU_SOUND_PLAYER) {
                GetSoundArchivePlayer().GetSoundPlayer(i).PauseAllSound(true, 0);
            }
        }
        SetBGMVolume(0.3f, 0.1f);
    }
}

void ResumeSounds() {
    if (--sPauseCount <= 0) {
        u32 count = GetSoundArchivePlayer().GetSoundPlayerCount();
        for (int i = 0; i < count; i++) {
            if (i != MENU_SOUND_PLAYER) {
                GetSoundArchivePlayer().GetSoundPlayer(i).PauseAllSound(false, 0);
            }
        }
        SetBGMVolume(1.0f, 0.1f);
    }
}

void ClearSoundEffects() {
    AxManager::GetInstance().ClearEffect(nw4r::snd::AUX_A, 0);
    AxManager::GetInstance().ClearEffect(nw4r::snd::AUX_B, 0);
    AxManager::GetInstance().ClearEffect(nw4r::snd::AUX_C, 0);
}

void RestoreSoundEffects() {
    StartEffects(sCurrentEffectSet);
}
