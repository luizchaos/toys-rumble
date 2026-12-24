#include "game/animation/AnmObjChrRootScale.h"

namespace nw4r {
namespace g3d {

NW4R_G3D_TYPE_DEF(AnmObjChrRootScale);

AnmObjChrRootScale* AnmObjChrRootScale::Construct(MEMAllocator* allocator, u32* size, ResMdl model) {
    if (!model.IsValid()) {
        return NULL;
    }

    // The array goes after the object, in the same memory
    int bindingCount = model.GetResNodeNumEntries();
    u32 bindingOffset = ut::RoundUp(sizeof(AnmObjChrRootScale), 4);
    u32 totalSize = ut::RoundUp(bindingOffset + bindingCount * sizeof(u16), 4);
    if (size != NULL) {
        *size = totalSize;
    }
    if (allocator == NULL) {
        return NULL;
    }

    u8* memory = reinterpret_cast<u8*>(Alloc(allocator, totalSize));
    if (memory == NULL) {
        return NULL;
    }
    return new (memory)
        AnmObjChrRootScale(allocator, model, reinterpret_cast<u16*>(memory + bindingOffset), bindingCount);
}

AnmObjChrRootScale::~AnmObjChrRootScale() {}

const ChrAnmResult* AnmObjChrRootScale::GetResult(ChrAnmResult* result, u32 node) {
    if (child_ != NULL) {
        if (node != 0) {
            return child_->GetResult(result, node);
        }
        const ChrAnmResult* childResult = child_->GetResult(result, node);
        if (childResult != result) {
            *result = *childResult;
        }
        return ApplyRootScale(result, node);
    }
    result->flags = 0;
    return ApplyRootScale(result, node);
}

} // namespace g3d
} // namespace nw4r
