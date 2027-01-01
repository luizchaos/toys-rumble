#include "nw4r/snd.h"

namespace nw4r {
namespace snd {
namespace detail {

AxfxImpl* AxfxImpl::sCurrent = NULL;
u32 AxfxImpl::sAllocatedSize = 0;

bool AxfxImpl::CreateHeap(void* memory, u32 size) {
    if (memory == NULL || size == 0) {
        heap = NULL;
        return false;
    }
    heap = MEMCreateFrmHeap(memory, size);
    return heap != NULL;
}

void AxfxImpl::DestroyHeap() {
    if (heap != NULL) {
        MEMDestroyFrmHeap(heap);
        heap = NULL;
    }
}

void AxfxImpl::HookAlloc(AXFXAllocHook* oldAlloc, AXFXFreeHook* oldFree) {
    AXFXGetHooks(oldAlloc, oldFree);
    AXFXSetHooks(Alloc, Free);
    sCurrent = this;
    sAllocatedSize = 0;
}

u32 AxfxImpl::RestoreAlloc(AXFXAllocHook oldAlloc, AXFXFreeHook oldFree) {
    AXFXSetHooks(oldAlloc, oldFree);
    sCurrent = NULL;
    return sAllocatedSize;
}

void* AxfxImpl::Alloc(u32 size) {
    void* block = MEMAllocFromFrmHeap(sCurrent->heap, size);
    sCurrent->blockCount++;
    sAllocatedSize += ut::RoundUp<u32>(size, 4);
    return block;
}

void AxfxImpl::Free(void* block) {
    if (sCurrent->blockCount != 0) {
        sCurrent->blockCount--;
    }
    if (sCurrent->blockCount == 0) {
        MEMFreeToFrmHeap(sCurrent->heap, MEM_FRMHEAP_FREE_ALL);
    }
}

} // namespace detail
} // namespace snd
} // namespace nw4r
