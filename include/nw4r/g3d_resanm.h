#ifndef NW4R_G3D_RESANM_H
#define NW4R_G3D_RESANM_H

#include "nw4r/g3d_res.h"
#include "nw4r/ut.h"

// How the library reads the animations, and the values of each kind of animation at a point

namespace nw4r {
namespace g3d {

namespace detail {

float GetResKeyFrameAnmResult(const ResKeyFrameAnmData* animation, float frame);
u32 GetResColorAnmResult(const ResColorAnmFramesData* animation, float frame);

inline float GetResAnmResult(const ResAnmData* data, float frame, bool isConstant) {
    if (isConstant) {
        return data->constant;
    }
    const ResKeyFrameAnmData* animation =
        reinterpret_cast<const ResKeyFrameAnmData*>(reinterpret_cast<const char*>(data) + data->offset);
    return GetResKeyFrameAnmResult(animation, frame);
}

inline u32 GetResColorAnmResult(const ResColorAnmData* data, float frame, bool isConstant) {
    if (isConstant) {
        return data->constant;
    }
    const ResColorAnmFramesData* animation =
        reinterpret_cast<const ResColorAnmFramesData*>(reinterpret_cast<const char*>(data) + data->offset);
    return GetResColorAnmResult(animation, frame);
}

// One bit for each frame, from the highest one
inline bool GetResBoolAnmFramesResult(const ResBoolAnmFramesData* animation, int frame) {
    const u32* bits = animation->bits;
    u32 index = static_cast<u32>(frame);
    u32 wordIndex = index / 32;
    u32 bitIndex = index % 32;
    u32 mask = (1U << 31) >> bitIndex;
    u32 word = bits[wordIndex];
    return word & mask;
}

inline bool GetResBoolAnmResult(const ResBoolAnmData* data, int frame) {
    const ResBoolAnmFramesData* animation =
        reinterpret_cast<const ResBoolAnmFramesData*>(reinterpret_cast<const char*>(data) + data->offset);
    return GetResBoolAnmFramesResult(animation, frame);
}

template <typename T> inline float ClipFrame(const T& data, float frame) {
    if (frame <= 0.0f) {
        return 0.0f;
    }
    if (data.frameCount <= frame) {
        return data.frameCount;
    }
    return frame;
}

inline u32 GetAddress(const void* pointer) {
    return reinterpret_cast<u32>(pointer);
}

inline const void* AddOffset(const void* base, s32 offset) {
    return reinterpret_cast<const void*>(GetAddress(base) + offset);
}

// The name that a list of distances leads to
inline ResName GetName(const s32* names, int index) {
    s32 offset = names[index];
    return ResName((char*)names + offset - sizeof(u32));
}

inline u32 GetAligned4(u32 size) {
    return (size + 3) & ~3;
}

} // namespace detail

struct ClrAnmResult {
    enum {
        // The ones of the channels of light, and then the ones of the color stages
        MATERIAL_0,
        MATERIAL_1,
        AMBIENT_0,
        AMBIENT_1,
        TEV_0,
        TEV_1,
        TEV_2,
        TEV_K0,
        TEV_K1,
        TEV_K2,
        TEV_K3,
        COLOR_COUNT,
    };

    u32 exists; // One bit for each color
    u32 colors[COLOR_COUNT];
    u32 masks[COLOR_COUNT];
};

struct TexPatAnmResult {
    enum {
        TEXTURE_COUNT = 8,
    };

    u8 textureExists; // One bit for each one
    u8 paletteExists;
    ResTex textures[TEXTURE_COUNT];
    ResPltt palettes[TEXTURE_COUNT];
};

struct TexSrtAnmResult : TexSrtTypedef {
    enum {
        MATRIX_COUNT = 8,
        INDIRECT_MATRIX_COUNT = 3,
    };

    u32 flags; // The ones of TexSrt, for each matrix
    u32 indirectFlags;
    TexMatrixMode matrixMode;
    TexSrt matrices[MATRIX_COUNT + INDIRECT_MATRIX_COUNT];
};

// The arrays that a shape changes
struct ShpAnmVtxSet {
    ResVtxPos positions;
    ResVtxNrm normals;
    ResVtxClr colors;
};

struct BlendVtx {
    ShpAnmVtxSet vertices;
    float weight;
};

struct ShpAnmResult {
    enum {
        FLAG_EXISTS = 1 << 0,
        FLAG_POSITIONS = 1 << 1,
        FLAG_NORMALS = 1 << 2,
        FLAG_COLORS = 1 << 3,

