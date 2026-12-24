#ifndef GAME_ANIMATION_ANMOBJCHROVERRIDE_H
#define GAME_ANIMATION_ANMOBJCHROVERRIDE_H

#include "game/animation/AnmObjChrGroup.h"

namespace nw4r {
namespace g3d {

// Each node uses the last animation that moves it. For example, one for the body and another only for an arm.
class AnmObjChrOverride : public AnmObjChrGroup {
public:
    // Without allocator, only gets the size. `size` can be NULL.
    static AnmObjChrOverride* Construct(MEMAllocator* allocator, u32* size, ResMdl model, int childCount);

    AnmObjChrOverride(MEMAllocator* allocator, ResMdl model, u16* binding, int bindingCount, AnmObjChr** children,
                      int childCount)
        : AnmObjChrGroup(allocator, model, binding, bindingCount, children, childCount) {}
    virtual ~AnmObjChrOverride() {}

    virtual const ChrAnmResult* GetResult(ChrAnmResult* result, u32 node);

    NW4R_G3D_TYPE_DECL(AnmObjChrOverride, AnmObjChrGroup);
};

} // namespace g3d
} // namespace nw4r

#endif
