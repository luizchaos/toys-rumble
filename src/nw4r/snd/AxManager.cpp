#include <string.h>

#include "nw4r/snd_voice.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSTime.h"

namespace nw4r {
namespace snd {
namespace detail {

u8 AxManager::sZeroBuffer[AxManager::ZERO_BUFFER_SIZE];
const BiquadFilterCallback* AxManager::sFilters[AxManager::FILTER_MAX];
BiquadFilterLpf AxManager::sFilterLpf;
BiquadFilterHpf AxManager::sFilterHpf;
BiquadFilterBpf512 AxManager::sFilterBpf512;
BiquadFilterBpf1024 AxManager::sFilterBpf1024;
BiquadFilterBpf2048 AxManager::sFilterBpf2048;

AxManager::AxManager()
    : outputMode_(OUTPUT_MODE_STEREO), zeroBuffer_(NULL), isInitialized_(false), isVoicePriorityUpdated_(true),
      oldDmaCallback_(NULL), resetCounter_(-1) {
    mainVolume_.InitValue(1.0f);
    masterVolume_.InitValue(1.0f);
    resetVolume_.InitValue(1.0f);
    for (int i = 0; i < AUX_BUS_NUM; i++) {
        fadeVolumes_[i].InitValue(1.0f);
        userVolumes_[i].InitValue(1.0f);
        oldAuxCallbacks_[i] = NULL;
        oldAuxContexts_[i] = NULL;
        effectTicks_[i] = 0;
    }
}

AxManager& AxManager::GetInstance() {
    static AxManager instance;
    return instance;
}

#pragma push
#pragma ppc_iro_level 0
void AxManager::Init() {
    if (isInitialized_) {
        return;
    }
    memset(sZeroBuffer, 0, sizeof(sZeroBuffer));
    DCFlushRange(sZeroBuffer, sizeof(sZeroBuffer));
    zeroBuffer_ = sZeroBuffer;

    ut::AutoInterruptLock lock;
    AXGetAuxACallback(&oldAuxCallbacks_[AUX_A], &oldAuxContexts_[AUX_A]);
    AXGetAuxBCallback(&oldAuxCallbacks_[AUX_B], &oldAuxContexts_[AUX_B]);
    AXGetAuxCCallback(&oldAuxCallbacks_[AUX_C], &oldAuxContexts_[AUX_C]);
    AXRegisterAuxACallback(NULL, NULL);
    AXRegisterAuxBCallback(NULL, NULL);
    AXRegisterAuxCCallback(NULL, NULL);
    oldCallback_ = AXRegisterCallback(AxCallbackFunc);

    memset(sFilters, 0, sizeof(sFilters));
    SetBiquadFilterCallback(1, &sFilterLpf);
    SetBiquadFilterCallback(2, &sFilterHpf);
    SetBiquadFilterCallback(3, &sFilterBpf512);
    SetBiquadFilterCallback(4, &sFilterBpf1024);
    SetBiquadFilterCallback(5, &sFilterBpf2048);
    isInitialized_ = true;
}
#pragma pop

void AxManager::Shutdown() {
    if (!isInitialized_) {
        return;
    }
    AXRegisterCallback(oldCallback_);
    ShutdownEffect(AUX_A);
    ShutdownEffect(AUX_B);
    ShutdownEffect(AUX_C);
    AXRegisterAuxACallback(oldAuxCallbacks_[AUX_A], oldAuxContexts_[AUX_A]);
    AXRegisterAuxBCallback(oldAuxCallbacks_[AUX_B], oldAuxContexts_[AUX_B]);
    AXRegisterAuxCCallback(oldAuxCallbacks_[AUX_C], oldAuxContexts_[AUX_C]);
    for (int i = 0; i < AUX_BUS_NUM; i++) {
        oldAuxCallbacks_[i] = NULL;
        oldAuxContexts_[i] = NULL;
    }
    zeroBuffer_ = NULL;
    isInitialized_ = false;
}

float AxManager::GetOutputVolume() const {
    return masterVolume_.GetValue();
}

void AxManager::Update() {
    for (int i = 0; i < AUX_BUS_NUM; i++) {
        bool isChanged = false;
        if (!userVolumes_[i].IsFinished()) {
            userVolumes_[i].Update();
            isChanged = true;
        }
        if (!fadeVolumes_[i].IsFinished()) {
            fadeVolumes_[i].Update();
            if (fadeVolumes_[i].IsFinished()) {
                ShutdownEffect(static_cast<AuxBus>(i));
            }
            isChanged = true;
        }
        if (isChanged) {
            float ratio = 1.0f;
            ratio *= ut::Clamp(userVolumes_[i].GetValue(), 0.0f, 1.0f);
            ratio *= ut::Clamp(fadeVolumes_[i].GetValue(), 0.0f, 1.0f);
            u16 volume = static_cast<u16>(AX_MAX_VOLUME) * ratio;
            switch (i) {
            case AUX_A:
                AXSetAuxAReturnVolume(volume);
                break;
            case AUX_B:
                AXSetAuxBReturnVolume(volume);
                break;
            case AUX_C:
                AXSetAuxCReturnVolume(volume);
                break;
            }
        }
    }

    if (!masterVolume_.IsFinished()) {
        masterVolume_.Update();
        VoiceManager::GetInstance().UpdateAllVoicesSync(Voice::SYNC_AX_VE);
    }
    if (!resetVolume_.IsFinished()) {
        resetVolume_.Update();
    }
    if (!mainVolume_.IsFinished()) {
        mainVolume_.Update();
    }
    float volume = mainVolume_.GetValue();
    volume *= resetVolume_.GetValue();
    volume = ut::Clamp(volume, 0.0f, 1.0f);
    AXSetMasterVolume(static_cast<u16>(AX_MAX_VOLUME) * volume);
}

void* AxManager::GetZeroBufferAddress() {
    return zeroBuffer_;
}

void AxManager::RegisterCallback(CallbackListNode* node, AXFrameCallback callback) {
    ut::AutoInterruptLock lock;
    node->callback = callback;
    callbacks_.PushBack(node);
}

void AxManager::UnregisterCallback(CallbackListNode* node) {
    ut::AutoInterruptLock lock;
    callbacks_.Erase(node);
}

void AxManager::SetOutputMode(OutputMode mode) {
    if (outputMode_ == mode) {
        return;
    }
    ut::AutoInterruptLock lock;
    outputMode_ = mode;
    switch (mode) {
    case OUTPUT_MODE_STEREO:
        AXSetMode(AX_MODE_STEREO);
        break;
    case OUTPUT_MODE_SURROUND:
        AXSetMode(AX_MODE_SURROUND);
        break;
    case OUTPUT_MODE_DPL2:
        AXSetMode(AX_MODE_DPL2);
        break;
    case OUTPUT_MODE_MONO:
        AXSetMode(AX_MODE_STEREO);
        break;
    }
    VoiceManager::GetInstance().UpdateAllVoicesSync(Voice::SYNC_AX_MIX);
    for (int bus = AUX_A; bus < AUX_BUS_NUM; bus++) {
        FxList& effects = GetEffectList(static_cast<AuxBus>(bus));
        for (FxList::Iterator it = effects.GetBeginIter(); it != effects.GetEndIter(); ++it) {
            it->OnChangeOutputMode();
        }
    }
    if (mode == OUTPUT_MODE_DPL2) {
        effectTicks_[AUX_C] = 0;
    }
}

OutputMode AxManager::GetOutputMode() {
    return outputMode_;
}

void AxManager::SetMasterVolume(float volume, int frames) {
    if (volume < 0.0f) {
        volume = 0.0f;
    }
    masterVolume_.SetTarget(volume, (frames + 2) / 3);
    if (frames == 0) {
        VoiceManager::GetInstance().UpdateAllVoicesSync(Voice::SYNC_AX_VE);
    }
}

void AxManager::AxCallbackFunc() {
    for (CallbackList::Iterator it = GetInstance().callbacks_.GetBeginIter();
         it != GetInstance().callbacks_.GetEndIter();) {
        CallbackList::Iterator current = it++;
        current->callback();
    }
    if (GetInstance().oldCallback_ != NULL) {
        GetInstance().oldCallback_();
    }
}

bool AxManager::AppendEffect(AuxBus bus, FxBase* effect) {
    if (!fadeVolumes_[bus].IsFinished()) {
        ShutdownEffect(bus);
    }
    fadeVolumes_[bus].SetTarget(1.0f, 0);
    switch (bus) {
    case AUX_A:
        AXSetAuxAReturnVolume(AX_MAX_VOLUME);
        break;
    case AUX_B:
        AXSetAuxBReturnVolume(AX_MAX_VOLUME);
        break;
    case AUX_C:
        AXSetAuxCReturnVolume(AX_MAX_VOLUME);
        break;
    }
    if (!effect->StartUp()) {
        return false;
    }

    ut::AutoInterruptLock lock;
    if (GetEffectList(bus).IsEmpty()) {
        switch (bus) {
        case AUX_A:
            AXRegisterAuxACallback(AuxCallbackFunc, reinterpret_cast<void*>(bus));
            break;
        case AUX_B:
            AXRegisterAuxBCallback(AuxCallbackFunc, reinterpret_cast<void*>(bus));
            break;
        case AUX_C:
            AXRegisterAuxCCallback(AuxCallbackFunc, reinterpret_cast<void*>(bus));
            break;
        }
        auxWaitFrames_[bus] = 2;
    }
    GetEffectList(bus).PushBack(effect);
    return true;
}

void AxManager::ClearEffect(AuxBus bus, int fadeFrames) {
    if (fadeFrames == 0) {
        ShutdownEffect(bus);
        if (!fadeVolumes_[bus].IsFinished()) {
            fadeVolumes_[bus].SetTarget(0.0f, 0);
        }
        return;
    }
    fadeVolumes_[bus].SetTarget(0.0f, (fadeFrames + 2) / 3);
}

void AxManager::ShutdownEffect(AuxBus bus) {
    ut::AutoInterruptLock lock;
    FxList& effects = GetEffectList(bus);
    if (effects.IsEmpty()) {
        return;
    }
    for (FxList::Iterator it = effects.GetBeginIter(); it != effects.GetEndIter(); ++it) {
        it->Shutdown();
    }
    effects.Clear();
    switch (bus) {
    case AUX_A:
        AXRegisterAuxACallback(NULL, NULL);
        effectTicks_[AUX_A] = 0;
        break;
    case AUX_B:
        AXRegisterAuxBCallback(NULL, NULL);
        effectTicks_[AUX_B] = 0;
        break;
    case AUX_C:
        AXRegisterAuxCCallback(NULL, NULL);
        effectTicks_[AUX_C] = 0;
        break;
    }
}

void AxManager::SetBiquadFilterCallback(int type, const BiquadFilterCallback* callback) {
    sFilters[type] = callback;
}

void AxManager::AuxCallbackFunc(void* channels, void* context) {
    int count;
    void* buffers[4];
    void** sources = static_cast<void**>(channels);
    AuxBus bus = static_cast<AuxBus>(reinterpret_cast<u32>(context));
    u32 start = OSGetTick();
    if (GetInstance().GetOutputMode() == OUTPUT_MODE_DPL2) {
        count = 4;
        buffers[0] = sources[0];
        buffers[1] = sources[1];
        buffers[2] = sources[2];
        buffers[3] = sources[3];
    } else {
        count = 3;
        buffers[0] = sources[0];
        buffers[1] = sources[1];
        buffers[2] = sources[2];
    }

    if (GetInstance().auxWaitFrames_[bus] > 0) {
        GetInstance().auxWaitFrames_[bus]--;
        for (int i = 0; i < count; i++) {
            memset(buffers[i], 0, AX_FRAME_SIZE);
        }
        GetInstance().effectTicks_[bus] = OSGetTick() - start;
    } else if (GetInstance().GetEffectList(bus).IsEmpty()) {
        for (int i = 0; i < count; i++) {
            memset(buffers[i], 0, AX_FRAME_SIZE);
        }
        GetInstance().effectTicks_[bus] = OSGetTick() - start;
    } else {
        for (FxList::Iterator it = GetInstance().GetEffectList(bus).GetBeginIter();
             it != GetInstance().GetEffectList(bus).GetEndIter(); ++it) {
            it->UpdateBuffer(count, buffers, AX_FRAME_SIZE, SAMPLE_FORMAT_PCM_S32, AX_SAMPLE_RATE,
                             GetInstance().GetOutputMode());
        }
        GetInstance().effectTicks_[bus] = OSGetTick() - start;
    }
}

void AxManager::PrepareReset() {
    if (oldDmaCallback_ != NULL) {
        return;
    }
    resetVolume_.SetTarget(0.0f, 3);
    resetCounter_ = -1;
    oldDmaCallback_ = AIRegisterDMACallback(AiDmaCallbackFunc);
}

void AxManager::AiDmaCallbackFunc() {
    static bool isSilent = false;

    AxManager& manager = GetInstance();
    manager.oldDmaCallback_();
    if (isSilent) {
        if (manager.resetCounter_ < 0) {
            AXSetMaxDspCycles(0);
            manager.resetCounter_ = 6;
        }
    } else if (manager.resetVolume_.GetValue() == 0.0f) {
        isSilent = true;
    }
    if (manager.resetCounter_ > 0) {
        manager.resetCounter_--;
    }
}

} // namespace detail
} // namespace snd
} // namespace nw4r
