#include "nw4r/snd.h"

namespace nw4r {
namespace snd {

FxDelay::FxDelay() : isActive_(false) {
    detail::FxDelayDefaultParam param;
    SetParam(param);
}

u32 FxDelay::GetRequiredMemSize() {
    u32 size = AXFXDelayExpGetMemSize(&effect_);
    return ut::RoundUp<u32>(size + detail::AxfxImpl::HEAP_SIZE_MIN, 32);
}

bool FxDelay::AssignWorkBuffer(void* buffer, u32 size) {
    return impl_.CreateHeap(buffer, size);
}

void FxDelay::ReleaseWorkBuffer() {
    impl_.DestroyHeap();
}

bool FxDelay::StartUp() {
    u32 size = GetRequiredMemSize();
    if (size > impl_.GetHeapTotalSize()) {
        return false;
    }

    AXFXAllocHook oldAlloc;
    AXFXFreeHook oldFree;
    impl_.HookAlloc(&oldAlloc, &oldFree);
    BOOL isReady = AXFXDelayExpInit(&effect_);
    impl_.RestoreAlloc(oldAlloc, oldFree);
    AXFXDelayExpGetMemSize(&effect_);
    isActive_ = true;
    return isReady;
}

void FxDelay::Shutdown() {
    if (!isActive_) {
        return;
    }
    isActive_ = false;

    AXFXAllocHook oldAlloc;
    AXFXFreeHook oldFree;
    impl_.HookAlloc(&oldAlloc, &oldFree);
    AXFXDelayExpShutdown(&effect_);
    impl_.RestoreAlloc(oldAlloc, oldFree);
}

bool FxDelay::SetParam(const detail::FxDelayParam& param) {
    static_cast<detail::FxDelayParam&>(param_) = param;
    float maxDelay = ut::Max(param.maxDelay, 0.04f);
    bool needsMemory = maxDelay != effect_.maxDelay;
    effect_.maxDelay = maxDelay;
    effect_.delay = ut::Clamp(param.delay, 0.04f, param.maxDelay);
    effect_.feedback = ut::Clamp(param.feedback, 0.0f, 0.99f);
    effect_.lpf = ut::Clamp(param.lpf, 0.0f, 1.0f);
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
        isReady = AXFXDelayExpSettings(&effect_);
        impl_.RestoreAlloc(oldAlloc, oldFree);
    } else {
        isReady = AXFXDelayExpSettingsUpdate(&effect_);
    }
    return isReady;
}

void FxDelay::UpdateBuffer(int channels, void** buffers, u32 size, SampleFormat format, float rate, OutputMode mode) {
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
    AXFXDelayExpCallback(&bus, &effect_);
}

} // namespace snd
} // namespace nw4r
