#ifndef NW4HBM_LYT_WINDOW_H
#define NW4HBM_LYT_WINDOW_H

#include "nw4hbm/lyt.h"
#include "types.h"

namespace nw4hbm {
namespace lyt {

struct WindowFrameSize {
    float left;
    float right;
    float top;
    float bottom;
};

// A pane with a frame around its content. The frame has one material for everything, one for each corner, or also one
// for each side.
class Window : public Pane {
public:
    Window(const res::Window* file, const ResBlockSet& blocks);
    virtual ~Window();

    virtual const ut::detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const { return &typeInfo; }

    virtual void DrawSelf(const DrawInfo& info);
    virtual void AnimateSelf(u32 option);
    virtual ut::Color GetVtxColor(u32 index) const;
    virtual void SetVtxColor(u32 index, ut::Color color);
    virtual u8 GetVtxColorElement(u32 index) const;
    virtual void SetVtxColorElement(u32 index, u8 value);
    virtual Material* FindMaterialByName(const char* name, bool recursive);
    virtual void UnbindAnimationSelf(AnimTransform* animation);
    virtual AnimationLink* FindAnimationLink(AnimTransform* animation);
    virtual void SetAnimationEnable(AnimTransform* animation, bool enable, bool recursive);

    static ut::detail::RuntimeTypeInfo typeInfo;

private:
    struct Content {
        ut::Color vertexColors[detail::CORNER_COUNT];
        detail::TexCoordAry texCoords;
    };

    struct Frame {
        u8 textureFlip;
        Material* material;
    };

    virtual Material* GetContentMaterial() const;
    virtual Material* GetFrameMaterial(u32 index) const;
    virtual void DrawContent(const math::VEC2& position, const WindowFrameSize& frameSize, u8 alpha);
    virtual void DrawFrame(const math::VEC2& position, const Frame& frame, const WindowFrameSize& frameSize, u8 alpha);
    virtual void DrawFrame4(const math::VEC2& position, const Frame* frames, const WindowFrameSize& frameSize,
                            u8 alpha);
    virtual void DrawFrame8(const math::VEC2& position, const Frame* frames, const WindowFrameSize& frameSize,
                            u8 alpha);

    WindowFrameSize GetFrameSize(u8 frameCount, const Frame* frames);

    res::InflationLRTB inflation_;
    Content content_;
    Frame* frames_;
    u8 frameCount_;
};

} // namespace lyt
} // namespace nw4hbm

#endif