        MAX_SHAPES = 32,
    };

    u32 flags;
    u32 count;
    ShpAnmVtxSet baseVertices;
    float baseWeight;
    BlendVtx shapes[MAX_SHAPES];
};

struct FogAnmResult {
    GXFogType type;
    float start;
    float end;
    ut::Color color;
};

struct ResAnmFogData {
    enum {
        FLAG_CONSTANT_START = 1 << 29,
        FLAG_CONSTANT_END = 1 << 30,
        FLAG_CONSTANT_COLOR = 1 << 31,
    };

    u32 size;
    s32 sceneOffset;
    s32 nameOffset;
    u32 id;
    u32 refNumber;
    u32 flags;
    GXFogType type;
    ResAnmData start;
    ResAnmData end;
    ResColorAnmData color;
};

class ResAnmFog : public ResCommon<ResAnmFogData> {
public:
    explicit ResAnmFog(void* data = NULL) : ResCommon<ResAnmFogData>(data) {}

    void GetAnmResult(FogAnmResult* result, float frame) const;
    u32 GetID() const { return ref().id; }
};

struct AmbLightAnmResult {
    enum {
        FLAG_COLOR = 1 << 0,
        FLAG_ALPHA = 1 << 1,
    };

    u32 flags;
    u32 color;
};

struct ResAnmAmbLightData {
    enum {
        FLAG_CONSTANT = 1 << 31,
    };

    u32 size;
    s32 sceneOffset;
    s32 nameOffset;
    u32 id;
    u32 refNumber;
    u32 flags;
    ResColorAnmData color;
};

class ResAnmAmbLight : public ResCommon<ResAnmAmbLightData> {
public:
    explicit ResAnmAmbLight(void* data = NULL) : ResCommon<ResAnmAmbLightData>(data) {}

    void GetAnmResult(AmbLightAnmResult* result, float frame) const;
    u32 GetID() const { return ref().id; }
    u32 GetRefNumber() const { return ref().refNumber; }
};

struct ResAnmLightDataTypedef {
    enum LightType {
        LIGHTTYPE_POINT,
        LIGHTTYPE_DIRECTIONAL,
        LIGHTTYPE_SPOT,
    };

    enum {
        FLAG_TYPE_MASK = 1 << 0 | 1 << 1,
        FLAG_ENABLE = 1 << 2,
        FLAG_SPECULAR = 1 << 3,
        FLAG_COLOR = 1 << 4,
        FLAG_ALPHA = 1 << 5,
    };
};

struct LightAnmResult : ResAnmLightDataTypedef {
    u32 specularId;
    u32 flags;
    math::VEC3 position;
    math::VEC3 target;
    ut::Color color;
    GXDistAttnFn distanceFunction;
    float distance;
    float brightness;
    GXSpotFn spotFunction;
    float cutoff;
    ut::Color specularColor;
    float shininess;
};

struct ResAnmLightData : ResAnmLightDataTypedef {
    enum {
        // The parts that do not change
        FLAG_CONSTANT_POSITION_X = 1 << 19,
        FLAG_CONSTANT_POSITION_Y = 1 << 20,
        FLAG_CONSTANT_POSITION_Z = 1 << 21,
        FLAG_CONSTANT_COLOR = 1 << 22,
        FLAG_CONSTANT_ENABLE = 1 << 23,
        FLAG_CONSTANT_TARGET_X = 1 << 24,
        FLAG_CONSTANT_TARGET_Y = 1 << 25,
        FLAG_CONSTANT_TARGET_Z = 1 << 26,
        FLAG_CONSTANT_CUTOFF = 1 << 27,
        FLAG_CONSTANT_DISTANCE = 1 << 28,
        FLAG_CONSTANT_BRIGHTNESS = 1 << 29,
        FLAG_CONSTANT_SPECULAR_COLOR = 1 << 30,
        FLAG_CONSTANT_SHININESS = 1 << 31,
    };

