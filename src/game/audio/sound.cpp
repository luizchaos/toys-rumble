#include "nw4r/snd_archive_player.h"
#include "game/audio/Sound.h"
#include "game/core/Memory.h"
#include "game/core/NResetMgr.h"
#include "game/io/CFileData.h"
#include "revolution/ai.h"
#include "revolution/ax.h"
#include <memory>

#define FRAME_RATE 60.0f
#define TO_FRAMES(seconds) static_cast<int>(FRAME_RATE * (seconds))
#define FADE_TIME 3.0f

#define MAX_PRIORITY_REDUCTION 32
#define MAX_VOLUME_DISTANCE 12.0f
#define UNIT_DISTANCE 6.0f
#define INTERIOR_SIZE 20.0f

#define BGM_COUNT 2

namespace {

struct SoundWork {
    std::tr1::shared_ptr<u8> systemMemory;
    nw4r::snd::FxReverbStd reverb;
    nw4r::snd::FxChorus chorus;
    nw4r::snd::FxDelay delay;
    std::tr1::shared_ptr<u8> reverbMemory;
    std::tr1::shared_ptr<u8> chorusMemory;
    std::tr1::shared_ptr<u8> delayMemory;
    std::tr1::shared_ptr<CFileData> archiveFile;
    nw4r::snd::MemorySoundArchive archive;
    nw4r::snd::SoundArchivePlayer player;
    std::tr1::shared_ptr<u8> playerMemory;
    std::tr1::shared_ptr<u8> streamBuffer;
    nw4r::snd::Sound3DManager manager3D;
    nw4r::snd::Sound3DListener listener;
    std::tr1::shared_ptr<u8> manager3DMemory;
    nw4r::snd::SoundHandle seHandle;
    nw4r::snd::SoundHandle bgmHandles[BGM_COUNT]; // The current one, and the one before it
    nw4r::snd::SoundHandle unusedHandle;
};

int sBGMIndex;
std::tr1::shared_ptr<SoundWork> spWork;
bool sIsBGMDisabled;

nw4r::snd::SoundHandle& GetBGMHandle() {
    return spWork->bgmHandles[sBGMIndex];
}

void OnReset() {
    nw4r::snd::SoundSystem::PrepareReset();
    nw4r::snd::SoundSystem::WaitForResetReady();
}

} // namespace

void InitSound(u32 reverbSize, u32 chorusSize, u32 delaySize) {
    nw4r::snd::Debug_SetWarningFlag(nw4r::snd::DEBUG_WARNING_NOT_ENOUGH_INSTANCE, true);
    spWork.reset(new SoundWork);

    AIInit(NULL);
    AXInit();

    nw4r::snd::SoundSystem::SoundSystemParam param;
    const u32 systemSize = nw4r::snd::SoundSystem::GetRequiredMemSize(param);
    spWork->systemMemory.reset(static_cast<u8*>(Memory::Alloc(systemSize)), Memory::Free);
    nw4r::snd::SoundSystem::InitSoundSystem(param, spWork->systemMemory.get(), systemSize);

    if (reverbSize == 0) {
        reverbSize = spWork->reverb.GetRequiredMemSize();
    }
    spWork->reverbMemory.reset(static_cast<u8*>(Memory::Alloc(reverbSize)), Memory::Free);
    spWork->reverb.AssignWorkBuffer(spWork->reverbMemory.get(), reverbSize);

    if (chorusSize == 0) {
        chorusSize = spWork->chorus.GetRequiredMemSize();
    }
    spWork->chorusMemory.reset(static_cast<u8*>(Memory::Alloc(chorusSize)), Memory::Free);
    spWork->chorus.AssignWorkBuffer(spWork->chorusMemory.get(), chorusSize);

    if (delaySize == 0) {
        delaySize = spWork->delay.GetRequiredMemSize();
    }
    spWork->delayMemory.reset(static_cast<u8*>(Memory::Alloc(delaySize)), Memory::Free);
    spWork->delay.AssignWorkBuffer(spWork->delayMemory.get(), delaySize);

    if (nw4r::snd::SoundSystem::GetOutputMode() == nw4r::snd::OUTPUT_MODE_DPL2) {
        nw4r::snd::SoundSystem::SetOutputMode(nw4r::snd::OUTPUT_MODE_SURROUND);
    }

    NResetMgr::AddCallback(OnReset, 0);
}

void ShutdownSound() {
    spWork->player.Shutdown();
    nw4r::snd::SoundSystem::ShutdownSoundSystem();
    spWork.reset();
}

