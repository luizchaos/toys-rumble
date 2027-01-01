#ifndef NW4R_EF_RES_H
#define NW4R_EF_RES_H

#include "nw4r/ef_base.h"
#include "revolution/gx.h"

// The contents of the files with the effects

namespace nw4r {
namespace ef {

const u8 CURVE_MAGIC = 0xAC;
const u8 CURVE_MAGIC_BAKED = 0xAB; // With the values of all the frames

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

enum CurveType {
    CURVE_TYPE_U8 = 0,
    CURVE_TYPE_POST_FIELD = 2,
    CURVE_TYPE_FLOAT = 3,
    CURVE_TYPE_TEXTURE = 4,
    CURVE_TYPE_CHILD = 5,
    CURVE_TYPE_ROTATION = 6,
    CURVE_TYPE_FIELD = 7,
};

// How a value changes with the time. The tables are one after the other, after this.
struct CurveHeader {
    enum ProcessFlag {
        PROCESS_SYNC = 1 << 2,
        PROCESS_STOP = 1 << 3,
        PROCESS_TIMING = 1 << 4,
        PROCESS_INFINITE_LOOP = 1 << 5,
        PROCESS_TURN = 1 << 6, // Goes and comes back
        PROCESS_FIT = 1 << 7,  // To the life
    };

    u8 magic;
    u8 target;
    u8 type;
    u8 enabledComponents;
    u8 processFlags;
    u8 loopCount;
    u16 randomSeed;
    u16 frameCount;
    u16 unkA;
    u32 keyTableSize;
    u32 rangeTableSize;
    u32 randomTableSize;
    u32 nameTableSize;
    u32 infoTableSize;
};

struct CurveTable {
    u16 count;
    u16 unk2;
    u8 data[1];
};

struct CurveNameTable {
    u16 count;
    u16 unk2;
    u32 pointers[1]; // And then the names
};

struct StageColor {
    u8 a;
    u8 b;
    u8 c;
    u8 d;
};

struct StageOperation {
    u8 operation;
    u8 bias;
    u8 scale;
    u8 clamp;
    u8 output;
};

struct BlendMode {
    u8 type;
    u8 sourceFactor;
    u8 destinationFactor;
    u8 operation;
};

struct ColorInput {
    enum TevColor {
        TEV_NONE,
        TEV_1_PRIMARY,
        TEV_1_SECONDARY,
        TEV_2_PRIMARY,
        TEV_2_SECONDARY,
        TEV_1_PRODUCT,
        TEV_2_PRODUCT,
    };

    enum RasterColor {
        RASTER_NONE,
        RASTER_LIGHTING,
    };

    u8 rasterColor;
    u8 tevColors[GX_MAX_TEVREG - 1];
    u8 tevKColors[GX_MAX_KCOLOR];
};

#pragma pack(push, 1)
struct Lighting {
    enum Mode {
        MODE_OFF,
        MODE_SIMPLE,
        MODE_HARDWARE,
    };

    enum Type {
        TYPE_NONE,
        TYPE_AMBIENT,
        TYPE_POINT,
    };

    u8 mode;
    u8 type;
    GXColor ambient;
    GXColor diffuse;
    float radius;
    math::VEC3 position;
};
#pragma pack(pop)

struct EmitterDrawSetting {
    enum Flag {
        DEPTH_TEST = 1 << 0,
        DEPTH_UPDATE = 1 << 1,
        DEPTH_BEFORE_TEXTURE = 1 << 2,
        CLIP_DISABLED = 1 << 3,
        TEXTURE_1 = 1 << 4,
        TEXTURE_2 = 1 << 5,
        TEXTURE_INDIRECT = 1 << 6,
        TEXTURE_1_PROJECTION = 1 << 7,
        TEXTURE_2_PROJECTION = 1 << 8,
        TEXTURE_INDIRECT_PROJECTION = 1 << 9,
        HIDDEN = 1 << 10,
        DRAW_ORDER = 1 << 11,
        FOG = 1 << 12,
        SAME_SIZE = 1 << 13,
        SAME_SCALE = 1 << 14,
    };

    enum AlphaFlickType {
        FLICK_NONE,
        FLICK_TRIANGLE,
        FLICK_SAWTOOTH_DOWN,
        FLICK_SAWTOOTH_UP,
        FLICK_SQUARE,
        FLICK_SINE,
    };

