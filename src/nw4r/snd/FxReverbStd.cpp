#include "nw4r/snd.h"

namespace nw4r {
namespace snd {

FxReverbStd::FxReverbStd() : isActive_(false) {
    detail::FxReverbStdDefaultParam param;
    SetParam(param);
}

u32 FxReverbStd::GetRequiredMemSize() {
    u32 size = AXFXReverbStdExpGetMemSize(&effect_);
    return ut::RoundUp<u32>(size + detail::AxfxImpl::HEAP_SIZE_MIN, 32);
}

bool FxReverbStd::AssignWorkBuffer(void* buffer, u32 size) {
    return impl_.CreateHeap(buffer, size);
}

void FxReverbStd::ReleaseWorkBuffer() {
    impl_.DestroyHeap();
}

bool FxReverbStd::StartUp() {
    u32 size = GetRequiredMemSize();
    if (size > impl_.GetHeapTotalSize()) {
        return false;
    }

    AXFXAllocHook oldAlloc;
    AXFXFreeHook oldFree;
    impl_.HookAlloc(&oldAlloc, &oldFree);
    BOOL isReady = AXFXReverbStdExpInit(&effect_);
    impl_.RestoreAlloc(oldAlloc, oldFree);
    AXFXReverbStdExpGetMemSize(&effect_);
    isActive_ = true;
    return isReady;
}

void FxReverbStd::Shutdown() {
    if (!isActive_) {
        return;
    }
    isActive_ = false;

    AXFXAllocHook oldAlloc;
    AXFXFreeHook oldFree;
    impl_.HookAlloc(&oldAlloc, &oldFree);
    AXFXReverbStdExpShutdown(&effect_);
    impl_.RestoreAlloc(oldAlloc, oldFree);
}

bool FxReverbStd::SetParam(const detail::FxReverbStdParam& param) {
    static_cast<detail::FxReverbStdParam&>(param_) = param;
    float preDelayTimeMax = ut::Max(param.preDelayTimeMax, 0.0f);
    bool needsMemory = preDelayTimeMax != effect_.preDelayTimeMax;
    effect_.earlyMode = param.earlyMode;
    effect_.preDelayTimeMax = preDelayTimeMax;
    effect_.preDelayTime = ut::Clamp(param.preDelayTime, 0.0f, param.preDelayTimeMax);
    effect_.fusedMode = param.fusedMode;
    effect_.fusedTime = ut::Max(param.fusedTime, 0.0f);
    effect_.coloration = ut::Clamp(param.coloration, 0.0f, 1.0f);
    effect_.damping = ut::Clamp(param.damping, 0.0f, 1.0f);
    effect_.earlyGain = ut::Clamp(param.earlyGain, 0.0f, 1.0f);
    effect_.fusedGain = ut::Clamp(param.fusedGain, 0.0f, 1.0f);
    effect_.outGain = ut::Clamp(param.outGain, 0.0f, 1.0f);
    effect_.busIn = NULL;
    effect_.busOut = NULL;
    effect_.sendGain = 0.0f;
    if (!isActive_) {
        return true;
    }

    u32 size = GetRequiredMemSize();
    if (size > impl_.GetHeapTotalSize()) {
        return false;
    }
    BOOL isReady;
    if (needsMemory) {
        AXFXAllocHook oldAlloc;
        AXFXFreeHook oldFree;
        impl_.HookAlloc(&oldAlloc, &oldFree);
        isReady = AXFXReverbStdExpSettings(&effect_);
        impl_.RestoreAlloc(oldAlloc, oldFree);
    } else {
        isReady = AXFXReverbStdExpSettingsUpdate(&effect_);
    }
    return isReady;
}

void FxReverbStd::UpdateBuffer(int channels, void** buffers, u32 size, SampleFormat format, float rate,
                               OutputMode mode) {
    if (!isActive_) {
        return;
    }
    if (mode == OUTPUT_MODE_DPL2) {
        return;
    }
    AXFX_BUS bus;
    bus.left = static_cast<s32*>(buffers[0]);
    bus.right = static_cast<s32*>(buffers[1]);
    bus.surround = static_cast<s32*>(buffers[2]);
    AXFXReverbStdExpCallback(&bus, &effect_);
}

} // namespace snd
} // namespace nw4r
