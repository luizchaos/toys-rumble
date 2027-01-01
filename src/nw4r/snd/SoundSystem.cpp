#include "nw4r/snd_sequence.h"
#include "nw4r/snd_thread.h"
#include "nw4r/snd_voice.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSTime.h"
#include "revolution/sc.h"

namespace nw4r {
namespace snd {

namespace {

const char* sVersion = "<< NW4R    - SND \tfinal   build: Sep 24 2009 16:54:03 (0x4302_151) >>";

detail::TaskThread sTaskThread;
bool sIsInitialized;
int sMaxVoices;

} // namespace

u32 SoundSystem::GetRequiredMemSize(const SoundSystemParam& param) {
    int voiceCount = AXGetMaxVoices();
    return param.soundThreadStackSize + param.dvdThreadStackSize +
           detail::AxVoiceManager::GetInstance().GetRequiredMemSize(voiceCount) +
           detail::VoiceManager::GetInstance().GetRequiredMemSize(voiceCount) +
           detail::ChannelManager::GetInstance().GetRequiredMemSize(voiceCount);
}

void SoundSystem::InitSoundSystem(const SoundSystemParam& param, void* memory, u32) {
    bool isOk;
    if (sIsInitialized) {
        return;
    }
    sIsInitialized = true;
    OSRegisterVersion(sVersion);
    detail::AxManager::GetInstance().Init();

    SCInit();
    u32 status;
    do {
        status = SCCheckStatus();
    } while (status == SC_STATUS_BUSY);
    u8 soundMode = SCGetSoundMode();
    switch (soundMode) {
    case SC_SOUND_MODE_MONO:
        detail::AxManager::GetInstance().SetOutputMode(OUTPUT_MODE_MONO);
        break;
    case SC_SOUND_MODE_STEREO:
        detail::AxManager::GetInstance().SetOutputMode(OUTPUT_MODE_STEREO);
        break;
    case SC_SOUND_MODE_SURROUND:
        detail::AxManager::GetInstance().SetOutputMode(OUTPUT_MODE_DPL2);
        break;
    default:
        detail::AxManager::GetInstance().SetOutputMode(OUTPUT_MODE_STEREO);
        break;
    }
    detail::RemoteSpeakerManager::GetInstance().Setup();

    u8* next = static_cast<u8*>(memory);
    void* dvdStack = next;
    next += param.dvdThreadStackSize;
    void* soundStack = next;
    next += param.soundThreadStackSize;
    sMaxVoices = AXGetMaxVoices();
    void* axVoices = next;
    next += detail::AxVoiceManager::GetInstance().GetRequiredMemSize(sMaxVoices);
    detail::AxVoiceManager::GetInstance().Setup(axVoices, detail::AxVoiceManager::GetInstance().GetRequiredMemSize(sMaxVoices));
    void* voices = next;
    next += detail::VoiceManager::GetInstance().GetRequiredMemSize(sMaxVoices);
    detail::VoiceManager::GetInstance().Setup(voices, detail::VoiceManager::GetInstance().GetRequiredMemSize(sMaxVoices));
    void* channels = next;
    next += detail::ChannelManager::GetInstance().GetRequiredMemSize(sMaxVoices);
    detail::ChannelManager::GetInstance().Setup(channels, detail::ChannelManager::GetInstance().GetRequiredMemSize(sMaxVoices));

    detail::SeqPlayer::InitSeqPlayer();
    isOk = sTaskThread.Create(param.dvdThreadPriority, dvdStack, param.dvdThreadStackSize);
    isOk = detail::SoundThread::GetInstance().Create(param.soundThreadPriority, soundStack, param.soundThreadStackSize);
}

void SoundSystem::ShutdownSoundSystem() {
    if (!sIsInitialized) {
        return;
    }
    detail::SoundThread::GetInstance().Shutdown();
    detail::TaskManager::GetInstance().CancelAllTask();
    sTaskThread.Destroy();
    detail::RemoteSpeakerManager::GetInstance().Shutdown();
    detail::ChannelManager::GetInstance().Shutdown();
    detail::VoiceManager::GetInstance().Shutdown();
    detail::AxVoiceManager::GetInstance().Shutdown();
    detail::AxManager::GetInstance().Shutdown();
    sIsInitialized = false;
}

bool SoundSystem::IsInitializedSoundSystem() {
    return sIsInitialized;
}

// Waits at most one second
void SoundSystem::WaitForResetReady() {
    if (!sIsInitialized) {
        return;
    }
    u32 start = OSGetTick();
    while (!detail::AxManager::GetInstance().IsResetReady()) {
        if (OSTicksToSeconds(OSGetTick() - start) > 0) {
            break;
        }
    }
}

} // namespace snd
} // namespace nw4r
