#ifndef GAME_GRAPHICS_COFFSCREENTEXTURE_H
#define GAME_GRAPHICS_COFFSCREENTEXTURE_H

#include "revolution/gx.h"
#include <memory>

// A texture that receives a copy of what was drawn, for effects that use the picture itself
class COffScreenTexture {
public:
    COffScreenTexture();
    ~COffScreenTexture();

    void Create(u16 width, u16 height, GXTexFmt format, GXTexWrapMode wrap, GXTexFilter filter);

    // Uses memory of the caller. Several textures can share it.
    void Init(std::tr1::shared_ptr<u8> image, u32 size, u16 width, u16 height, GXTexFmt format, GXTexWrapMode wrap,
              GXTexFilter filter);

    // Copies the top left corner of the frame buffer. `clear` also erases the frame buffer.
    void CopyFromEFB(bool clear);
    // The copy can use another format than the texture, to choose which channels or depth bits to keep
    void CopyFromEFB(GXTexFmt format, bool clear);

    const GXTexObj& GetTexObj() const { return texture_; }
    u16 GetWidth() const { return GXGetTexObjWidth(&texture_); }
    u16 GetHeight() const { return GXGetTexObjHeight(&texture_); }
    GXTexFmt GetFormat() const { return GXGetTexObjFmt(&texture_); }
    u32 GetSize() const { return size_; }
    u8* GetImage() const { return image_.get(); }
    std::tr1::shared_ptr<u8> ShareImage() const { return image_; }

private:
    GXTexObj texture_;
    std::tr1::shared_ptr<u8> image_;
    u32 size_;
};

#endif