    enum Assist {
        ASSIST_NORMAL = 0,
        ASSIST_CROSS = 1,

        ASSIST_BILLBOARD_NORMAL = 0,
        ASSIST_BILLBOARD_Y,
        ASSIST_BILLBOARD_DIRECTIONAL,
        ASSIST_BILLBOARD_NO_ROLL,

        ASSIST_STRIPE_NORMAL = 0,
        ASSIST_STRIPE_CROSS,
        ASSIST_STRIPE_BILLBOARD,
        ASSIST_STRIPE_TUBE,
    };

    enum Ahead {
        AHEAD_SPEED = 0,
        AHEAD_EMITTER_CENTER,
        AHEAD_EMITTER_DESIGN,
        AHEAD_PARTICLE,
        AHEAD_PARTICLE_BOTH,
        AHEAD_NONE,
        AHEAD_STRIPE_PARTICLE_BOTH,
        AHEAD_7,
    };

    // In option2 of the strips
    enum StripeOption {
        STRIPE_CONNECT_NONE = 0,
        STRIPE_CONNECT_RING = 1,
        STRIPE_CONNECT_EMITTER = 2,
        STRIPE_CONNECT_MASK = 7,

        STRIPE_AXIS_Y = 0 << 3,
        STRIPE_AXIS_X = 1 << 3,
        STRIPE_AXIS_Z = 2 << 3,
        STRIPE_AXIS_XYZ = 3 << 3,
        STRIPE_AXIS_MASK = 7 << 3,

        STRIPE_TEXTURE_STRETCH = 0 << 6,
        STRIPE_TEXTURE_REPEAT = 1 << 6,
        STRIPE_TEXTURE_MASK = 3 << 6,
    };

    u16 flags;
    u8 alphaCompare0;
    u8 alphaCompare1;
    u8 alphaCompareOperation;
    u8 stageCount;
    u8 clampFlags;
    u8 indirectStage;
    u8 stageTextures[4];
    StageColor stageColors[4];
    StageOperation stageColorOperations[4];
    StageColor stageAlphas[4];
    StageOperation stageAlphaOperations[4];
    u8 stageKColors[4];
    u8 stageKAlphas[4];
    BlendMode blendMode;
    ColorInput colorInput;
    ColorInput alphaInput;
    u8 depthCompare;
    u8 alphaFlickType;
    u16 alphaFlickCycle;
    u8 alphaFlickRandom;
    u8 alphaFlickAmplitude;
    Lighting lighting;
    float indirectMtx[2][3];
    s8 indirectScale;
    s8 pivotX;
    s8 pivotY;
    u8 unkAB;
    u8 particleType;
    u8 assist;
    u8 ahead;
    u8 axis;
    u8 option0; // The meaning of these 3 depends on the type
    u8 option1;
    u8 option2;
    u8 unkB3;
    float depthOffset;
};

enum EmitFormType {
    EMIT_FORM_DISC,
    EMIT_FORM_LINE,
    EMIT_FORM_CUBE = 5,
    EMIT_FORM_CYLINDER = 7,
    EMIT_FORM_SPHERE,
    EMIT_FORM_POINT,
    EMIT_FORM_TORUS,
};

struct EmitterDesc {
    enum CommonFlag {
        SYNC_LIFE = 1 << 0, // The particles die with the emitter
        DISABLE_DRAW = 1 << 1,
        INFINITE_LIFE = 1 << 2,
        PARTICLE_INHERIT_SCALE = 1 << 5,
        PARTICLE_INHERIT_ROTATION = 1 << 6,
        CHILD_INHERIT_SCALE = 1 << 7,
        CHILD_INHERIT_ROTATION = 1 << 8,
        DISABLE_CALC = 1 << 9,
        PARTICLE_INHERIT_PIVOT = 1 << 10,
        CHILD_INHERIT_PIVOT = 1 << 11,
        CHILD_PARTICLE_INHERIT_SCALE = 1 << 12,
        CHILD_PARTICLE_INHERIT_ROTATION = 1 << 13,
        RELOCATED = 1 << 30,
    };

