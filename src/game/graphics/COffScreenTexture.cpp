#include "game/graphics/COffScreenTexture.h"

#include "game/core/Memory.h"
#include "nw4r/g3d.h"
#include "revolution/os/OSCache.h"

COffScreenTexture::COffScreenTexture() : size_(0) {}

COffScreenTexture::~COffScreenTexture() {}

void COffScreenTexture::Create(u16 width, u16 height, GXTexFmt format, GXTexWrapMode wrap, GXTexFilter filter) {
    u32 size = GXGetTexBufferSize(width, height, format, GX_FALSE, 0);
    std::tr1::shared_ptr<u8> image(static_cast<u8*>(Memory::Alloc(size)), Memory::Free);
    DCFlushRange(image.get(), size);
    Init(image, size, width, height, format, wrap, filter);
}

void COffScreenTexture::Init(std::tr1::shared_ptr<u8> image, u32 size, u16 width, u16 height, GXTexFmt format,
                             GXTexWrapMode wrap, GXTexFilter filter) {
    image_ = image;
    size_ = size;
    GXInitTexObj(&texture_, image_.get(), width, height, format, wrap, wrap, GX_FALSE);
    GXInitTexObjLOD(&texture_, filter, filter, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
}

// Textures are stored in blocks of 32 bytes, so the width of a block depends on the size of a texel
static inline u32 GetBlockWidth(GXTexFmt format) {
    u32 width;
    switch (format) {
        default:
            width = 4;
            break;
        case GX_TF_I4:
        case GX_TF_I8:
        case GX_TF_IA4:
        case GX_TF_Z8:
        case GX_CTF_R4:
        case GX_CTF_RA4:
        case GX_CTF_A8:
        case GX_CTF_R8:
        case GX_CTF_G8:
        case GX_CTF_B8:
        case GX_CTF_Z4:
        case GX_CTF_Z8M:
        case GX_CTF_Z8L:
            width = 8;
            break;
    }
    return width;
}

void COffScreenTexture::CopyFromEFB(bool clear) {
    GXTexFmt format = GXGetTexObjFmt(&texture_);
    const GXRenderModeObj* mode = nw4r::g3d::G3DState::GetRenderModeObj();

    // The filter that reduces the flicker of the TV would blur the texture
    GXSetCopyFilter(mode->aa, mode->sample_pattern, GX_FALSE, mode->vfilter);

    // The size of a copy must be even
    u16 width = GXGetTexObjWidth(&texture_);
    u16 height = (GXGetTexObjHeight(&texture_) + 1) & ~1;
    GXSetTexCopySrc(0, 0, (width + 1) & ~1, height);
    u16 mask = GetBlockWidth(format) - 1;
    GXSetTexCopyDst((width + mask) & ~mask, height, format, GX_FALSE);
    GXCopyTex(image_.get(), clear);
    GXPixModeSync();

    GXSetCopyFilter(mode->aa, mode->sample_pattern, GX_TRUE, mode->vfilter);
}

void COffScreenTexture::CopyFromEFB(GXTexFmt format, bool clear) {
    const GXRenderModeObj* mode = nw4r::g3d::G3DState::GetRenderModeObj();
    GXSetCopyFilter(mode->aa, mode->sample_pattern, GX_FALSE, mode->vfilter);

    u16 width = GXGetTexObjWidth(&texture_);
    u16 height = (GXGetTexObjHeight(&texture_) + 1) & ~1;
    GXSetTexCopySrc(0, 0, (width + 1) & ~1, height);
    u16 mask = GetBlockWidth(format) - 1;
    GXSetTexCopyDst((width + mask) & ~mask, height, format, GX_FALSE);
    GXCopyTex(image_.get(), clear);
    GXPixModeSync();

    GXSetCopyFilter(mode->aa, mode->sample_pattern, GX_TRUE, mode->vfilter);
}
