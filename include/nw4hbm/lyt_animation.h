#ifndef NW4HBM_LYT_ANIMATION_H
#define NW4HBM_LYT_ANIMATION_H

#include "nw4hbm/lyt.h"
#include "types.h"

namespace nw4hbm {
namespace lyt {

class AnimTransformBasic : public AnimTransform {
public:
    AnimTransformBasic();
    virtual ~AnimTransformBasic();

    virtual void SetResource(const res::AnimationBlock* block, ResourceAccessor* accessor);
    virtual void Bind(Pane* pane, bool recursive);
    virtual void Bind(Material* material);
    virtual void Animate(u32 index, Pane* pane);
    virtual void Animate(u32 index, Material* material);

private:
    void** files_; // The textures
    AnimationLink* links_;
    u16 linkCount_;
};

namespace detail {

AnimationLink* FindAnimationLink(AnimationLinkList* links, AnimTransform* animation);

} // namespace detail

} // namespace lyt
} // namespace nw4hbm

#endif