    enum EmitFlag {
        EMIT_LOD = 1 << 8,
        EMIT_BILLBOARD_Y = 1 << 15,
        EMIT_BILLBOARD = 1 << 16,
        EMIT_REGULAR = 1 << 17, // At equal distances
        EMIT_FIXED_START = 1 << 18,
        EMIT_UNIFORM = 1 << 24, // The same density in all the volume
        EMIT_SAME_SIZE = 1 << 25,
        EMIT_CENTERED = 1 << 26,
    };

    EmitFormType GetFormType() { return static_cast<EmitFormType>(emitFlags & 0xFF); }

    u32 commonFlags;
    u32 emitFlags;
    u16 emitterLife;
    u16 particleLife;
    s8 particleLifeRandom;
    s8 childParticleInheritTranslation;
    s8 emitIntervalRandom;
    s8 emitCountRandom;
    float emitCount;
    u16 emitStart;
    u16 emitPast; // Frames that the effect runs before the first one
    u16 emitInterval;
    s8 particleInheritTranslation;
    s8 childInheritTranslation;
    float formParameters[FORM_PARAMETER_COUNT];
    u16 emitDivision;
    s8 velocityRandom;
    s8 momentumRandom;
    float speedFromOrigin;
    float speedFromYAxis;
    float speedRandom;
    float speedNormal;
    float normalDiffusion;
    float speedDirection;
    float directionDiffusion;
    math::VEC3 direction;
    math::VEC3 scale;
    math::VEC3 rotation;
    math::VEC3 translation;
    u8 lodNear;
    u8 lodFar;
    u8 lodMinEmit;
    u8 lodAlpha;
    u32 randomSeed;
    u8 userData[8];
    EmitterDrawSetting drawSetting;
};

struct ParticleParameterDesc {
    GXColor colors[COLOR_LAYER_COUNT][COLOR_COUNT];
    math::VEC2 size;
    math::VEC2 scale;
    math::VEC3 rotation;
    math::VEC2 textureScales[TEXTURE_LAYER_COUNT];
    float textureRotations[TEXTURE_LAYER_COUNT];
    math::VEC2 textureTranslations[TEXTURE_LAYER_COUNT];
    TextureData* textures[TEXTURE_LAYER_COUNT];
    u16 textureWrap;
    u8 textureReverse;
    u8 alphaReference0;
    u8 alphaReference1;
    u8 rotationOffsetRandom[AXIS_COUNT];
    float rotationOffset[AXIS_COUNT];
    u8 textureNames[1];
};

// After this: the emitter, the size and the parameters of the particles, and two lists of curves (particles and
// emitter), each one with the count, how many are only for the start, the pointers and the sizes.
struct EmitterResource {
    EmitterDesc* GetEmitterDesc() {
        return reinterpret_cast<EmitterDesc*>(reinterpret_cast<u8*>(this) + sizeof(EmitterResource));
    }

    u8* SkipEmitterDesc() {
        u8* data = reinterpret_cast<u8*>(this);
        data += headerSize + sizeof(EmitterResource);
        return data;
    }

    EmitterDrawSetting* GetEmitterDrawSetting() { return &GetEmitterDesc()->drawSetting; }

    ParticleParameterDesc* GetParticleParameterDesc() {
        u8* data = SkipEmitterDesc();
        data += 4;
        return reinterpret_cast<ParticleParameterDesc*>(data);
    }

    u8* SkipParticleParameterDesc() {
        u8* data = SkipEmitterDesc();
#ifdef EF_PARTICLE_MANAGER
        u32 size = *reinterpret_cast<u32*>(data);
        size = static_cast<u32>(size);
        data += size + sizeof(u32);
#else
        data += *reinterpret_cast<u32*>(data) + sizeof(u32);
#endif
        return data;
    }

    u16 GetParticleTrackCount() {
        const u8* data = SkipParticleParameterDesc();
        u16 count = *(reinterpret_cast<const u16*>(data) + 0);
        return count;
    }

    u16 GetParticleStartTrackCount() {
        const u8* data = SkipParticleParameterDesc();
        u16 count = *(reinterpret_cast<const u16*>(data) + 1);
        return count;
    }

    u16 GetEmitterTrackCount() {
        const u8* data = SkipParticleParameterDesc();
        u16 particleCount = *reinterpret_cast<const u16*>(data);
        data += particleCount * 8 + 4;
        u16 count = *(reinterpret_cast<const u16*>(data) + 0);
        return count;
    }

