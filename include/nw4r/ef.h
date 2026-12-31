#ifndef NW4R_EF_H
#define NW4R_EF_H

// The library that draws particles. Incomplete: only what the game code uses so far.

#include "nw4r/math.h"
#include "revolution/gx.h"

namespace nw4r {
namespace ef {

struct TextureData {
    char* name;
    u16 width;
    u16 height;
    u32 imageSize;
    u8 format;
    u8 paletteFormat;
    u16 paletteEntryCount;
    u32 paletteSize;
    u8 hasMipmap;
    u8 minFilter;
    u8 magFilter;
    u8 unk17;
    float lodBias;
    u8* image;
    u8* palette;
    u32 unk24[7];
};

// A texture of the particles
class ResTexture {
public:
    explicit ResTexture(TextureData* data = NULL) : data_(data) {}
    explicit ResTexture(const ResTexture& other) : data_(other.data_) {}

    bool IsValid() const { return data_ != NULL; }
    TextureData* ptr() { return data_; }
    const TextureData* ptr() const { return data_; }

    void SetWidth(u16 width) { data_->width = width; }
    void SetHeight(u16 height) { data_->height = height; }
    void SetFormat(u8 format) { data_->format = format; }
    void SetMipmap(u8 hasMipmap) { data_->hasMipmap = hasMipmap; }
    void SetTexture(u8* image) { data_->image = image; }
    void SetTlutFormat(u8 format) { data_->paletteFormat = format; }
    void SetTlutEntries(u16 count) { data_->paletteEntryCount = count; }
    void SetTlut(u8* palette) { data_->palette = palette; }

private:
    TextureData* data_;
};

struct TextureProject;

// The files with the effects
class Resource {
public:
    static Resource* GetInstance();

    // `project` can be NULL, to look in all the files
    ResTexture FindTexture(const char* name, TextureProject* project) const;
};

// How to draw the particles
class DrawInfo {
public:
    DrawInfo() {
        math::MTX34Identity(&viewMtx_);
        math::MTX34Identity(&projectionMtx_);
        hasLight_ = false;
        lightMask_ = GX_LIGHT_NULL;
        alphaLightMask_ = GX_LIGHT_NULL;
        isSpotLight_ = true;
        fogType_ = GX_FOG_NONE;
        fogStart_ = 0.0f;
        fogEnd_ = 1.0f;
        fogNear_ = 0.0f;
        fogFar_ = 1.0f;
        depthOffset_ = 0.0f;
        depthOffsetOrigin_.x = 0.0f;
        depthOffsetOrigin_.y = 0.0f;
        depthOffsetOrigin_.z = 0.0f;
        materialColor_.r = materialColor_.g = materialColor_.b = 255;
        materialColor_.a = 255;
        ambientColor_.r = ambientColor_.g = ambientColor_.b = 0;
        ambientColor_.a = 255;
    }

    void SetViewMtx(const math::MTX34& mtx) { viewMtx_ = mtx; }
    void SetProjMtx(const math::MTX34& mtx) { projectionMtx_ = mtx; }

private:
    math::MTX34 viewMtx_;
    math::MTX34 projectionMtx_;
    bool hasLight_;
    GXLightID lightMask_;
    GXLightID alphaLightMask_;
    bool isSpotLight_;
    GXFogType fogType_;
    float fogStart_;
    float fogEnd_;
    float fogNear_;
    float fogFar_;
    GXColor fogColor_;
    float depthOffset_;
    math::VEC3 depthOffsetOrigin_;
    GXColor materialColor_;
    GXColor ambientColor_;
};

class LinkedObject;
class Effect;

// A pointer to an object that the library can delete at any time
class HandleBase {
public:
    HandleBase();
    HandleBase(const HandleBase& other);
    HandleBase(LinkedObject* object);

    HandleBase& operator=(const HandleBase& other);
    HandleBase& operator=(LinkedObject* object);

    bool IsValid() const;
    LinkedObject* GetPtr() const;

private:
    u32 id_;
    LinkedObject* object_;
};

template <typename T> class Handle : public HandleBase {
public:
    Handle() {}
};

// Everything that the particles need. The effects are in groups, which run and draw apart.
class EffectSystem {
public:
    static EffectSystem* GetInstance();

    u32 RetireEffectAll(u32 group);
    u32 RetireEmitterAll(u32 group);
    u32 RetireParticleAll(u32 group);

    void Calc(u32 group, u32 flags);
    void Draw(const DrawInfo& info, u32 group);
    void SetProcessCamera(const math::VEC3& position, const math::MTX34& mtx, float near, float far);
};

} // namespace ef
} // namespace nw4r

#endif
