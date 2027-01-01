#ifndef NW4R_LYT_WINDOW_H
#define NW4R_LYT_WINDOW_H

#include "nw4r/lyt.h"
#include "types.h"

namespace nw4r {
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
    virtual u8 GetMaterialNum() const;
    virtual Material* GetMaterial(u32 index) const;

    static ut::detail::RuntimeTypeInfo typeInfo;

private:
    struct Content {
        Content() : vertexColors(), texCoords() {}

        ut::Color vertexColors[detail::CORNER_COUNT];
        detail::TexCoordAry texCoords;
    };

    struct Frame {
        Frame() : textureFlip(0), material(NULL) {}
        ~Frame() { Layout::DeleteObject(material); }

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

    void InitContent(u8 textureCount);
    void InitFrame(u8 frameCount);
    void ReserveTexCoord(u8 count);
    static WindowFrameSize GetFrameSize(u8 frameCount, const Frame* frames);

    res::InflationLRTB inflation_;
    Content content_;
    Frame* frames_;
    u8 frameCount_;
};

} // namespace lyt
} // namespace nw4r

#endif