    u16 GetEmitterStartTrackCount() {
        const u8* data = SkipParticleParameterDesc();
        u16 particleCount = *reinterpret_cast<const u16*>(data);
        data += particleCount * 8 + 4;
        u16 count = *(reinterpret_cast<const u16*>(data) + 1);
        return count;
    }

    u8** GetParticleTracks() {
        u8* data = SkipParticleParameterDesc();
        u8** tracks = reinterpret_cast<u8**>(data + 4);
        return tracks;
    }

    u8** GetEmitterTracks() {
        u8* data = SkipParticleParameterDesc();
        u16 particleCount = *reinterpret_cast<const u16*>(data);
        data += particleCount * 8 + 4;
        u8** tracks = reinterpret_cast<u8**>(data + 4);
        return tracks;
    }

    u8* GetParticleTrack(u16 index) {
#ifdef EF_PARTICLE_MANAGER
        u32 offset = index * sizeof(u8*);
        offset = static_cast<u32>(offset);
        return *reinterpret_cast<u8**>(reinterpret_cast<u8*>(GetParticleTracks()) + offset);
#else
        return GetParticleTracks()[index];
#endif
    }

    u8* GetEmitterTrack(u16 index) { return GetEmitterTracks()[index]; }

    void LocateTracks() {
        u8* data = SkipParticleParameterDesc();
        data += GetParticleTrackCount() * 8 + 4;
        data += GetEmitterTrackCount() * 8 + 4;

        u32* particleTracks = reinterpret_cast<u32*>(GetParticleTracks());
        u32* emitterTracks = reinterpret_cast<u32*>(GetEmitterTracks());
        u32* particleSizes = reinterpret_cast<u32*>(GetParticleTracks()) + GetParticleTrackCount();
        u32* emitterSizes = reinterpret_cast<u32*>(GetEmitterTracks()) + GetEmitterTrackCount();

        int i;
        for (i = 0; i < GetParticleTrackCount(); i++) {
            particleTracks[i] = reinterpret_cast<u32>(data);
            data += particleSizes[i];
        }
        for (i = 0; i < GetEmitterTrackCount(); i++) {
            emitterTracks[i] = reinterpret_cast<u32>(data);
            data += emitterSizes[i];
        }
    }

    char* name;
    u32 headerSize;
};

class ResEmitter {
public:
    explicit ResEmitter(EmitterResource* data = NULL) : data_(data) {}
    ResEmitter(const ResEmitter& other) : data_(other.data_) {}

    bool IsValid() const { return data_ != NULL; }
    EmitterResource* ptr() { return data_; }

private:
    EmitterResource* data_;
};

// A file with effects, and one with textures
struct EffectProject {
    u32 headerSize;
    ut::Link link;
    u16 nameLength;
    u16 unkE;
    char name[4];
};

struct TextureProject {
    u32 headerSize;
    ut::Link link;
    u16 nameLength;
    u16 unkE;
    char name[4];
};

// The files with the effects
class Resource {
public:
    static Resource* GetInstance();

    EffectProject* Add(u8* file);
    TextureProject* AddTexture(u8* file);

    // `project` can be NULL, to look in all the files
    ResEmitter FindEmitter(const char* name, EffectProject* project) const;
    EmitterResource* _FindEmitter(const char* name, EffectProject* project) const;
    u32 NumEmitter(EffectProject* project) const;
    EmitterResource* _GetEmitterIndexOf(u32 index, EffectProject* project) const;
    ResTexture FindTexture(const char* name, TextureProject* project) const;
    TextureData* _FindTexture(const char* name, TextureProject* project) const;

    u32 RelocateCommand(); // Changes the names to pointers. Returns how many were not found.
    bool RemoveEffectProject(EffectProject* project);
    bool RemoveTextureProject(TextureProject* project);

private:
    Resource();

    void Initialize();
    u32 relocateCurveTexture(u8* curve, const EmitterResource* emitter);
    u32 relocateCurveChild(u8* curve, const EmitterResource* emitter);

    ut::List effectProjects_;
    u32 emitterCount_;
    ut::List textureProjects_;
    u32 textureCount_;

    static Resource mResource;
};

} // namespace ef
} // namespace nw4r

#endif
