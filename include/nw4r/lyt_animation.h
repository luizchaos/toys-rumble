#ifndef NW4R_LYT_ANIMATION_H
#define NW4R_LYT_ANIMATION_H

#include "nw4r/lyt.h"
#include "types.h"

namespace nw4r {
namespace lyt {

class Group;

// An animation file (.brlan)
class AnimResource {
public:
    AnimResource();
    explicit AnimResource(const void* file) { Set(file); }

    void Set(const void* file);
    void Init();

    u16 GetGroupNum() const;
    const AnimationGroupRef* GetGroupArray() const;
    bool IsDescendingBind() const; // Also the children of the panes of the groups
    u16 GetAnimationShareInfoNum() const;
    const AnimationShareInfo* GetAnimationShareInfoArray() const;
    u16 CalcAnimationNum(Pane* pane, bool recursive) const;
    u16 CalcAnimationNum(Group* group, bool recursive) const;

    const res::AnimationBlock* GetResourceBlock() const { return block_; }

private:
    const res::BinaryFileHeader* file_;
    const res::AnimationBlock* block_;
    const res::AnimationTagBlock* tag_;
    const res::AnimationShareBlock* share_;
};

class AnimTransformBasic : public AnimTransform {
public:
    AnimTransformBasic();
    virtual ~AnimTransformBasic();

    virtual void SetResource(const res::AnimationBlock* block, ResourceAccessor* accessor);
    virtual void SetResource(const res::AnimationBlock* block, ResourceAccessor* accessor, u16 linkCount);
    virtual void Bind(Pane* pane, bool recursive, bool disable);
    virtual void Bind(Material* material, bool disable);
    virtual void Animate(u32 index, Pane* pane);
    virtual void Animate(u32 index, Material* material);

    // Uses the first free link from `link`. Returns the next one, or NULL when all are in use.
    template <typename T> AnimationLink* Bind(T* target, AnimationLink* link, u16 index, bool disable);
    AnimationLink* FindUnbindLink(AnimationLink* link) const;

private:
    void** files_; // The textures
    AnimationLink* links_;
    u16 linkCount_;
};

namespace detail {

// The part of an animation that is for one pane, to use it with other panes
class AnimPaneTree {
public:
    AnimPaneTree(Pane* pane, const AnimResource& resource) : resource_() {
        Init();
        Set(pane, resource);
    }

    void Init();
    void Set(Pane* pane, const AnimResource& resource);
    AnimTransform* Bind(Layout* layout, Pane* pane, ResourceAccessor* accessor) const;

    u16 GetLinkNum() const { return linkCount_; }

private:
    enum {
        MAX_MATERIALS = 9,
        CONTENT_NONE = 0xFFFF,
    };

    static u16 FindAnimContent(const res::AnimationBlock* block, const char* name, u8 type);

    AnimResource resource_;
    u16 paneContent_;
    u16 linkCount_;
    u16 materialContents_[MAX_MATERIALS];
    u8 materialCount_;
};

AnimationLink* FindAnimationLink(AnimationLinkList* links, AnimTransform* animation);
AnimationLink* FindAnimationLink(AnimationLinkList* links, const AnimResource& resource);
void UnbindAnimationLink(AnimationLinkList* links, AnimTransform* animation); // All of them for NULL

} // namespace detail

} // namespace lyt
} // namespace nw4r

#endif
