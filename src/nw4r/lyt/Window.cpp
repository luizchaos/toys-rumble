#include "nw4r/lyt_window.h"

namespace nw4r {
namespace lyt {

enum TextureFlip {
    TEXTURE_FLIP_NONE,
    TEXTURE_FLIP_HORIZONTAL,
    TEXTURE_FLIP_VERTICAL,
    TEXTURE_FLIP_ROTATE_90,
    TEXTURE_FLIP_ROTATE_180,
    TEXTURE_FLIP_ROTATE_270,
};

struct TextureFlipInfo {
    u8 coords[detail::CORNER_COUNT][2];
    u8 axes[2]; // The coordinate of the texture for each axis of the screen
};

namespace {

TextureFlipInfo& GetTextureFlipInfo(u8 textureFlip) {
    static TextureFlipInfo infos[] = {
        {{{0, 0}, {1, 0}, {0, 1}, {1, 1}}, {0, 1}}, {{{1, 0}, {0, 0}, {1, 1}, {0, 1}}, {0, 1}},
        {{{0, 1}, {1, 1}, {0, 0}, {1, 0}}, {0, 1}}, {{{0, 1}, {0, 0}, {1, 1}, {1, 0}}, {1, 0}},
        {{{1, 1}, {0, 1}, {1, 0}, {0, 0}}, {0, 1}}, {{{1, 0}, {1, 1}, {0, 0}, {0, 1}}, {1, 0}},
    };
    return infos[textureFlip];
}

// For the part of the frame that starts in each corner: where it is, and its coordinates in the texture

void GetLTFrameSize(math::VEC2* position, Size* size, const math::VEC2& windowPosition, const Size& windowSize,
                    const WindowFrameSize& frameSize) {
    *position = windowPosition;
    size->width = windowSize.width - frameSize.right;
    size->height = frameSize.top;
}

void GetLTTexCoord(math::VEC2* texCoords, const Size& size, const Size& textureSize, u8 textureFlip) {
    const TextureFlipInfo& flip = GetTextureFlipInfo(textureFlip);
    int x = flip.axes[0];
    int y = flip.axes[1];
    math::VEC2 texture(textureSize.width, textureSize.height);
    texCoords[detail::CORNER_LEFT_TOP][x] = texCoords[detail::CORNER_LEFT_BOTTOM][x] =
        flip.coords[detail::CORNER_LEFT_TOP][x];
    texCoords[detail::CORNER_LEFT_TOP][y] = texCoords[detail::CORNER_RIGHT_TOP][y] =
        flip.coords[detail::CORNER_LEFT_TOP][y];
    texCoords[detail::CORNER_RIGHT_BOTTOM][x] = texCoords[detail::CORNER_RIGHT_TOP][x] =
        flip.coords[detail::CORNER_LEFT_TOP][x] +
        size.width /
            ((flip.coords[detail::CORNER_RIGHT_TOP][x] - flip.coords[detail::CORNER_LEFT_TOP][x]) * texture[x]);
    texCoords[detail::CORNER_RIGHT_BOTTOM][y] = texCoords[detail::CORNER_LEFT_BOTTOM][y] =
        flip.coords[detail::CORNER_LEFT_TOP][y] +
        size.height /
            ((flip.coords[detail::CORNER_LEFT_BOTTOM][y] - flip.coords[detail::CORNER_LEFT_TOP][y]) * texture[y]);
}

void GetRTFrameSize(math::VEC2* position, Size* size, const math::VEC2& windowPosition, const Size& windowSize,
                    const WindowFrameSize& frameSize) {
    *position = math::VEC2(windowPosition.x + windowSize.width - frameSize.right, windowPosition.y);
    size->width = frameSize.right;
    size->height = windowSize.height - frameSize.bottom;
}

void GetRTTexCoord(math::VEC2* texCoords, const Size& size, const Size& textureSize, u8 textureFlip) {
    const TextureFlipInfo& flip = GetTextureFlipInfo(textureFlip);
    int x = flip.axes[0];
    int y = flip.axes[1];
    math::VEC2 texture(textureSize.width, textureSize.height);
    texCoords[detail::CORNER_RIGHT_TOP][x] = texCoords[detail::CORNER_RIGHT_BOTTOM][x] =
        flip.coords[detail::CORNER_RIGHT_TOP][x];
    texCoords[detail::CORNER_RIGHT_TOP][y] = texCoords[detail::CORNER_LEFT_TOP][y] =
        flip.coords[detail::CORNER_RIGHT_TOP][y];
    texCoords[detail::CORNER_LEFT_BOTTOM][x] = texCoords[detail::CORNER_LEFT_TOP][x] =
        flip.coords[detail::CORNER_RIGHT_TOP][x] +
        size.width /
            ((flip.coords[detail::CORNER_LEFT_TOP][x] - flip.coords[detail::CORNER_RIGHT_TOP][x]) * texture[x]);
    texCoords[detail::CORNER_LEFT_BOTTOM][y] = texCoords[detail::CORNER_RIGHT_BOTTOM][y] =
        flip.coords[detail::CORNER_RIGHT_TOP][y] +
        size.height /
            ((flip.coords[detail::CORNER_RIGHT_BOTTOM][y] - flip.coords[detail::CORNER_RIGHT_TOP][y]) * texture[y]);
}

void GetLBFrameSize(math::VEC2* position, Size* size, const math::VEC2& windowPosition, const Size& windowSize,
                    const WindowFrameSize& frameSize) {
    *position = math::VEC2(windowPosition.x, windowPosition.y - frameSize.top);
    size->width = frameSize.left;
    size->height = windowSize.height - frameSize.top;
}

void GetLBTexCoord(math::VEC2* texCoords, const Size& size, const Size& textureSize, u8 textureFlip) {
    const TextureFlipInfo& flip = GetTextureFlipInfo(textureFlip);
    int x = flip.axes[0];
    int y = flip.axes[1];
    math::VEC2 texture(textureSize.width, textureSize.height);
    texCoords[detail::CORNER_LEFT_BOTTOM][x] = texCoords[detail::CORNER_LEFT_TOP][x] =
        flip.coords[detail::CORNER_LEFT_BOTTOM][x];
    texCoords[detail::CORNER_LEFT_BOTTOM][y] = texCoords[detail::CORNER_RIGHT_BOTTOM][y] =
        flip.coords[detail::CORNER_LEFT_BOTTOM][y];
    texCoords[detail::CORNER_RIGHT_TOP][x] = texCoords[detail::CORNER_RIGHT_BOTTOM][x] =
        flip.coords[detail::CORNER_LEFT_BOTTOM][x] +
        size.width /
            ((flip.coords[detail::CORNER_RIGHT_BOTTOM][x] - flip.coords[detail::CORNER_LEFT_BOTTOM][x]) * texture[x]);
    texCoords[detail::CORNER_RIGHT_TOP][y] = texCoords[detail::CORNER_LEFT_TOP][y] =
        flip.coords[detail::CORNER_LEFT_BOTTOM][y] +
        size.height /
            ((flip.coords[detail::CORNER_LEFT_TOP][y] - flip.coords[detail::CORNER_LEFT_BOTTOM][y]) * texture[y]);
}

void GetRBFrameSize(math::VEC2* position, Size* size, const math::VEC2& windowPosition, const Size& windowSize,
                    const WindowFrameSize& frameSize) {
    *position =
        math::VEC2(windowPosition.x + frameSize.left, windowPosition.y - windowSize.height + frameSize.bottom);
    size->width = windowSize.width - frameSize.left;
    size->height = frameSize.bottom;
}

void GetRBTexCoord(math::VEC2* texCoords, const Size& size, const Size& textureSize, u8 textureFlip) {
    const TextureFlipInfo& flip = GetTextureFlipInfo(textureFlip);
    int x = flip.axes[0];
    int y = flip.axes[1];
    math::VEC2 texture(textureSize.width, textureSize.height);
    texCoords[detail::CORNER_RIGHT_BOTTOM][x] = texCoords[detail::CORNER_RIGHT_TOP][x] =
        flip.coords[detail::CORNER_RIGHT_BOTTOM][x];
    texCoords[detail::CORNER_RIGHT_BOTTOM][y] = texCoords[detail::CORNER_LEFT_BOTTOM][y] =
        flip.coords[detail::CORNER_RIGHT_BOTTOM][y];
    texCoords[detail::CORNER_LEFT_TOP][x] = texCoords[detail::CORNER_LEFT_BOTTOM][x] =
        flip.coords[detail::CORNER_RIGHT_BOTTOM][x] +
        size.width /
            ((flip.coords[detail::CORNER_LEFT_BOTTOM][x] - flip.coords[detail::CORNER_RIGHT_BOTTOM][x]) * texture[x]);
    texCoords[detail::CORNER_LEFT_TOP][y] = texCoords[detail::CORNER_RIGHT_TOP][y] =
        flip.coords[detail::CORNER_RIGHT_BOTTOM][y] +
        size.height /
            ((flip.coords[detail::CORNER_RIGHT_TOP][y] - flip.coords[detail::CORNER_RIGHT_BOTTOM][y]) * texture[y]);
}

} // namespace

ut::detail::RuntimeTypeInfo Window::typeInfo(&Pane::typeInfo);

Window::Window(const res::Window* file, const ResBlockSet& blocks) : Pane(file), content_() {
    const res::WindowContent* content = detail::AtOffset<const res::WindowContent>(file, file->contentOffset);
    u8 textureCount = ut::Min<u8>(content->texCoordCount, 8);
    InitContent(textureCount);

    const u32* materials = detail::AtOffset<u32>(blocks.materials, sizeof(res::MaterialList));
    inflation_ = file->inflation;
    for (int i = 0; i < detail::CORNER_COUNT; i++) {
        content_.vertexColors[i] = content->vertexColors[i];
    }
    if (textureCount != 0 && !content_.texCoords.IsEmpty()) {
        content_.texCoords.Copy(&content[1], textureCount);
    }
    const res::Material* material = detail::AtOffset<res::Material>(blocks.materials, materials[content->material]);
    material_ = Layout::NewObject<Material>(material, blocks);

    frameCount_ = 0;
    frames_ = NULL;
    if (file->frameCount != 0) {
        InitFrame(file->frameCount);
        const u32* frames = detail::AtOffset<u32>(file, file->frameTableOffset);
        for (int i = 0; i < frameCount_; i++) {
            const res::WindowFrame* frame = detail::AtOffset<res::WindowFrame>(file, frames[i]);
            frames_[i].textureFlip = frame->textureFlip;
            const res::Material* material =
                detail::AtOffset<res::Material>(blocks.materials, materials[frame->material]);
            frames_[i].material = Layout::NewObject<Material>(material, blocks);
        }
    }
}

void Window::InitContent(u8 textureCount) {
    if (textureCount != 0) {
        ReserveTexCoord(textureCount);
    }
}

void Window::InitFrame(u8 frameCount) {
    frameCount_ = 0;
    frames_ = Layout::NewArray<Frame>(frameCount);
    if (frames_ != NULL) {
        frameCount_ = frameCount;
    }
}

Window::~Window() {
    Layout::DeleteArray(frames_, frameCount_);
    if (material_ != NULL && !material_->IsUserAllocated()) {
        Layout::DeleteObject(material_);
        material_ = NULL;
    }
    content_.texCoords.Free();
}

void Window::ReserveTexCoord(u8 count) {
    content_.texCoords.Reserve(count);
}

Material* Window::FindMaterialByName(const char* name, bool recursive) {
    if (material_ != NULL && detail::EqualsMaterialName(material_->GetName(), name)) {
        return material_;
    }
    for (int i = 0; i < frameCount_; i++) {
        if (detail::EqualsMaterialName(frames_[i].material->GetName(), name)) {
            return frames_[i].material;
        }
    }
    if (recursive) {
        for (PaneList::Iterator it = children_.GetBeginIter(); it != children_.GetEndIter(); it++) {
            Material* material = it->FindMaterialByName(name, recursive);
            if (material != NULL) {
                return material;
            }
        }
    }
    return NULL;
}

ut::Color Window::GetVtxColor(u32 index) const {
    return content_.vertexColors[index];
}

void Window::SetVtxColor(u32 index, ut::Color color) {
    content_.vertexColors[index] = color;
}

u8 Window::GetVtxColorElement(u32 index) const {
    return detail::GetVtxColorElement(content_.vertexColors, index);
}

void Window::SetVtxColorElement(u32 index, u8 value) {
    detail::SetVtxColorElement(content_.vertexColors, index, value);
}

void Window::DrawSelf(const DrawInfo& info) {
    LoadMtx(info);
    WindowFrameSize frameSize = GetFrameSize(frameCount_, frames_);
    math::VEC2 position = GetVtxPos();
    DrawContent(position, frameSize, globalAlpha_);
    switch (frameCount_) {
    case 1:
        DrawFrame(position, frames_[0], frameSize, globalAlpha_);
        break;
    case 4:
        DrawFrame4(position, frames_, frameSize, globalAlpha_);
        break;
    case 8:
        DrawFrame8(position, frames_, frameSize, globalAlpha_);
        break;
    }
}

void Window::AnimateSelf(u32 option) {
    Pane::AnimateSelf(option);
    if (IsVisible() || (option & ANIMATE_ONLY_VISIBLE) == 0) {
        for (int i = 0; i < frameCount_; i++) {
            frames_[i].material->Animate();
        }
    }
}

void Window::UnbindAnimationSelf(AnimTransform* animation) {
    for (int i = 0; i < frameCount_; i++) {
        frames_[i].material->UnbindAnimation(animation);
    }
    Pane::UnbindAnimationSelf(animation);
}

void Window::DrawContent(const math::VEC2& position, const WindowFrameSize& frameSize, u8 alpha) {
    bool hasColors = detail::IsModulateVertexColor(content_.vertexColors, alpha);
    hasColors = material_->SetupGX(hasColors, alpha);
    detail::SetVertexFormat(hasColors, content_.texCoords.GetSize());
    detail::DrawQuad(math::VEC2(position.x + frameSize.left - inflation_.left,
                                position.y - frameSize.top + inflation_.top),
                     Size(size_.width - frameSize.left + inflation_.left - frameSize.right + inflation_.right,
                          size_.height - frameSize.top + inflation_.top - frameSize.bottom + inflation_.bottom),
                     content_.texCoords.GetSize(), content_.texCoords.GetArray(),
                     hasColors ? content_.vertexColors : NULL, alpha);
}

// The same material for the 4 parts
void Window::DrawFrame(const math::VEC2& position, const Frame& frame, const WindowFrameSize& frameSize, u8 alpha) {
    if (frame.material->GetTextureNum() != 0) {
        bool hasColors = detail::IsModulateVertexColor(NULL, alpha);
        hasColors = frame.material->SetupGX(hasColors, alpha);
        detail::SetVertexFormat(hasColors, 1);

        Size textureSize = detail::GetTextureSize(frame.material, 0);
        ut::Color colors[detail::CORNER_COUNT];
        detail::TexCoord texCoords[1];
        math::VEC2 polygon;
        Size polygonSize;

        GetLTFrameSize(&polygon, &polygonSize, position, size_, frameSize);
        GetLTTexCoord(texCoords[0], polygonSize, textureSize, TEXTURE_FLIP_NONE);
        detail::DrawQuad(polygon, polygonSize, 1, texCoords, hasColors ? colors : NULL, alpha);

        GetRTFrameSize(&polygon, &polygonSize, position, size_, frameSize);
        GetRTTexCoord(texCoords[0], polygonSize, textureSize, TEXTURE_FLIP_HORIZONTAL);
        detail::DrawQuad(polygon, polygonSize, 1, texCoords, hasColors ? colors : NULL, alpha);

        GetRBFrameSize(&polygon, &polygonSize, position, size_, frameSize);
        GetRBTexCoord(texCoords[0], polygonSize, textureSize, TEXTURE_FLIP_ROTATE_180);
        detail::DrawQuad(polygon, polygonSize, 1, texCoords, hasColors ? colors : NULL, alpha);

        GetLBFrameSize(&polygon, &polygonSize, position, size_, frameSize);
        GetLBTexCoord(texCoords[0], polygonSize, textureSize, TEXTURE_FLIP_VERTICAL);
        detail::DrawQuad(polygon, polygonSize, 1, texCoords, hasColors ? colors : NULL, alpha);
    }
}

void Window::DrawFrame4(const math::VEC2& position, const Frame* frames, const WindowFrameSize& frameSize, u8 alpha) {
    ut::Color colors[detail::CORNER_COUNT];
    detail::TexCoord texCoords[1];
    math::VEC2 polygon;
    Size polygonSize;
    bool isModulated = detail::IsModulateVertexColor(NULL, alpha);

    if (frames[0].material->GetTextureNum() != 0) {
        bool hasColors = frames[0].material->SetupGX(isModulated, alpha);
        GetLTFrameSize(&polygon, &polygonSize, position, size_, frameSize);
        GetLTTexCoord(texCoords[0], polygonSize, detail::GetTextureSize(frames[0].material, 0), frames[0].textureFlip);
        detail::SetVertexFormat(hasColors, 1);
        detail::DrawQuad(polygon, polygonSize, 1, texCoords, hasColors ? colors : NULL, alpha);
    }

    if (frames[1].material->GetTextureNum() != 0) {
        bool hasColors = frames[1].material->SetupGX(isModulated, alpha);
        GetRTFrameSize(&polygon, &polygonSize, position, size_, frameSize);
        GetRTTexCoord(texCoords[0], polygonSize, detail::GetTextureSize(frames[1].material, 0), frames[1].textureFlip);
        detail::SetVertexFormat(hasColors, 1);
        detail::DrawQuad(polygon, polygonSize, 1, texCoords, hasColors ? colors : NULL, alpha);
    }

    if (frames[3].material->GetTextureNum() != 0) {
        bool hasColors = frames[3].material->SetupGX(isModulated, alpha);
        GetRBFrameSize(&polygon, &polygonSize, position, size_, frameSize);
        GetRBTexCoord(texCoords[0], polygonSize, detail::GetTextureSize(frames[3].material, 0), frames[3].textureFlip);
        detail::SetVertexFormat(hasColors, 1);
        detail::DrawQuad(polygon, polygonSize, 1, texCoords, hasColors ? colors : NULL, alpha);
    }

    if (frames[2].material->GetTextureNum() != 0) {
        bool hasColors = frames[2].material->SetupGX(isModulated, alpha);
        GetLBFrameSize(&polygon, &polygonSize, position, size_, frameSize);
        GetLBTexCoord(texCoords[0], polygonSize, detail::GetTextureSize(frames[2].material, 0), frames[2].textureFlip);
        detail::SetVertexFormat(hasColors, 1);
        detail::DrawQuad(polygon, polygonSize, 1, texCoords, hasColors ? colors : NULL, alpha);
    }
}

// The 4 corners, and then the left, right, top and bottom sides
void Window::DrawFrame8(const math::VEC2& position, const Frame* frames, const WindowFrameSize& frameSize, u8 alpha) {
    ut::Color colors[detail::CORNER_COUNT];
    detail::TexCoord texCoords[1];
    Size polygonSize;
    bool isModulated = detail::IsModulateVertexColor(NULL, alpha);

    if (frames[0].material->GetTextureNum() != 0) {
        bool hasColors = frames[0].material->SetupGX(isModulated, alpha);
        polygonSize = Size(frameSize.left, frameSize.top);
        GetLTTexCoord(texCoords[0], polygonSize, detail::GetTextureSize(frames[0].material, 0), frames[0].textureFlip);
        detail::SetVertexFormat(hasColors, 1);
        detail::DrawQuad(position, polygonSize, 1, texCoords, hasColors ? colors : NULL, alpha);
    }

    if (frames[6].material->GetTextureNum() != 0) {
        bool hasColors = frames[6].material->SetupGX(isModulated, alpha);
        polygonSize = Size(size_.width - frameSize.left - frameSize.right, frameSize.top);
        GetLTTexCoord(texCoords[0], polygonSize, detail::GetTextureSize(frames[6].material, 0), frames[6].textureFlip);
        detail::SetVertexFormat(hasColors, 1);
        detail::DrawQuad(math::VEC2(position.x + frameSize.left, position.y), polygonSize, 1, texCoords,
                         hasColors ? colors : NULL, alpha);
    }

    if (frames[1].material->GetTextureNum() != 0) {
        bool hasColors = frames[1].material->SetupGX(isModulated, alpha);
        polygonSize = Size(frameSize.right, frameSize.top);
        GetRTTexCoord(texCoords[0], polygonSize, detail::GetTextureSize(frames[1].material, 0), frames[1].textureFlip);
        detail::SetVertexFormat(hasColors, 1);
        detail::DrawQuad(math::VEC2(position.x + size_.width - frameSize.right, position.y), polygonSize, 1, texCoords,
                         hasColors ? colors : NULL, alpha);
    }

    if (frames[5].material->GetTextureNum() != 0) {
        bool hasColors = frames[5].material->SetupGX(isModulated, alpha);
        polygonSize = Size(frameSize.right, size_.height - frameSize.top - frameSize.bottom);
        GetRTTexCoord(texCoords[0], polygonSize, detail::GetTextureSize(frames[5].material, 0), frames[5].textureFlip);
        detail::SetVertexFormat(hasColors, 1);
        detail::DrawQuad(math::VEC2(position.x + size_.width - frameSize.right, position.y - frameSize.top),
                         polygonSize, 1, texCoords, hasColors ? colors : NULL, alpha);
    }

    if (frames[3].material->GetTextureNum() != 0) {
        bool hasColors = frames[3].material->SetupGX(isModulated, alpha);
        polygonSize = Size(frameSize.right, frameSize.bottom);
        GetRBTexCoord(texCoords[0], polygonSize, detail::GetTextureSize(frames[3].material, 0), frames[3].textureFlip);
        detail::SetVertexFormat(hasColors, 1);
        detail::DrawQuad(math::VEC2(position.x + size_.width - frameSize.right,
                                    position.y - size_.height + frameSize.bottom),
                         polygonSize, 1, texCoords, hasColors ? colors : NULL, alpha);
    }

    if (frames[7].material->GetTextureNum() != 0) {
        bool hasColors = frames[7].material->SetupGX(isModulated, alpha);
        polygonSize = Size(size_.width - frameSize.left - frameSize.right, frameSize.bottom);
        GetRBTexCoord(texCoords[0], polygonSize, detail::GetTextureSize(frames[7].material, 0), frames[7].textureFlip);
        detail::SetVertexFormat(hasColors, 1);
        detail::DrawQuad(math::VEC2(position.x + frameSize.left, position.y - size_.height + frameSize.bottom),
                         polygonSize, 1, texCoords, hasColors ? colors : NULL, alpha);
    }

    if (frames[2].material->GetTextureNum() != 0) {
        bool hasColors = frames[2].material->SetupGX(isModulated, alpha);
        polygonSize = Size(frameSize.left, frameSize.bottom);
        GetLBTexCoord(texCoords[0], polygonSize, detail::GetTextureSize(frames[2].material, 0), frames[2].textureFlip);
        detail::SetVertexFormat(hasColors, 1);
        detail::DrawQuad(math::VEC2(position.x, position.y - size_.height + frameSize.bottom),
                         polygonSize, 1, texCoords, hasColors ? colors : NULL, alpha);
    }

    if (frames[4].material->GetTextureNum() != 0) {
        bool hasColors = frames[4].material->SetupGX(isModulated, alpha);
        polygonSize = Size(frameSize.left, size_.height - frameSize.top - frameSize.bottom);
        GetLBTexCoord(texCoords[0], polygonSize, detail::GetTextureSize(frames[4].material, 0), frames[4].textureFlip);
        detail::SetVertexFormat(hasColors, 1);
        detail::DrawQuad(math::VEC2(position.x, position.y - frameSize.top), polygonSize, 1, texCoords,
                         hasColors ? colors : NULL, alpha);
    }
}

WindowFrameSize Window::GetFrameSize(u8 frameCount, const Frame* frames) {
    WindowFrameSize result = {0.0f, 0.0f, 0.0f, 0.0f};
    switch (frameCount) {
    case 1: {
        Size size = detail::GetTextureSize(frames[0].material, 0);
        result.left = size.width;
        result.top = size.height;
        result.right = size.width;
        result.bottom = size.height;
    } break;
    case 4:
    case 8: {
        Size size = detail::GetTextureSize(frames[0].material, 0);
        result.left = size.width;
        result.top = size.height;
        size = detail::GetTextureSize(frames[3].material, 0);
        result.right = size.width;
        result.bottom = size.height;
    } break;
    }
    return result;
}

u8 Window::GetMaterialNum() const {
    return frameCount_ + 1;
}

// The content is the first one
Material* Window::GetMaterial(u32 index) const {
    if (index == 0) {
        return GetContentMaterial();
    } else {
        return GetFrameMaterial(index - 1);
    }
}

Material* Window::GetFrameMaterial(u32 index) const {
    if (index >= frameCount_) {
        return NULL;
    }
    return frames_[index].material;
}

Material* Window::GetContentMaterial() const {
    return static_cast<const Pane*>(this)->GetMaterial();
}

} // namespace lyt
} // namespace nw4r
