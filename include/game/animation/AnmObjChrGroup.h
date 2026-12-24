#ifndef GAME_ANIMATION_ANMOBJCHRGROUP_H
#define GAME_ANIMATION_ANMOBJCHRGROUP_H

#include "nw4r/g3d.h"
#include "nw4r/ut.h"

// The game adds its own classes to the library
namespace nw4r {
namespace g3d {

// Controls several animations as one. The derived classes decide how to join their results.
class AnmObjChrGroup : public AnmObjChr {
public:
    AnmObjChrGroup(MEMAllocator* allocator, ResMdl model, u16* binding, int bindingCount, AnmObjChr** children,
                   int childCount);
    virtual ~AnmObjChrGroup();

    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual void SetFrame(float frame);
    virtual float GetFrame() const;
    virtual void UpdateFrame();
    virtual void SetUpdateRate(float rate);
    virtual float GetUpdateRate() const;
    virtual bool Bind(const ResMdl model);
    virtual void Release();
    virtual bool Bind(const ResMdl model, u32 node, BindOption option);
    virtual void Release(const ResMdl model, u32 node, BindOption option);

    virtual AnmObjChr* AttachChild(int index, AnmObjChr* child);
    virtual AnmObjChr* DetachChild(int index);
    virtual void DetachAllChildren();

    void SetRootScale(const math::VEC3& scale);

protected:
    // Changes the size of the whole model. Nodes other than the root stay as they are.
    const ChrAnmResult* ApplyRootScale(ChrAnmResult* result, u32 node) const;

    ResMdl model_;
    int childCount_;
    AnmObjChr** children_;
    u32 rootScaleFlags_;
    math::VEC3 rootScale_;

    NW4R_G3D_TYPE_DECL(AnmObjChrGroup, AnmObjChr);
};

} // namespace g3d
} // namespace nw4r

#endif