    u32 size;
    s32 sceneOffset;
    s32 nameOffset;
    u32 id;
    u32 refNumber;
    u32 specularId;
    s32 userDataOffset;
    u32 flags;
    ResBoolAnmData enable;
    ResAnmData positionX;
    ResAnmData positionY;
    ResAnmData positionZ;
    ResColorAnmData color;
    ResAnmData targetX;
    ResAnmData targetY;
    ResAnmData targetZ;
    GXDistAttnFn distanceFunction;
    ResAnmData distance;
    ResAnmData brightness;
    GXSpotFn spotFunction;
    ResAnmData cutoff;
    ResColorAnmData specularColor;
    ResAnmData shininess;
};

class ResAnmLight : public ResCommon<ResAnmLightData>, public ResAnmLightDataTypedef {
public:
    explicit ResAnmLight(void* data = NULL) : ResCommon<ResAnmLightData>(data) {}

    void GetAnmResult(LightAnmResult* result, float frame) const;
    u32 GetID() const { return ref().id; }
    u32 GetRefNumber() const { return ref().refNumber; }
    u32 GetSpecularLightIdx() const { return ref().specularId; }
    bool HasSpecularLight() const { return ref().flags & FLAG_SPECULAR; }
};

struct ResLightSetData {
    enum {
        MAX_LIGHTS = 8,
        INVALID_ID = 0xFFFF,
    };

    u32 size;
    s32 sceneOffset;
    s32 nameOffset;
    u32 id;
    u32 refNumber;
    s32 ambientNameOffset;
    u16 ambientId;
    u8 lightCount;
    s32 lightNameOffsets[MAX_LIGHTS];
    u16 lightIds[MAX_LIGHTS];
};

// The lights that some of the models use
class ResLightSet : public ResCommon<ResLightSetData> {
public:
    explicit ResLightSet(void* data = NULL) : ResCommon<ResLightSetData>(data) {}

    bool Bind(const ResAnmScn scene);

    bool HasAmbLight() const { return ref().ambientNameOffset != 0; }
    ResName GetAmbLightResName() const {
        const ResLightSetData& data = ref();
        if (data.ambientNameOffset != 0) {
            return ResName((char*)(&data) + data.ambientNameOffset - sizeof(u32));
        }
        return ResName(NULL);
    }
    u32 GetAmbLightID() const { return ref().ambientId; }
    u32 GetLightID(u32 index) const { return ref().lightIds[index]; }
    u32 GetNumLight() const { return ref().lightCount; }
    bool IsAmbLightBound() const { return !HasAmbLight() || GetAmbLightID() != ResLightSetData::INVALID_ID; }
    ResName GetLightResName(u32 index) const {
        const ResLightSetData& data = ref();
        const s32* names = data.lightNameOffsets;
        return ResName((char*)(names) + names[index] - sizeof(u32));
    }
};

// These write a result in a model, or in the commands of a material
void ApplyVisAnmResult(ResMdl model, AnmObjVis* animation);
void ApplyVisAnmResult(u8* visibility, ResMdl model, AnmObjVis* animation);
void ApplyClrAnmResult(ResMatChan channels, ResMatTevColor stages, const ClrAnmResult* result);
void ApplyTexPatAnmResult(ResTexObj textures, ResTlutObj palettes, const TexPatAnmResult* result);
void ApplyTexSrtAnmResult(ResTexSrt matrices, const TexSrtAnmResult* result) __attribute__((noinline));
void ApplyTexSrtAnmResult(ResTexSrt matrices, ResMatIndMtxAndScale indirectMatrices, const TexSrtAnmResult* result);

// The matrix of the texture coordinates
void CalcTexMtx(math::MTX34* matrix, bool isSet, const TexSrt& srt, TexSrt::Flags flags);
void CalcTexMtx(math::MTX34* matrix, bool isSet, const TexSrt& srt, TexSrt::Flags flags,
                TexSrtTypedef::TexMatrixMode mode);

namespace detail {
namespace dcc {

// Each program that makes models moves the textures in its own way. These return if `matrix` has a value.
bool CalcTexMtx_Basic(math::MTX34* matrix, bool isSet, const TexSrt& srt, TexSrt::Flags flags);
bool CalcTexMtx_Maya(math::MTX34* matrix, bool isSet, const TexSrt& srt, TexSrt::Flags flags);
bool CalcTexMtx_Xsi(math::MTX34* matrix, bool isSet, const TexSrt& srt, TexSrt::Flags flags);
bool CalcTexMtx_3dsmax(math::MTX34* matrix, bool isSet, const TexSrt& srt, TexSrt::Flags flags);

} // namespace dcc
} // namespace detail

} // namespace g3d
} // namespace nw4r

#endif
