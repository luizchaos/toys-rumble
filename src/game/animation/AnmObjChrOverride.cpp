#include "game/animation/AnmObjChrOverride.h"

namespace nw4r {
namespace g3d {

NW4R_G3D_TYPE_DEF(AnmObjChrOverride);

AnmObjChrOverride* AnmObjChrOverride::Construct(MEMAllocator* allocator, u32* size, ResMdl model, int childCount) {
    if (!model.IsValid()) {
        return NULL;
    }

    // The arrays go after the object, in the same memory
    int bindingCount = model.GetResNodeNumEntries();
    u32 bindingOffset = ut::RoundUp(sizeof(AnmObjChrOverride), 4);
    u32 childrenOffset = ut::RoundUp(bindingOffset + bindingCount * sizeof(u16), 4);
    u32 totalSize = ut::RoundUp(childrenOffset + childCount * sizeof(AnmObjChr*), 4);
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
    return new (memory) AnmObjChrOverride(allocator, model, reinterpret_cast<u16*>(memory + bindingOffset),
                                          bindingCount, reinterpret_cast<AnmObjChr**>(memory + childrenOffset),
                                          childCount);
}

const ChrAnmResult* AnmObjChrOverride::GetResult(ChrAnmResult* result, u32 node) {
    for (int i = childCount_ - 1; i >= 0; i--) {
        AnmObjChr* child = children_[i];
        if (child != NULL) {
            const ChrAnmResult* childResult = child->GetResult(result, node);
            if (childResult->flags & ChrAnmResult::FLAG_ANM_EXISTS) {
                return childResult;
            }
        }
    }
    result->flags = 0;
    return result;
}

} // namespace g3d
} // namespace nw4r