void UpdateSound() {
    spWork->player.Update();
}

void LoadSoundArchive(const char* path) {
    spWork->archiveFile = LoadFile(path, 0, true);
    spWork->archive.Setup(spWork->archiveFile->GetData());

    const u32 playerSize = spWork->player.GetRequiredMemSize(&spWork->archive);
    const u32 streamBufferSize = spWork->player.GetRequiredStrmBufferSize(&spWork->archive);
    spWork->playerMemory.reset(static_cast<u8*>(Memory::Alloc(playerSize)), Memory::Free);
    spWork->streamBuffer.reset(static_cast<u8*>(Memory::Alloc(streamBufferSize)), Memory::Free);
    spWork->player.Setup(&spWork->archive, spWork->playerMemory.get(), playerSize, spWork->streamBuffer.get(),
                         streamBufferSize);

    const u32 managerSize = spWork->manager3D.GetRequiredMemSize(&spWork->archive);
    spWork->manager3DMemory.reset(static_cast<u8*>(Memory::Alloc(managerSize)), Memory::Free);
    spWork->manager3D.Setup(&spWork->archive, spWork->manager3DMemory.get(), managerSize);
    spWork->manager3D.SetMaxPriorityReduction(MAX_PRIORITY_REDUCTION);
    spWork->manager3D.AddListener(&spWork->listener);
    spWork->listener.SetMaxVolumeDistance(MAX_VOLUME_DISTANCE);
    spWork->listener.SetUnitDistance(UNIT_DISTANCE);
    spWork->listener.SetInteriorSize(INTERIOR_SIZE);
}

void SetBGMVolume(float volume, float fadeTime) {
    if (sIsBGMDisabled) {
        return;
    }
    GetBGMHandle().SetVolume(volume, TO_FRAMES(fadeTime));
}

void StopBGM(float fadeTime) {
    if (sIsBGMDisabled) {
        return;
    }
    if (fadeTime == SOUND_DEFAULT_FADE_TIME) {
        fadeTime = FADE_TIME;
    }
    GetBGMHandle().Pause(true, TO_FRAMES(fadeTime));
}

u32 GetBGMId() {
    if (sIsBGMDisabled) {
        return nw4r::snd::detail::BasicSound::INVALID_ID;
    }
    return GetBGMHandle().GetId();
}

void ResumeBGM(u32 id, float fadeTime) {
    PlayBGM(id, fadeTime, true);
}

void PlayBGM(u32 id, float fadeTime, bool resume) {
    if (sIsBGMDisabled) {
        return;
    }

    StopBGM(fadeTime);
    sBGMIndex = (sBGMIndex + 1) % BGM_COUNT;
    if (resume && GetBGMId() != id) {
        resume = false; // The music before this one was another
    }
    if (fadeTime == SOUND_DEFAULT_FADE_TIME) {
        fadeTime = FADE_TIME;
    }

    if (!resume) {
        GetBGMHandle().Stop(0);
        GetBGMHandle().FadeIn(TO_FRAMES(fadeTime));
        spWork->player.StartSound(&GetBGMHandle(), id);
    } else {
        GetBGMHandle().Pause(false, TO_FRAMES(fadeTime));
    }
}

void PlaySE(u32 id, nw4r::snd::SoundHandle* handle, nw4r::snd::SoundStartable* source) {
    if (handle == NULL) {
        handle = &spWork->seHandle;
    }
    if (source == NULL) {
        spWork->player.StartSound(handle, id);
    } else {
        source->StartSound(handle, id);
    }
}

void StopSE(nw4r::snd::SoundHandle* handle, nw4r::snd::SoundActor* actor, float fadeTime) {
    if (actor != NULL) {
        actor->StopAllSound(TO_FRAMES(fadeTime));
        return;
    }
    if (handle == NULL) {
        handle = &spWork->seHandle;
    }
    handle->Stop(TO_FRAMES(fadeTime));
}

nw4r::snd::SoundArchivePlayer& GetSoundArchivePlayer() {
    return spWork->player;
}

nw4r::snd::Sound3DManager& GetSound3DManager() {
    return spWork->manager3D;
}

nw4r::snd::Sound3DListener& GetSound3DListener() {
    return spWork->listener;
}

nw4r::snd::FxReverbStd& GetFxReverb() {
    return spWork->reverb;
}

nw4r::snd::FxDelay& GetFxDelay() {
    return spWork->delay;
}

nw4r::snd::FxChorus& GetFxChorus() {
    return spWork->chorus;
}
