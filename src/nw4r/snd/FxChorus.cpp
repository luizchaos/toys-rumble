#include "nw4r/snd.h"

namespace nw4r {
namespace snd {

FxChorus::FxChorus() : isActive_(false) {
    detail::FxChorusDefaultParam param;
    SetParam(param);
}

u32 FxChorus::GetRequiredMemSize() {
    u32 size = AXFXChorusExpGetMemSize(&effect_);
    return ut::RoundUp<u32>(size + detail::AxfxImpl::HEAP_SIZE_MIN, 32);
}

bool FxChorus::AssignWorkBuffer(void* buffer, u32 size) {
    return impl_.CreateHeap(buffer, size);
}

void FxChorus::ReleaseWorkBuffer() {
    impl_.DestroyHeap();
}

bool FxChorus::StartUp() {
    u32 size = GetRequiredMemSize();
    if (size > impl_.GetHeapTotalSize()) {
        return false;
    }

    AXFXAllocHook oldAlloc;
    AXFXFreeHook oldFree;
    impl_.HookAlloc(&oldAlloc, &oldFree);
    BOOL isReady = AXFXChorusExpInit(&effect_);
    impl_.RestoreAlloc(oldAlloc, oldFree);
    AXFXChorusExpGetMemSize(&effect_);
    isActive_ = true;
    return isReady;
}

void FxChorus::Shutdown() {
    if (!isActive_) {
        return;
    }
    isActive_ = false;

    AXFXAllocHook oldAlloc;
    AXFXFreeHook oldFree;
    impl_.HookAlloc(&oldAlloc, &oldFree);
    AXFXChorusExpShutdown(&effect_);
    impl_.RestoreAlloc(oldAlloc, oldFree);
}

bool FxChorus::SetParam(const detail::FxChorusParam& param) {
    static_cast<detail::FxChorusParam&>(param_) = param;
    effect_.delayTime = ut::Clamp(param.delayTime, 0.1f, 50.0f);
    effect_.depth = ut::Clamp(param.depth, 0.0f, 1.0f);
    effect_.rate = ut::Clamp(param.rate, 0.1f, 2.0f);
    effect_.feedback = ut::Clamp(param.feedback, 0.0f, 0.99f);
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
    BOOL isReady = AXFXChorusExpSettingsUpdate(&effect_);
    return isReady;
}

void FxChorus::UpdateBuffer(int channels, void** buffers, u32 size, SampleFormat format, float rate, OutputMode mode) {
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
    AXFXChorusExpCallback(&bus, &effect_);
}

} // namespace snd
} // namespace nw4r
