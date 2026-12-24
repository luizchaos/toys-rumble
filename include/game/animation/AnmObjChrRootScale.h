#ifndef GAME_ANIMATION_ANMOBJCHRROOTSCALE_H
#define GAME_ANIMATION_ANMOBJCHRROOTSCALE_H

#include "game/animation/AnmObjChrGroup.h"

namespace nw4r {
namespace g3d {

// One animation, or none, on a model with another size
class AnmObjChrRootScale : public AnmObjChrGroup {
public:
    // Without allocator, only gets the size. `size` can be NULL.
    static AnmObjChrRootScale* Construct(MEMAllocator* allocator, u32* size, ResMdl model);

    AnmObjChrRootScale(MEMAllocator* allocator, ResMdl model, u16* binding, int bindingCount)
        : AnmObjChrGroup(allocator, model, binding, bindingCount, &child_, 1) {}
    virtual ~AnmObjChrRootScale();

    virtual const ChrAnmResult* GetResult(ChrAnmResult* result, u32 node);

private:
    AnmObjChr* child_;

    NW4R_G3D_TYPE_DECL(AnmObjChrRootScale, AnmObjChrGroup);
};

} // namespace g3d
} // namespace nw4r

#endif
