#ifndef NW4R_G3D_H
#define NW4R_G3D_H

#include "nw4r/math.h"
#include "nw4r/ut.h"
#include "revolution/gx.h"
#include "revolution/mem.h"
#include "revolution/os/OSFastCast.h"
#include <stddef.h>

namespace nw4r {
namespace g3d {

void G3dInit(bool enableLockedCache);
void G3dReset();

namespace detail {

inline void* AllocFromAllocator(MEMAllocator* allocator, u32 size) {
    return MEMAllocFromAllocator(allocator, size);
}

inline void FreeToAllocator(MEMAllocator* allocator, void* memory) {
    MEMFreeToAllocator(allocator, memory);
}

} // namespace detail

class Camera;
class Fog;
class LightSetting;

namespace G3DState {

class IndMtxOp; // The matrices of the indirect textures

enum {
    CAMERA_COUNT = 32,
    FOG_COUNT = 32,
    LIGHT_COUNT = 128,
    TEXTURE_MATRIX_FUNCTION_COUNT = 256,
    LIGHT_SET_COUNT = 128,
};

enum {
    INVALIDATE_TEX = 1 << 0,
    INVALIDATE_TLUT = 1 << 1,
    INVALIDATE_TEV = 1 << 2,
    INVALIDATE_GENMODE = 1 << 3,
    INVALIDATE_SHP = 1 << 4,
    INVALIDATE_CURRMTX = 1 << 5,
    INVALIDATE_TEXMTX = 1 << 6,
    INVALIDATE_MISC = 1 << 7,
    INVALIDATE_FOG = 1 << 8,
    INVALIDATE_LIGHT = 1 << 9,
    INVALIDATE_POSMTX = 1 << 10,
    INVALIDATE_ALL = 0x7FF,
};

// How a texture that depends on the scene takes its coordinates
enum ScnDependentTexMtxFuncType {
    SCNDEPENDENT_TEXMTX_FUNCTYPE_SRC_TEXCOORD,
    SCNDEPENDENT_TEXMTX_FUNCTYPE_SRC_NRM,
    SCNDEPENDENT_TEXMTX_FUNCTYPE_SRC_POS,
    SCNDEPENDENT_TEXMTX_FUNCTYPE_SRC_COLOR,

    SCNDEPENDENT_TEXMTX_FUNCTYPE_COUNT,
    SCNDEPENDENT_TEXMTX_FUNCTYPE_TEXMTX_NOT_EXIST = SCNDEPENDENT_TEXMTX_FUNCTYPE_SRC_TEXCOORD,
};

void SetCameraProjMtx(const Camera& camera, int index, bool isCurrent);
void SetFog(const Fog fog, int index);
void SetViewPosNrmMtxArray(const math::MTX34* positions, const math::MTX33* normals,
                           const math::MTX34* textures);
void SetLightSetting(const LightSetting& setting);

const GXRenderModeObj* GetRenderModeObj();
void SetRenderModeObj(const GXRenderModeObj& mode);

// The library skips commands that would not change anything. Call this after using GX without the library.
void Invalidate(u32 what = INVALIDATE_ALL);

} // namespace G3DState

// The position of a node of a model at a point of an animation
struct ChrAnmResult {
    enum {
        FLAG_ANM_EXISTS = 1 << 0,
        FLAG_MTX_IDENT = 1 << 1,
        FLAG_ROT_TRANS_ZERO = 1 << 2,
        FLAG_SCALE_ONE = 1 << 3,
        FLAG_SCALE_UNIFORM = 1 << 4,
        FLAG_ROT_ZERO = 1 << 5,
        FLAG_TRANS_ZERO = 1 << 6,
        // The animation lacks this part. The one of the model takes its place.
        FLAG_PATCH_SCALE = 1 << 7,
        FLAG_PATCH_ROT = 1 << 8,
        FLAG_PATCH_TRANS = 1 << 9,
        // The node does not take the scale of its parent, or it has children like that
        FLAG_SSC_APPLY = 1 << 10,
        FLAG_SSC_PARENT = 1 << 11,
        FLAG_XSI_SCALING = 1 << 12,
        FLAG_ROT_RAW_FMT = 1 << 31, // `rotation` has the angles
    };

    u32 flags;
    math::VEC3 scale;
    math::VEC3 rotation;
    math::MTX34 transform;

    void GetScale(math::VEC3* scale) const;
    bool GetRotateDeg(math::VEC3* rotation) const; // False when it has to find the angles
    void GetTranslate(math::VEC3* translation) const;
    void GetRotTrans(math::MTX34* transform) const;
    void GetMtx(math::MTX34* transform) const; // With the scale
    void SetScale(const math::VEC3* scale);
    void SetRotateDeg(const math::VEC3* rotation);
    void SetTranslate(const math::VEC3* translation);
    void SetRotTrans(const math::MTX34* transform);
    void SetMtx(const math::MTX34* transform); // With the scale
};

// A pointer to a part of a resource file
template <typename T> class ResCommon {
public:
    explicit ResCommon(const void* data) : data_(static_cast<T*>(const_cast<void*>(data))) {}

    bool IsValid() const { return data_ != NULL; }
    bool operator==(const ResCommon& other) const { return data_ == other.data_; }
    bool operator!=(const ResCommon& other) const { return data_ != other.data_; }

    T* ptr() { return data_; }
    const T* ptr() const { return data_; }
    T& ref() { return *ptr(); }
    const T& ref() const { return *ptr(); }

protected:
    // Offset 0 means that the part does not exist
    template <typename U> const U* FromOffset(s32 offset) const {
        if (offset != 0) {
            return reinterpret_cast<const U*>(reinterpret_cast<const u8*>(data_) + offset);
        }
        return NULL;
    }
    // For a part that has a class
    template <typename U> const U GetObject(s32 offset) const {
        const u8* data = reinterpret_cast<const u8*>(data_);
        if (offset != 0) {
            return U(const_cast<u8*>(data + offset));
        }
        return U(NULL);
    }
    template <typename U> U* GetPointer(s32 offset) {
        u8* data = reinterpret_cast<u8*>(data_);
        if (offset != 0) {
            return reinterpret_cast<U*>(data + offset);
        }
        return NULL;
    }
    template <typename U> const U* GetPointer(s32 offset) const {
        const u8* data = reinterpret_cast<const u8*>(data_);
        if (offset != 0) {
            return reinterpret_cast<const U*>(data + offset);
        }
        return NULL;
    }
    template <typename U> const U* GetRawPointer(s32 offset) const {
        return reinterpret_cast<const U*>((char*)data_ + offset);
    }

    T* data_;
};

struct ResNameData {
    u32 length;
    char text[4];
};

// Texts with their length. The offsets of the files lead to the first character.
class ResName : public ResCommon<const ResNameData> {
public:
    explicit ResName(const void* data) : ResCommon<const ResNameData>(data) {}

    u32 GetLength() const { return ref().length; }
    const char* GetName() const { return ref().text; }
    bool operator==(const ResName other) const;
};

struct ResDicNodeData {
    u16 id;
    u16 flags;
    u16 left;
    u16 right;
    s32 nameOffset;
    s32 dataOffset;
};

struct ResDicData {
    u32 size;
    u32 count;
    ResDicNodeData nodes[1]; // The first one is the start of the search tree, without data
};

// Finds parts of a file by their names
class ResDic : public ResCommon<const ResDicData> {
public:
    explicit ResDic(const void* data) : ResCommon<const ResDicData>(data) {}

    u32 GetNumData() const {
        if (IsValid()) {
            return ref().count;
        }
        return 0;
    }
    void* operator[](const char* name) const;
    void* Find(const char* name, u32 length) const;
    void* operator[](const ResName name) const;
    void* operator[](int index) const {
        if (IsValid()) {
            return const_cast<void*>(FromOffset<void>(ref().nodes[index + 1].dataOffset));
        }
        return NULL;
    }
    s32 GetIndex(const ResName name) const;

    enum {
        NOT_FOUND = -1,
    };

private:
    ResDicNodeData* Get(const ResName name) const;
    ResDicNodeData* Get(const char* text, u32 length) const;
};

struct ResUserDataEntryData {
    u32 size;
    s32 valuesOffset;
    u32 count;
    u32 type;
};

// Values with a name that the artists add to a node
class ResUserDataEntry : public ResCommon<const ResUserDataEntryData> {
public:
    enum Type {
        TYPE_INT,
        TYPE_FLOAT,
        TYPE_STRING,
    };

    explicit ResUserDataEntry(const void* data) : ResCommon<const ResUserDataEntryData>(data) {}

    u32 GetType() const { return ref().type; }
    u32 GetCount() const { return ref().count; }
    const GXColor& GetColor() const { return *reinterpret_cast<const GXColor*>(GetInts()); }
    s32 GetInt() const { return *GetInts(); }
    const s32* GetInts() const {
        const u8* data = reinterpret_cast<const u8*>(data_);
        s32 offset = ref().valuesOffset;
        if (offset != 0) {
            return reinterpret_cast<const s32*>(data + offset);
        }
        return NULL;
    }
    const float* GetFloats() const {
        s32 offset = ref().valuesOffset;
        return offset != 0 ? reinterpret_cast<const float*>(reinterpret_cast<const u8*>(data_) + offset) : NULL;
    }
};

struct ResUserDataData {
    u32 size;
    ResDicData entries;
};

class ResUserData : public ResCommon<const ResUserDataData> {
public:
    explicit ResUserData(const void* data) : ResCommon<const ResUserDataData>(data) {}

    ResUserDataEntry GetEntry(const char* name) const { return ResUserDataEntry(ResDic(&ref().entries)[name]); }
};

struct ResNodeData {
    // Nodes that turn to the camera
    enum Billboard {
        BILLBOARD_OFF,
        BILLBOARD_STD,
        BILLBOARD_PERSP_STD,
        BILLBOARD_ROT,
        BILLBOARD_PERSP_ROT,
        BILLBOARD_Y,
        BILLBOARD_PERSP_Y,

        BILLBOARD_COUNT,
    };

    enum {
        FLAG_TRANSLATION_ZERO = 1 << 1,
        FLAG_ROTATION_ZERO = 1 << 2,
        FLAG_SCALE_ONE = 1 << 3,
        FLAG_SCALE_UNIFORM = 1 << 4,
        FLAG_SSC_APPLY = 1 << 5,
        FLAG_SSC_PARENT = 1 << 6,
        FLAG_VISIBLE = 1 << 8,
        FLAG_BILLBOARD_PARENT = 1 << 10, // Some node above it turns to the camera
    };

    u32 size;
    s32 modelOffset;
    s32 nameOffset;
    u32 id;
    u32 matrixId;
    u32 flags;
    u32 billboard;
    u32 billboardNode;
    math::_VEC3 scale;
    math::_VEC3 rotation; // In degrees
    math::_VEC3 translation;
    math::_VEC3 volumeMin;
    math::_VEC3 volumeMax;
    s32 parentOffset;
    s32 childOffset;
    s32 nextOffset;
    s32 previousOffset;
    s32 userDataOffset;
    math::_MTX34 matrix;
    math::_MTX34 inverseMatrix;
};

// A part of a model that can move, such as a bone
class ResNode : public ResCommon<const ResNodeData> {
public:
    explicit ResNode(const void* data = NULL) : ResCommon<const ResNodeData>(data) {}

    ResName GetResName() const {
        const ResNodeData& data = ref();
        if (data.nameOffset != 0) {
            return ResName((char*)(&data) + data.nameOffset - sizeof(u32));
        }
        return ResName(NULL);
    }
    void SetVisibility(bool isVisible) {
        if (!IsValid()) {
            return;
        }
        if (isVisible) {
            const_cast<ResNodeData*>(ptr())->flags |= ResNodeData::FLAG_VISIBLE;
        } else {
            const_cast<ResNodeData*>(ptr())->flags &= ~ResNodeData::FLAG_VISIBLE;
        }
    }
    ResNodeData::Billboard GetBillboardMode() const {
        if (IsValid()) {
            return static_cast<ResNodeData::Billboard>(ptr()->billboard);
        }
        return ResNodeData::BILLBOARD_OFF;
    }
    bool IsVisible() const {
        if (IsValid()) {
            return ptr()->flags & ResNodeData::FLAG_VISIBLE;
        }
        return false;
    }
    ResNode GetChildNode() const { return GetObject<ResNode>(ref().childOffset); }
    ResNode GetNextSibling() const { return GetObject<ResNode>(ref().nextOffset); }
    ResNode GetParentNode() const { return FromOffset(ref().parentOffset); }
    u32 GetID() const { return IsValid() ? data_->id : 0; }
    u32 GetMtxID() const { return IsValid() ? data_->matrixId : 0; }
    ResUserData GetResUserData();

    void CalcChrAnmResult(ChrAnmResult* result) const;
    void PatchChrAnmResult(ChrAnmResult* result) const;

private:
    ResNode FromOffset(s32 offset) const {
        if (offset != 0) {
            return ResNode(reinterpret_cast<const u8*>(data_) + offset);
        }
        return ResNode(NULL);
    }
};

struct ResMdlInfoData {
    u32 size;
    s32 modelOffset;
    u32 scalingRule;
    u32 textureMatrixMode;
    u32 vertexCount;
    u32 triangleCount;
    s32 pathOffset;
    u32 viewMatrixCount;
    bool needsNormalMatrices;
    bool needsTextureMatrices;
    bool hasVolume;
    u8 envelopeMatrixMode;
    s32 matrixNodesOffset;
    math::_VEC3 volumeMin;
    math::_VEC3 volumeMax;
};

// What program made a model decides how the scale of a node changes its children
enum ScalingRule {
    SCALINGRULE_STANDARD,
    SCALINGRULE_SOFTIMAGE,
    SCALINGRULE_MAYA,
};

class ResMdlInfo : public ResCommon<const ResMdlInfoData> {
public:
    // How exact the normals are in the vertices that follow several nodes
    enum EnvelopeMatrixMode {
        ENVELOPE_NORMAL,
        ENVELOPE_APPROXIMATE,
        ENVELOPE_EXACT,
    };

    explicit ResMdlInfo(const void* data) : ResCommon<const ResMdlInfoData>(data) {}

    ScalingRule GetScalingRule() const { return static_cast<ScalingRule>(ref().scalingRule); }
    EnvelopeMatrixMode GetEnvelopeMatrixMode() const {
        return static_cast<EnvelopeMatrixMode>(ref().envelopeMatrixMode);
    }
    u32 GetNumViewMtx() const { return ref().viewMatrixCount; }
    u32 GetNumPosNrmMtx() const { return *GetMatrixNodes(); }
    // Negative for the matrix of several nodes
    s32 GetNodeIDFromMtxID(u32 id) const { return reinterpret_cast<const s32*>(GetMatrixNodes() + 1)[id]; }

private:
    const u32* GetMatrixNodes() const {
        return reinterpret_cast<const u32*>(reinterpret_cast<const u8*>(&ref()) + ref().matrixNodesOffset);
    }
};

struct ResMdlData {
    u32 signature;
    u32 size;
    u32 revision;
    s32 fileOffset;
    s32 byteCodeDictionaryOffset;
    s32 nodeDictionaryOffset;
    s32 positionDictionaryOffset;
    s32 normalDictionaryOffset;
    s32 colorDictionaryOffset;
    s32 texCoordDictionaryOffset;
    s32 furVectorDictionaryOffset;
    s32 furPositionDictionaryOffset;
    s32 materialDictionaryOffset;
    s32 tevDictionaryOffset;
    s32 shapeDictionaryOffset;
    s32 textureNameDictionaryOffset;
    s32 paletteNameDictionaryOffset;
    s32 userDataOffset;
    s32 nameOffset;
    ResMdlInfoData info;
};

class ResFile;
class ResMat;
class ResShp;
class ResTexPlttInfoOffset;
struct ResVtxPosData;
struct ResVtxNrmData;
struct ResVtxClrData;
class ResVtxPos;
class ResVtxNrm;
class ResVtxClr;
class ResVtxTexCoord;
class ResVtxFurPos;
class ResVtxFurVec;

// A model of a resource file
class ResMdl : public ResCommon<ResMdlData> {
public:
    explicit ResMdl(void* data) : ResCommon<ResMdlData>(data) {}

    void Init();
    void Terminate();
    bool Bind(const ResFile file);
    void Release();
    bool CheckRevision() const { return ref().revision == REVISION; }

    ResFile GetParent() const;
    const u8* GetResByteCode(const char* name) const;

    ResNode GetResNode(const char* name) const;
    ResNode GetResNode(const ResName name) const;
    ResNode GetResNode(int index) const;
    ResNode GetResNode(u32 index) const;
    u32 GetResNodeNumEntries() const;
    ResVtxPos GetResVtxPos(const ResName name) const;
    ResVtxPos GetResVtxPos(int index) const;
    ResVtxPos GetResVtxPos(u32 index) const;
    u32 GetResVtxPosNumEntries() const;
    ResVtxNrm GetResVtxNrm(const ResName name) const;
    ResVtxNrm GetResVtxNrm(int index) const;
    ResVtxNrm GetResVtxNrm(u32 index) const;
    u32 GetResVtxNrmNumEntries() const;
    ResVtxClr GetResVtxClr(const ResName name) const;
    ResVtxClr GetResVtxClr(int index) const;
    ResVtxClr GetResVtxClr(u32 index) const;
    u32 GetResVtxClrNumEntries() const;
    ResVtxTexCoord GetResVtxTexCoord(int index) const;
    u32 GetResVtxTexCoordNumEntries() const;
    ResVtxFurPos GetResVtxFurPos(int index) const;
    u32 GetResVtxFurPosNumEntries() const;
    ResVtxFurVec GetResVtxFurVec(int index) const;
    u32 GetResVtxFurVecNumEntries() const;
    ResMat GetResMat(const char* name) const;
    ResMat GetResMat(const ResName name) const;
    ResMat GetResMat(int index) const;
    ResMat GetResMat(u32 index) const;
    u32 GetResMatNumEntries() const;
    ResShp GetResShp(const char* name) const;
    ResShp GetResShp(int index) const;
    ResShp GetResShp(u32 index) const;
    u32 GetResShpNumEntries() const;
    ResTexPlttInfoOffset GetResTexPlttInfoOffsetFromTexName(int index) const;
    u32 GetResTexPlttInfoOffsetFromTexNameNumEntries() const;

    ResMdlInfo GetResMdlInfo() const { return ResMdlInfo(&ref().info); }

private:
    enum {
        REVISION = 11,
    };
};

// What an animation does after its last frame
enum AnmPolicy {
    ANM_POLICY_ONETIME,
    ANM_POLICY_LOOP,
    ANM_POLICY_MAX,
};

// The value of an animation, or the distance to its frames
union ResAnmData {
    float constant;
    s32 offset;
};
union ResColorAnmData {
    u32 constant;
    s32 offset;
};
union ResBoolAnmData {
    s32 offset;
};

struct ResKeyFrameData {
    float frame;
    float value;
    float slope;
};

struct ResKeyFrameAnmData {
    u16 count;
    float inverseRange;
    ResKeyFrameData frames[1];
};

struct ResColorAnmFramesData {
    u32 colors[1];
};

struct ResBoolAnmFramesData {
    u32 bits[1];
};

// How the movement of a node is stored
struct ResAnmChrNodeData {
    enum {
        // The lowest bits are the ones of ChrAnmResult
        FLAG_SCALE_UNIFORM = 1 << 4,

        // These parts have only one value
        FLAG_SCALE_X_CONST = 1 << 13,
        FLAG_SCALE_Y_CONST = 1 << 14,
        FLAG_SCALE_Z_CONST = 1 << 15,
        FLAG_ROT_X_CONST = 1 << 16,
        FLAG_ROT_Y_CONST = 1 << 17,
        FLAG_ROT_Z_CONST = 1 << 18,
        FLAG_TRANS_X_CONST = 1 << 19,
        FLAG_TRANS_Y_CONST = 1 << 20,
        FLAG_TRANS_Z_CONST = 1 << 21,

        FLAG_HAS_SCALE = 1 << 22,
        FLAG_HAS_ROT = 1 << 23,
        FLAG_HAS_TRANS = 1 << 24,
        FLAG_HAS_SHIFT = 22,
        FLAG_HAS_MASK = FLAG_HAS_SCALE | FLAG_HAS_ROT | FLAG_HAS_TRANS,

        // Key frames of 32, 48 or 96 bits, or one value of 8, 16 or 32 bits for each frame
        SCALE_FORMAT_KEY32 = 1 << 25,
        SCALE_FORMAT_KEY48 = 2 << 25,
        SCALE_FORMAT_KEY96 = 3 << 25,
        SCALE_FORMAT_MASK = 3 << 25,
        ROT_FORMAT_KEY32 = 1 << 27,
        ROT_FORMAT_KEY48 = 2 << 27,
        ROT_FORMAT_KEY96 = 3 << 27,
        ROT_FORMAT_FRAME8 = 4 << 27,
        ROT_FORMAT_FRAME16 = 5 << 27,
        ROT_FORMAT_FRAME32 = 6 << 27,
        ROT_FORMAT_MASK = 7 << 27,
        TRANS_FORMAT_KEY32 = 1 << 30,
        TRANS_FORMAT_KEY48 = 2 << 30,
        TRANS_FORMAT_KEY96 = 3 << 30,
        TRANS_FORMAT_MASK = 3 << 30,
    };

    union Value {
        s32 curveOffset;
        float constant;
    };

    s32 nameOffset;
    u32 flags;
    Value values[1]; // Only the parts that the node has
};

struct ResAnmChrInfoData {
    u16 frameCount;
    u16 nodeCount;
    AnmPolicy policy;
    u32 scalingRule;
};

struct ResAnmChrData {
    u32 signature;
    u32 size;
    u32 revision;
    s32 fileOffset;
    s32 nodesOffset;
    s32 userDataOffset;
    s32 nameOffset;
    s32 pathOffset;
    ResAnmChrInfoData info;
};

// The animations of a resource file. This one moves the nodes.
class ResAnmChr : public ResCommon<ResAnmChrData> {
public:
    explicit ResAnmChr(void* data = NULL) : ResCommon<ResAnmChrData>(data) {}

    bool CheckRevision() const { return ref().revision == 5; }

    const ResAnmChrNodeData* GetNodeAnm(int index) const {
        return static_cast<const ResAnmChrNodeData*>(GetObject<ResDic>(ref().nodesOffset)[index]);
    }
    u32 GetNodeCount() const { return GetObject<ResDic>(ref().nodesOffset).GetNumData(); }
    ResName GetNodeName(int index) const {
        const ResAnmChrNodeData* node = GetNodeAnm(index);
        return ResName(reinterpret_cast<const u8*>(node) + (node->nameOffset - 4));
    }
    void GetAnmResult(ChrAnmResult* result, u32 index, float frame) const;
    const ResAnmChrNodeData* GetNodeAnm(u32 index) const {
        return static_cast<const ResAnmChrNodeData*>(GetObject<ResDic>(ref().nodesOffset)[index]);
    }
    s32 GetNodeAnmIndex(const ResName name) const { return GetObject<ResDic>(ref().nodesOffset).GetIndex(name); }
    int GetNumNode() const { return ref().info.nodeCount; }
    int GetNumFrame() const { return ref().info.frameCount; }
    AnmPolicy GetAnmPolicy() const { return ref().info.policy; }
};

struct ResAnmVisNodeData {
    enum {
        FLAG_VISIBLE = 1 << 0,
        FLAG_CONSTANT = 1 << 1,
    };

    s32 nameOffset;
    u32 flags;
    ResBoolAnmFramesData visibility;
};

struct ResAnmVisData {
    char kind[4];
    u32 size;
    u32 revision;
    s32 fileOffset;
    s32 nodesOffset;
    s32 userDataOffset;
    s32 nameOffset;
    s32 pathOffset;
    u16 frameCount;
    u16 nodeCount;
    AnmPolicy policy;
};

// Shows and hides the nodes
class ResAnmVis : public ResCommon<ResAnmVisData> {
public:
    explicit ResAnmVis(void* data = NULL) : ResCommon<ResAnmVisData>(data) {}

    bool CheckRevision() const { return ref().revision == 4; }
    bool GetAnmResult(u32 index, float frame) const;

    const ResAnmVisNodeData* GetNodeAnm(int index) const {
        return static_cast<ResAnmVisNodeData*>(GetObject<ResDic>(ref().nodesOffset)[index]);
    }
    const ResAnmVisNodeData* GetNodeAnm(u32 index) const {
        return static_cast<ResAnmVisNodeData*>(GetObject<ResDic>(ref().nodesOffset)[index]);
    }
    int GetNumFrame() const { return ref().frameCount; }
    AnmPolicy GetAnmPolicy() const { return ref().policy; }
    int GetNumNode() const { return ref().nodeCount; }
};

struct ClrAnmResult;

struct ResAnmClrColorData {
    u32 mask;
    ResColorAnmData color;
};

struct ResAnmClrMatData {
    enum {
        // For each color
        FLAG_EXISTS = 1 << 0,
        FLAG_CONSTANT = 1 << 1,
        FLAG_COUNT = 2,
    };

    s32 nameOffset;
    u32 flags;
    ResAnmClrColorData colors[1]; // Only the ones that exist
};

struct ResAnmClrData {
    char kind[4];
    u32 size;
    u32 revision;
    s32 fileOffset;
    s32 materialsOffset;
    s32 userDataOffset;
    s32 nameOffset;
    s32 pathOffset;
    u16 frameCount;
    u16 materialCount;
    AnmPolicy policy;
};

// Changes the colors of the materials
class ResAnmClr : public ResCommon<ResAnmClrData> {
public:
    explicit ResAnmClr(void* data = NULL) : ResCommon<ResAnmClrData>(data) {}

    bool CheckRevision() const { return ref().revision == 4; }
    void GetAnmResult(ClrAnmResult* result, u32 index, float frame) const;

    const ResAnmClrMatData* GetMatAnm(int index) const {
        return static_cast<ResAnmClrMatData*>(GetObject<ResDic>(ref().materialsOffset)[index]);
    }
    const ResAnmClrMatData* GetMatAnm(u32 index) const {
        return static_cast<ResAnmClrMatData*>(GetObject<ResDic>(ref().materialsOffset)[index]);
    }
    int GetNumFrame() const { return ref().frameCount; }
    AnmPolicy GetAnmPolicy() const { return ref().policy; }
    int GetNumMaterial() const { return ref().materialCount; }
};

struct TexPatAnmResult;

struct ResAnmTexPatFrameData {
    float frame;
    u16 texture;
    u16 palette;
};

struct ResAnmTexPatFramesData {
    u16 count;
    float inverseRange;
    ResAnmTexPatFrameData frames[1];
};

struct ResAnmTexPatMatData {
    enum {
        // For each texture
        FLAG_EXISTS = 1 << 0,
        FLAG_CONSTANT = 1 << 1,
        FLAG_TEXTURE = 1 << 2,
        FLAG_PALETTE = 1 << 3,
        FLAG_COUNT = 4,
    };

    union Animation {
        s32 offset;
        struct {
            u16 texture;
            u16 palette;
        } constant;
    };

    s32 nameOffset;
    u32 flags;
    Animation animations[1]; // Only the ones that exist
};

struct ResAnmTexPatData {
    char kind[4];
    u32 size;
    u32 revision;
    s32 fileOffset;
    s32 materialsOffset;
    s32 textureNamesOffset;
    s32 paletteNamesOffset;
    s32 texturesOffset;
    s32 palettesOffset;
    s32 userDataOffset;
    s32 nameOffset;
    s32 pathOffset;
    u16 frameCount;
    u16 materialCount;
    u16 textureCount;
    u16 paletteCount;
    AnmPolicy policy;
};

// Changes the textures of the materials
class ResAnmTexPat : public ResCommon<ResAnmTexPatData> {
public:
    explicit ResAnmTexPat(void* data = NULL) : ResCommon<ResAnmTexPatData>(data) {}

    bool CheckRevision() const { return ref().revision == 4; }
    bool Bind(const ResFile file);
    void Release();
    ResFile GetParent() const;
    void GetAnmResult(TexPatAnmResult* result, u32 index, float frame) const;

    const ResAnmTexPatMatData* GetMatAnm(int index) const {
        return static_cast<ResAnmTexPatMatData*>(GetObject<ResDic>(ref().materialsOffset)[index]);
    }
    const ResAnmTexPatMatData* GetMatAnm(u32 index) const {
        return static_cast<ResAnmTexPatMatData*>(GetObject<ResDic>(ref().materialsOffset)[index]);
    }
    int GetNumFrame() const { return ref().frameCount; }
    AnmPolicy GetAnmPolicy() const { return ref().policy; }
    int GetNumMaterial() const { return ref().materialCount; }
};

struct TexSrtTypedef {
    // The program that made the model
    enum TexMatrixMode {
        TEXMATRIXMODE_MAYA,
        TEXMATRIXMODE_XSI,
        TEXMATRIXMODE_3DSMAX,
    };
};

struct TexSrtAnmResult;

struct ResAnmTexSrtTexData {
    enum {
        FLAG_EXISTS = 1 << 0,
        FLAG_SCALE_ONE = 1 << 1,
        FLAG_ROTATION_ZERO = 1 << 2,
        FLAG_TRANSLATION_ZERO = 1 << 3,
        FLAG_SCALE_UNIFORM = 1 << 4,
        // The parts that do not change
        FLAG_CONSTANT_SCALE_S = 1 << 5,
        FLAG_CONSTANT_SCALE_T = 1 << 6,
        FLAG_CONSTANT_ROTATION = 1 << 7,
        FLAG_CONSTANT_TRANSLATION_S = 1 << 8,
        FLAG_CONSTANT_TRANSLATION_T = 1 << 9,
    };

    u32 flags;
    ResAnmData values[1]; // Only the ones that are needed
};

struct ResAnmTexSrtMatData {
    s32 nameOffset;
    u32 flags;         // One bit for each matrix
    u32 indirectFlags; // The same for the indirect ones
    s32 textureOffsets[1];
};

struct ResAnmTexSrtData {
    char kind[4];
    u32 size;
    u32 revision;
    s32 fileOffset;
    s32 materialsOffset;
    s32 userDataOffset;
    s32 nameOffset;
    s32 pathOffset;
    u16 frameCount;
    u16 materialCount;
    TexSrtTypedef::TexMatrixMode matrixMode;
    AnmPolicy policy;
};

// Moves the textures
class ResAnmTexSrt : public ResCommon<ResAnmTexSrtData> {
public:
    explicit ResAnmTexSrt(void* data = NULL) : ResCommon<ResAnmTexSrtData>(data) {}

    bool CheckRevision() const { return ref().revision == 5; }
    void GetAnmResult(TexSrtAnmResult* result, u32 index, float frame) const;

    const ResAnmTexSrtMatData* GetMatAnm(int index) const {
        return static_cast<ResAnmTexSrtMatData*>(GetObject<ResDic>(ref().materialsOffset)[index]);
    }
    const ResAnmTexSrtMatData* GetMatAnm(u32 index) const {
        return static_cast<ResAnmTexSrtMatData*>(GetObject<ResDic>(ref().materialsOffset)[index]);
    }
    int GetNumFrame() const { return ref().frameCount; }
    AnmPolicy GetAnmPolicy() const { return ref().policy; }
    int GetNumMaterial() const { return ref().materialCount; }
};

struct ShpAnmResult;
struct ShpAnmVtxSet;

struct ResAnmShpShapeData {
    u32 flags;
    s32 nameOffset;
    u16 baseVertices;
    u16 count;
    u32 constantFlags; // One bit for each shape
    s32 verticesOffset;
    ResAnmData weights[1];
};

struct ResAnmShpData {
    char kind[4];
    u32 size;
    u32 revision;
    s32 fileOffset;
    s32 shapesOffset;
    s32 vertexNamesOffset;
    s32 userDataOffset;
    s32 nameOffset;
    s32 pathOffset;
    u16 frameCount;
    u16 vertexNameCount;
    AnmPolicy policy;
};

// Changes the shapes
class ResAnmShp : public ResCommon<ResAnmShpData> {
public:
    explicit ResAnmShp(void* data = NULL) : ResCommon<ResAnmShpData>(data) {}

    bool CheckRevision() const { return ref().revision == 4; }
    void GetAnmResult(ShpAnmResult* result, u32 index, float frame, const ShpAnmVtxSet* vertices) const;

    const ResAnmShpShapeData* GetShapeAnm(int index) const {
        return static_cast<ResAnmShpShapeData*>(GetObject<ResDic>(ref().shapesOffset)[index]);
    }
    const ResAnmShpShapeData* GetShapeAnm(u32 index) const {
        return static_cast<ResAnmShpShapeData*>(GetObject<ResDic>(ref().shapesOffset)[index]);
    }
    int GetNumFrame() const { return ref().frameCount; }
    AnmPolicy GetAnmPolicy() const { return ref().policy; }
    u32 GetShapeAnmNumEntries() const { return GetObject<ResDic>(ref().shapesOffset).GetNumData(); }
    const s32* GetVtxNameArray() const { return GetPointer<s32>(ref().vertexNamesOffset); }
    int GetNumVtxNames() const { return ref().vertexNameCount; }
};

struct ResAnmCameraDataTypedef {
    enum CameraType {
        CAMERATYPE_ROTATE,
        CAMERATYPE_AIM,
    };
};

// A camera at a point of an animation
struct CameraAnmResult : ResAnmCameraDataTypedef {
    enum {
        FLAG_CAMERA_TYPE_MASK = 1 << 0,
        FLAG_ANM_EXISTS = 1 << 1,
    };

    u32 flags;
    GXProjectionType projection;
    math::VEC3 position;
    float aspect;
    float near;
    float far;
    union {
        struct {
            math::_VEC3 rotation;
        } rotate;
        struct {
            math::_VEC3 target;
            float twist;
        } aim;
    };
    union {
        float fovY;   // GX_PERSPECTIVE
        float height; // GX_ORTHOGRAPHIC
    };
};

struct ResAnmCameraData : ResAnmCameraDataTypedef {
    enum {
        FLAG_TYPE_MASK = 1 << 0,
        FLAG_EXISTS = 1 << 1,
        // The parts that do not change
        FLAG_CONSTANT_POSITION_X = 1 << 17,
        FLAG_CONSTANT_POSITION_Y = 1 << 18,
        FLAG_CONSTANT_POSITION_Z = 1 << 19,
        FLAG_CONSTANT_ASPECT = 1 << 20,
        FLAG_CONSTANT_NEAR = 1 << 21,
        FLAG_CONSTANT_FAR = 1 << 22,
        FLAG_CONSTANT_FOV_Y = 1 << 23,
        FLAG_CONSTANT_HEIGHT = 1 << 24,
        FLAG_CONSTANT_TARGET_X = 1 << 25,
        FLAG_CONSTANT_TARGET_Y = 1 << 26,
        FLAG_CONSTANT_TARGET_Z = 1 << 27,
        FLAG_CONSTANT_TWIST = 1 << 28,
        FLAG_CONSTANT_ROTATION_X = 1 << 29,
        FLAG_CONSTANT_ROTATION_Y = 1 << 30,
        FLAG_CONSTANT_ROTATION_Z = 1 << 31,
    };

    u32 size;
    s32 sceneOffset;
    s32 nameOffset;
    u32 id;
    u32 refNumber;
    GXProjectionType projection;
    u32 flags;
    s32 userDataOffset;
    ResAnmData positionX;
    ResAnmData positionY;
    ResAnmData positionZ;
    ResAnmData aspect;
    ResAnmData near;
    ResAnmData far;
    ResAnmData rotationX;
    ResAnmData rotationY;
    ResAnmData rotationZ;
    ResAnmData targetX;
    ResAnmData targetY;
    ResAnmData targetZ;
    ResAnmData twist;
    ResAnmData fovY;
    ResAnmData height;
};

class ResAnmCamera : public ResCommon<ResAnmCameraData>, public ResAnmCameraDataTypedef {
public:
    explicit ResAnmCamera(void* data = NULL) : ResCommon<ResAnmCameraData>(data) {}

    void GetAnmResult(CameraAnmResult* result, float frame) const;
    u32 GetID() const { return ref().id; }
};

class ResLightSet;
class ResAnmAmbLight;
class ResAnmLight;
class ResAnmFog;

struct ResAnmScnData {
    u32 signature;
    u32 size;
    u32 revision;
    s32 fileOffset;
    s32 partsOffset;
    s32 lightSetsOffset;
    s32 ambientLightsOffset;
    s32 lightsOffset;
    s32 fogsOffset;
    s32 camerasOffset;
    s32 userDataOffset;
    s32 nameOffset;
    s32 pathOffset;
    u16 frameCount;
    u16 specularLightCount;
    AnmPolicy policy;
    u16 lightSetCount;
    u16 ambientLightCount;
    u16 lightCount;
    u16 fogCount;
    u16 cameraCount;
};

// Changes the lights, the fog and the cameras of a scene
class ResAnmScn : public ResCommon<ResAnmScnData> {
public:
    explicit ResAnmScn(void* data = NULL) : ResCommon<ResAnmScnData>(data) {}

    bool CheckRevision() const { return ref().revision == 5; }

    bool Bind(const ResAnmScn scene);
    bool Bind() { return Bind(*this); }
    bool HasResLightSet() const;
    bool HasResAnmAmbLight() const;
    bool HasResAnmLight() const;
    bool HasResAnmFog() const;
    bool HasResAnmCamera() const;

    ResLightSet GetResLightSet(int index) const;
    ResLightSet GetResLightSet(u32 index) const;
    ResLightSet GetResLightSetByRefNumber(u32 refNumber) const;
    u32 GetResLightSetNumEntries() const;
    ResAnmAmbLight GetResAnmAmbLight(const ResName name) const;
    ResAnmAmbLight GetResAnmAmbLight(int index) const;
    ResAnmAmbLight GetResAnmAmbLight(u32 index) const;
    ResAnmAmbLight GetResAnmAmbLightByRefNumber(u32 refNumber) const;
    u32 GetResAnmAmbLightNumEntries() const;
    ResAnmLight GetResAnmLight(const ResName name) const;
    ResAnmLight GetResAnmLight(int index) const;
    ResAnmLight GetResAnmLight(u32 index) const;
    ResAnmLight GetResAnmLightByRefNumber(u32 refNumber) const;
    u32 GetResAnmLightNumEntries() const;
    ResAnmFog GetResAnmFog(const ResName name) const;
    ResAnmFog GetResAnmFog(int index) const;
    ResAnmFog GetResAnmFog(u32 index) const;
    ResAnmFog GetResAnmFogByRefNumber(u32 refNumber) const;
    u32 GetResAnmFogNumEntries() const;
    ResAnmCamera GetResAnmCamera(const ResName name) const;
    ResAnmCamera GetResAnmCamera(int index) const;
    ResAnmCamera GetResAnmCamera(u32 index) const;
    ResAnmCamera GetResAnmCameraByRefNumber(u32 refNumber) const;
    u32 GetResAnmCameraNumEntries() const;

    int GetNumFrame() const { return ref().frameCount; }
    AnmPolicy GetAnmPolicy() const { return ref().policy; }
    u32 GetNumLightSet() const { return ref().lightSetCount; }
};

struct ResBlockHeaderData {
    char kind[4];
    u32 size;
};

struct ResTexData {
    enum Flags {
        FLAG_PALETTE = 1 << 0,
    };

    ResBlockHeaderData header;
    u32 revision;
    s32 fileOffset;
    s32 imageOffset;
    s32 nameOffset;
    u32 flags;
    u16 width;
    u16 height;
    union {
        GXTexFmt format;
        GXCITexFmt paletteFormat;
    };
    u32 levelCount;
    float minLod;
    float maxLod;
    s32 pathOffset;
    s32 userDataOffset;
};

class ResTex : public ResCommon<ResTexData> {
public:
    explicit ResTex(void* data = NULL) : ResCommon<ResTexData>(data) {}

    bool CheckRevision() const;
    void Init();

    u16 GetWidth() const { return ref().width; }
    u16 GetHeight() const { return ref().height; }
    const void* GetTexData() const { return GetPointer<void>(ref().imageOffset); }
    bool HasPalette() const { return ref().flags & ResTexData::FLAG_PALETTE; }
    // The arguments of GXInitTexObjCI and GXInitTexObjLOD
    bool GetTexObjCIParam(void** image, u16* width, u16* height, GXCITexFmt* format, float* minLod, float* maxLod,
                          GXBool* mipmap) const;

    // The arguments of GXInitTexObj and GXInitTexObjLOD
    bool GetTexObjParam(void** image, u16* width, u16* height, GXTexFmt* format, float* minLod, float* maxLod,
                        GXBool* mipmap) const;
};

struct ResPlttData {
    ResBlockHeaderData header;
    u32 revision;
    s32 fileOffset;
    s32 colorsOffset;
    s32 nameOffset;
    GXTlutFmt format;
    u16 colorCount;
};

// The colors of a texture with a palette
class ResPltt : public ResCommon<ResPlttData> {
public:
    explicit ResPltt(void* data = NULL) : ResCommon<ResPlttData>(data) {}

    bool CheckRevision() const;
    void DCStore(bool isSync);
    void Init() { DCStore(false); }

    u16* GetPlttData() {
        ResPlttData& data = ref();
        return data.colorsOffset != 0 ? reinterpret_cast<u16*>(reinterpret_cast<u8*>(&data) + data.colorsOffset)
                                      : NULL;
    }
    const u16* GetPlttData() const {
        const ResPlttData& data = ref();
        return data.colorsOffset != 0
                   ? reinterpret_cast<const u16*>(reinterpret_cast<const u8*>(&data) + data.colorsOffset)
                   : NULL;
    }
    GXTlutFmt GetFmt() const { return ref().format; }
    u32 GetNumEntries() const { return ref().colorCount; }
};

struct ResTexPlttInfoData {
    s32 textureNameOffset;
    s32 paletteNameOffset;
    void* texture;
    void* palette;
    GXTexMapID map;
    GXTlut tlut;
    GXTexWrapMode wrapS;
    GXTexWrapMode wrapT;
    GXTexFilter minFilter;
    GXTexFilter magFilter;
    float lodBias;
    GXAnisotropy anisotropy;
    bool clampsBias;
    bool hasEdgeLod;
};

class ResTexObj;
class ResTlutObj;

// How a material uses a texture
class ResTexPlttInfo : public ResCommon<ResTexPlttInfoData> {
public:
    explicit ResTexPlttInfo(void* data) : ResCommon<ResTexPlttInfoData>(data) {}

    bool Bind(const ResFile file, ResTexObj textures, ResTlutObj palettes);
    void Release(ResTexObj textures, ResTlutObj palettes);

    bool HasPalette() const { return ref().paletteNameOffset != 0; }
    // The offsets are the ones of the texts, after the lengths
    ResName GetTexResName() const {
        const ResTexPlttInfoData& data = ref();
        if (data.textureNameOffset != 0) {
            return ResName(reinterpret_cast<const char*>(&data) + data.textureNameOffset - sizeof(u32));
        }
        return ResName(NULL);
    }
    ResName GetPlttResName() const {
        const ResTexPlttInfoData& data = ref();
        if (data.paletteNameOffset != 0) {
            return ResName(reinterpret_cast<const char*>(&data) + data.paletteNameOffset - sizeof(u32));
        }
        return ResName(NULL);
    }

private:
    void BindTex_(const ResTex texture, ResTexObj textures);
    void BindPltt_(const ResPltt palette, ResTlutObj palettes);
};

struct ResTexObjData {
    u32 usedMaps;
    GXTexObj textures[8];
};

class ResTexObj : public ResCommon<ResTexObjData> {
public:
    explicit ResTexObj(void* data = NULL) : ResCommon<ResTexObjData>(data) {}

    ResTexObj CopyTo(void* target) const;
    const GXTexObj* GetTexObj(GXTexMapID map) const;
    GXTexObj* GetTexObj(GXTexMapID map);
    bool IsValidTexObj(GXTexMapID map) const;
    void Validate(GXTexMapID map);
    void Invalidate(GXTexMapID map);
    void EndEdit() {}
};

struct ResTlutObjData {
    u32 usedTluts;
    GXTlutObj palettes[8];
};

class ResTlutObj : public ResCommon<ResTlutObjData> {
public:
    explicit ResTlutObj(void* data = NULL) : ResCommon<ResTlutObjData>(data) {}

    ResTlutObj CopyTo(void* target) const;
    const GXTlutObj* GetTlut(GXTlut tlut) const;
    GXTlutObj* GetTlut(GXTlut tlut);
    bool IsValidTlut(GXTlut tlut) const;
    void Validate(GXTlut tlut);
    void Invalidate(GXTlut tlut);
    void EndEdit() {}
};

struct TexSrt : TexSrtTypedef {
    enum Flags {
        FLAG_EXISTS = 1 << 0,
        FLAG_SCALE_ONE = 1 << 1,
        FLAG_ROTATION_ZERO = 1 << 2,
        FLAG_TRANSLATION_ZERO = 1 << 3,
        FLAG_COUNT = 4,

        FLAGS_IDENTITY = FLAG_EXISTS | FLAG_SCALE_ONE | FLAG_ROTATION_ZERO | FLAG_TRANSLATION_ZERO,
    };

    float scaleS;
    float scaleT;
    float rotation;
    float translationS;
    float translationT;
};

struct TexMtxEffect {
    enum {
        FLAG_IDENTITY = 1 << 0,
    };

    s8 camera;
    s8 light;
    u8 mapMode;
    u8 flags;
    math::_MTX34 transform;
};

struct ResTexSrtData {
    enum {
        TEXTURE_COUNT = 8,
    };

    u32 flags; // The ones of each TexSrt
    TexSrtTypedef::TexMatrixMode matrixMode;
    TexSrt transforms[TEXTURE_COUNT];
    TexMtxEffect effects[TEXTURE_COUNT];
};

struct ResGenModeData {
    u8 texGenCount;
    u8 channelCount;
    u8 tevStageCount;
    u8 indirectStageCount;
    GXCullMode cullMode;
};

class ResGenMode : public ResCommon<ResGenModeData> {
public:
    explicit ResGenMode(void* data = NULL) : ResCommon<ResGenModeData>(data) {}

    ResGenMode CopyTo(void* target) const;
    void GXSetNumTexGens(u8 count);
    void GXSetNumTevStages(u8 count);
    u8 GXGetNumTexGens() const { return IsValid() ? data_->texGenCount : 0; }
    u8 GXGetNumChans() const { return IsValid() ? data_->channelCount : 0; }
    u8 GXGetNumTevStages() const { return IsValid() ? data_->tevStageCount : 0; }
    u8 GXGetNumIndStages() const { return IsValid() ? data_->indirectStageCount : 0; }
    GXCullMode GXGetCullMode() const { return IsValid() ? data_->cullMode : GX_CULL_ALL; }
    void EndEdit() {}
};

struct ResMatMiscData {
    // How the matrix of an indirect texture is made
    enum IndirectMethod {
        INDIRECT_WARP,
        INDIRECT_NORMAL_MAP,
        INDIRECT_NORMAL_MAP_SPECULAR,
        INDIRECT_FUR,
        INDIRECT_RESERVED_0,
        INDIRECT_RESERVED_1,
        INDIRECT_USER_0,
        INDIRECT_USER_1,
        INDIRECT_METHOD_COUNT,
    };

    GXBool isDepthFirst; // The depth is compared before the texture
    s8 lightSet;
    s8 fog;
    u8 padding;
    u8 indirectMethods[4];
    s8 normalMapLights[4];
};

class ResMatMisc : public ResCommon<ResMatMiscData> {
public:
    explicit ResMatMisc(void* data = NULL) : ResCommon<ResMatMiscData>(data) {}

    ResMatMisc CopyTo(void* target) const;
    GXBool GXGetZCompLoc() const;
    int GetLightSetIdx() const;
    int GetFogIdx() const;
    void GetIndirectTexMtxCalcMethod(GXIndTexMtxID id, ResMatMiscData::IndirectMethod* method, s8* light);
    void EndEdit() {}
};

// The sizes of the commands of the graphics processor that the materials keep
enum {
    RES_BP_COMMAND_SIZE = 5,
    RES_XF_COMMAND_SIZE = 9,
};

struct ResIndMtxAndScaleDL {
    u8 scales[2][RES_BP_COMMAND_SIZE];
    u8 matrix0[3][RES_BP_COMMAND_SIZE];
    u8 padding[7];
    u8 matrix1[3][RES_BP_COMMAND_SIZE];
    u8 matrix2[3][RES_BP_COMMAND_SIZE];
    u8 paddingToo[2];
};

class ResMatIndMtxAndScale : public ResCommon<ResIndMtxAndScaleDL> {
public:
    explicit ResMatIndMtxAndScale(void* data = NULL) : ResCommon<ResIndMtxAndScaleDL>(data) {}

    ResMatIndMtxAndScale CopyTo(void* target) const;
    void CallDisplayList(u8 stageCount, bool isSync) const;
    bool GXGetIndTexMtx(GXIndTexMtxID id, math::MTX34* matrix) const;
    bool GXGetIndTexMtx(GXIndTexMtxID id, math::MTX34* matrix, s8* exponent) const;
    void GXSetIndTexMtx(GXIndTexMtxID id, const math::MTX34& matrix, s8 exponent);
    void DCStore(bool isSync);
    void EndEdit() { DCStore(false); }
};

struct ResChanData {
    // Which parts the material has
    enum {
        FLAG_MATERIAL_COLOR = 1 << 0,
        FLAG_MATERIAL_ALPHA = 1 << 1,
        FLAG_AMBIENT_COLOR = 1 << 2,
        FLAG_AMBIENT_ALPHA = 1 << 3,
        FLAG_CONTROL_COLOR = 1 << 4,
        FLAG_CONTROL_ALPHA = 1 << 5,
    };

    struct Channel {
        u32 flags;
        GXColor materialColor;
        GXColor ambientColor;
        u32 colorControl;
        u32 alphaControl;
    };

    Channel channels[2];
};

// How the light changes the colors of a material
class ResMatChan : public ResCommon<ResChanData> {
public:
    explicit ResMatChan(void* data = NULL) : ResCommon<ResChanData>(data) {}

    ResMatChan CopyTo(void* target) const;
    bool GXGetChanMatColor(GXChannelID id, GXColor* color) const;
    bool GXGetChanCtrl(GXChannelID id, GXBool* isEnabled, GXColorSrc* ambientSource, GXColorSrc* materialSource,
                       GXLightID* lights, GXDiffuseFn* diffuse, GXAttnFn* attenuation) const;
    void EndEdit() {}
};

struct ResTevColorDL {
    u8 colors[3][4][RES_BP_COMMAND_SIZE];
    u8 padding[4];
    u8 constants[4][2][RES_BP_COMMAND_SIZE];
    u8 paddingToo[24];
};

class ResMatTevColor : public ResCommon<ResTevColorDL> {
public:
    explicit ResMatTevColor(void* data = NULL) : ResCommon<ResTevColorDL>(data) {}

    ResMatTevColor CopyTo(void* target) const;
    void CallDisplayList(bool isSync) const;
    bool GXGetTevColor(GXTevRegID id, GXColor* color) const;
    void GXSetTevColor(GXTevRegID id, GXColor color);
    bool GXGetTevKColor(GXTevKColorID id, GXColor* color) const;
    void GXSetTevKColor(GXTevKColorID id, GXColor color);
    void DCStore(bool sync);
    void EndEdit() { DCStore(false); }
};

struct ResTexCoordGenDL {
    u8 generators[8][2][RES_XF_COMMAND_SIZE];
    u8 padding[16];
};

class ResMatTexCoordGen : public ResCommon<ResTexCoordGenDL> {
public:
    explicit ResMatTexCoordGen(void* data = NULL) : ResCommon<ResTexCoordGenDL>(data) {}

    ResMatTexCoordGen CopyTo(void* target) const;
    void CallDisplayList(u8 count, bool isSync) const;
    void GXSetTexCoordGen2(GXTexCoordID id, GXTexGenType type, GXTexGenSrc source, GXBool isNormalized,
                           u32 postMatrix);
    void DCStore(bool sync);
    void EndEdit() { DCStore(false); }
};

// The commands of the stages that mix the colors, where a part has two stages
struct ResTevCommonDL {
    u8 swapTables[4][4][RES_BP_COMMAND_SIZE];
    u8 indirectOrder[RES_BP_COMMAND_SIZE];
    u8 padding[11];
};

struct ResTevVariableDL {
    u8 constantColors[2][RES_BP_COMMAND_SIZE];
    u8 order[RES_BP_COMMAND_SIZE];
    u8 colorCombiners[2][RES_BP_COMMAND_SIZE];
    u8 alphaCombiners[2][RES_BP_COMMAND_SIZE];
    u8 indirects[2][RES_BP_COMMAND_SIZE];
    u8 padding[3];
};

struct ResTevDL {
    ResTevCommonDL common;
    ResTevVariableDL stages[8];
};

struct ResTevData {
    u32 size;
    s32 modelOffset;
    u32 id;
    u8 stageCount;
    u8 unused[3];
    u8 maps[8]; // By texture coordinate
    u8 unusedToo[8]; // The game keeps values in the last two
    ResTevDL list;
};

class ResTev : public ResCommon<ResTevData> {
public:
    explicit ResTev(void* data = NULL) : ResCommon<ResTevData>(data) {}

    ResTev CopyTo(void* target);
    void CallDisplayList(bool isSync) const;
    bool GXGetTevOrder(GXTevStageID stage, GXTexCoordID* coordinate, GXTexMapID* map, GXChannelID* channel) const;
    u8 GetNumTevStages() const { return ref().stageCount; }
    void SetNumTevStages(u8 count);
    void GXSetTevKColorSel(GXTevStageID stage, GXTevKColorSel color);
    void GXSetTevOrder(GXTevStageID stage, GXTexCoordID coordinate, GXTexMapID map, GXChannelID channel);
    void GXSetTevColorIn(GXTevStageID stage, GXTevColorArg a, GXTevColorArg b, GXTevColorArg c, GXTevColorArg d);
    void GXSetTevColorOp(GXTevStageID stage, GXTevOp op, GXTevBias bias, GXTevScale scale, GXBool clamp,
                         GXTevRegID result);
    void GXSetTevSwapMode(GXTevStageID stage, GXTevSwapSel rasterTable, GXTevSwapSel textureTable);
    void GXSetTevAlphaIn(GXTevStageID stage, GXTevAlphaArg a, GXTevAlphaArg b, GXTevAlphaArg c, GXTevAlphaArg d);
    void GXSetTevAlphaOp(GXTevStageID stage, GXTevOp op, GXTevBias bias, GXTevScale scale, GXBool clamp,
                         GXTevRegID result);
    void DCStore(bool sync);
    void EndEdit() { DCStore(false); }
};

// What a material does with the pixels, as commands of the graphics processor
struct ResPixDL {
    u8 alphaCompare[RES_BP_COMMAND_SIZE];
    u8 depthMode[RES_BP_COMMAND_SIZE];
    u8 blendMode[2][RES_BP_COMMAND_SIZE];
    u8 constantAlpha[RES_BP_COMMAND_SIZE];
    u8 padding[7];
};

class ResMatPix : public ResCommon<ResPixDL> {
public:
    explicit ResMatPix(void* data = NULL) : ResCommon<ResPixDL>(data) {}

    ResMatPix CopyTo(void* target) const;
    void CallDisplayList(bool isSync) const;
    void GXSetDstAlpha(GXBool isEnabled, u8 alpha);
    void DCStore(bool isSync);
    void EndEdit() { DCStore(false); }
};

class ResTexSrt : public ResCommon<ResTexSrtData> {
public:
    explicit ResTexSrt(void* data = NULL) : ResCommon<ResTexSrtData>(data) {}

    ResTexSrt CopyTo(void* target) const;
    bool SetEffectMtx(u32 index, const math::MTX34* mtx);
    bool SetMapMode(u32 index, u32 mode, int camera, int light);

    TexSrt::Flags GetTexSrtFlag(u32 index) const {
        return static_cast<TexSrt::Flags>((ref().flags >> index * TexSrt::FLAG_COUNT) & TexSrt::FLAGS_IDENTITY);
    }
    bool IsExist(u32 index) const {
        if (IsValid()) {
            return ptr()->flags & (1 << index * TexSrt::FLAG_COUNT);
        } else {
            return false;
        }
    }
    bool IsIdentity(u32 index) const {
        return ((ref().flags >> index * TexSrt::FLAG_COUNT) & TexSrt::FLAGS_IDENTITY) == TexSrt::FLAGS_IDENTITY &&
               (ref().effects[index].flags & TexMtxEffect::FLAG_IDENTITY);
    }
    TexSrtTypedef::TexMatrixMode GetTexMtxMode() const { return ref().matrixMode; }
    void EndEdit() {}
};

struct ResMatFurData {
    enum LayerInterval {
        INTERVAL_UNIFORM,
        INTERVAL_TIP,
    };

    float length;
    u32 layerCount;
    LayerInterval interval;
    float alphaCurve;
    float specularCurve;
};

// The fur of a material, drawn in layers
class ResMatFur : public ResCommon<ResMatFurData> {
public:
    explicit ResMatFur(void* data = NULL) : ResCommon<ResMatFurData>(data) {}

    float GetLyrRate(u32 layer) const;
};

// The display lists of a material
struct ResMatDLData {
    ResPixDL pixels;
    ResTevColorDL colors;
    ResIndMtxAndScaleDL indirectMatrices;
    ResTexCoordGenDL coordinates;
};

struct ResMatData {
    u32 size;
    s32 modelOffset;
    s32 nameOffset;
    u32 id;
    u32 flags;
    ResGenModeData generationMode;
    ResMatMiscData misc;
    s32 tevOffset;
    u32 textureCount;
    s32 texturesOffset;
    s32 furOffset;
    s32 userDataOffset;
    s32 listsOffset;
    ResTexObjData textures;
    ResTlutObjData palettes;
    ResTexSrtData textureMatrices;
    ResChanData channels;
};

class ResMat : public ResCommon<ResMatData> {
public:
    explicit ResMat(void* data = NULL) : ResCommon<ResMatData>(data) {}

    void Init();
    bool Bind(const ResFile file);
    void Release();

    ResMdl GetParent();
    ResTev GetResTev();
    ResMatFur GetResMatFur();
    u32 GetID() const { return ref().id; }
    const char* GetName() const { return ResCommon<ResMatData>::FromOffset<char>(ref().nameOffset); }
    ResUserData GetResUserData();
    u32 GetNumResTexPlttInfo() const { return ref().textureCount; }
    ResTexPlttInfo GetResTexPlttInfo(u32 index) {
        ResTexPlttInfoData* textures = FromOffset<ResTexPlttInfoData>(ref().texturesOffset);
        return ResTexPlttInfo(&textures[index]);
    }

    ResMatDLData* GetResMatDLData() { return FromOffset<ResMatDLData>(ref().listsOffset); }

    ResGenMode GetResGenMode() { return ResGenMode(&ref().generationMode); }
    ResMatMisc GetResMatMisc() { return ResMatMisc(&ref().misc); }
    ResMatPix GetResMatPix() { return ResMatPix(&GetResMatDLData()->pixels); }
    ResMatTevColor GetResMatTevColor() { return ResMatTevColor(&GetResMatDLData()->colors); }
    ResMatIndMtxAndScale GetResMatIndMtxAndScale() {
        return ResMatIndMtxAndScale(&GetResMatDLData()->indirectMatrices);
    }
    ResMatTexCoordGen GetResMatTexCoordGen() { return ResMatTexCoordGen(&GetResMatDLData()->coordinates); }
    ResTlutObj GetResTlutObj() { return ResTlutObj(&ref().palettes); }
    ResTexObj GetResTexObj() { return ResTexObj(&ref().textures); }
    ResTexSrt GetResTexSrt() { return ResTexSrt(&ref().textureMatrices); }
    ResMatChan GetResMatChan() { return ResMatChan(&ref().channels); }

private:
    template <typename T> T* FromOffset(s32 offset) {
        u8* data = reinterpret_cast<u8*>(data_);
        if (offset != 0) {
            return reinterpret_cast<T*>(data + offset);
        }
        return NULL;
    }
};

struct ResFileData;

// A file with models, textures and animations
class ResFile : public ResCommon<ResFileData> {
public:
    explicit ResFile(void* data = NULL) : ResCommon<ResFileData>(data) {}

    // Connects the models to the textures that they use, in this file or in another one.
    // Returns whether nothing is missing.
    bool Bind(const ResFile file);
    bool Bind() { return Bind(*this); }

    void Init();
    void Terminate();
    void Release();
    bool CheckRevision() const;

    ResMdl GetResMdl(const char* name) const;
    ResMdl GetResMdl(int index) const;
    ResMdl GetResMdl(u32 index) const;
    ResPltt GetResPltt(const char* name) const;
    ResPltt GetResPltt(const char* name, u32 length) const;
    ResPltt GetResPltt(const ResName name) const;
    ResPltt GetResPltt(int index) const;
    ResPltt GetResPltt(u32 index) const;
    ResTex GetResTex(const char* name) const;
    ResTex GetResTex(const char* name, u32 length) const;
    ResTex GetResTex(const ResName name) const;
    ResTex GetResTex(int index) const;
    ResTex GetResTex(u32 index) const;
    ResAnmChr GetResAnmChr(const char* name) const;
    ResAnmChr GetResAnmChr(int index) const;
    ResAnmChr GetResAnmChr(u32 index) const;
    ResAnmVis GetResAnmVis(const char* name) const;
    ResAnmVis GetResAnmVis(int index) const;
    ResAnmVis GetResAnmVis(u32 index) const;
    ResAnmClr GetResAnmClr(const char* name) const;
    ResAnmClr GetResAnmClr(int index) const;
    ResAnmClr GetResAnmClr(u32 index) const;
    ResAnmTexPat GetResAnmTexPat(const char* name) const;
    ResAnmTexPat GetResAnmTexPat(int index) const;
    ResAnmTexPat GetResAnmTexPat(u32 index) const;
    ResAnmTexSrt GetResAnmTexSrt(const char* name) const;
    ResAnmTexSrt GetResAnmTexSrt(int index) const;
    ResAnmTexSrt GetResAnmTexSrt(u32 index) const;
    ResAnmShp GetResAnmShp(const char* name) const;
    ResAnmShp GetResAnmShp(int index) const;
    ResAnmShp GetResAnmShp(u32 index) const;
    ResAnmScn GetResAnmScn(const char* name) const;
    ResAnmScn GetResAnmScn(int index) const;
    ResAnmScn GetResAnmScn(u32 index) const;

    u32 GetResMdlNumEntries() const;
    u32 GetResPlttNumEntries() const;
    u32 GetResTexNumEntries() const;
    u32 GetResAnmChrNumEntries() const;
    u32 GetResAnmVisNumEntries() const;
    u32 GetResAnmClrNumEntries() const;
    u32 GetResAnmTexPatNumEntries() const;
    u32 GetResAnmTexSrtNumEntries() const;
    u32 GetResAnmShpNumEntries() const;
    u32 GetResAnmScnNumEntries() const;

    bool HasResMdl() const;
    bool HasResAnmChr() const;
    bool HasResAnmVis() const;
    bool HasResAnmClr() const;
    bool HasResAnmTexPat() const;
    bool HasResAnmTexSrt() const;
    bool HasResAnmShp() const;
    bool HasResAnmScn() const;
};

// The library has its own type information, with the name of each class. The address of the name identifies the class.
class G3dObj {
public:
    template <u32 SIZE> struct ResNameDataT {
        u32 length; // With the terminator
        char text[(SIZE + 4) & ~3];
    };

    class TypeObj {
    public:
        template <u32 SIZE>
        explicit TypeObj(const ResNameDataT<SIZE>& name) : name_(reinterpret_cast<const Name*>(&name)) {}

        const char* GetTypeName() const { return name_->text; }
        bool operator==(const TypeObj& other) const { return GetTypeID() == other.GetTypeID(); }

    private:
        typedef ResNameDataT<1> Name;

        u32 GetTypeID() const { return reinterpret_cast<u32>(name_); }

        const Name* name_;
    };

    enum {
        // The ones that an object can disable, in the order of its flags
        G3DPROC_CALC_WORLD = 1,
        G3DPROC_CALC_MAT,
        G3DPROC_CALC_VTX,
        G3DPROC_CALC_VIEW,
        G3DPROC_GATHER_SCNOBJ,
        G3DPROC_DRAW_OPA,
        G3DPROC_DRAW_XLU,
        G3DPROC_UPDATEFRAME,
        G3DPROC_OPTIONAL_END,

        G3DPROC_CHILD_DETACHED = 0x10001,
        G3DPROC_ATTACH_PARENT = 0x10002,
        G3DPROC_DETACH_PARENT = 0x10003,
        G3DPROC_ZSORT = 0x10004,
    };

    G3dObj(MEMAllocator* allocator, G3dObj* parent) : parent_(parent), allocator_(allocator) {}

    virtual bool IsDerivedFrom(TypeObj type) const { return type == GetTypeObjStatic(); }
    virtual void G3dProc(u32 task, u32 param, void* info) = 0; // Receives the messages of the library
    virtual ~G3dObj();
    virtual const TypeObj GetTypeObj() const { return TypeObj(TYPE_NAME); }
    virtual const char* GetTypeName() const { return GetTypeObj().GetTypeName(); }

    static const TypeObj GetTypeObjStatic() { return TypeObj(TYPE_NAME); }

    // NULL when the object is not of the class
    template <typename T> static T* DynamicCast(G3dObj* object) {
        if (object != NULL && object->IsDerivedFrom(T::GetTypeObjStatic())) {
            return static_cast<T*>(object);
        }
        return NULL;
    }

    void SetParent(G3dObj* parent) { parent_ = parent; }

    G3dObj* GetParent() const { return parent_; }
    G3dObj* DetachFromParent(); // Returns the old parent
    void Destroy(); // Tells the parent, and then deletes the object

    static void* Alloc(MEMAllocator* allocator, u32 size) { return detail::AllocFromAllocator(allocator, size); }
    static void Dealloc(MEMAllocator* allocator, void* memory) { detail::FreeToAllocator(allocator, memory); }

    // The memory comes from Alloc and the destructor gives it back
    static void* operator new(size_t, void* memory) { return memory; }
    static void operator delete(void*) {}

private:
    G3dObj* parent_;
    MEMAllocator* allocator_;

    static const ResNameDataT<sizeof("G3dObj")> TYPE_NAME;
};

// To use at the end of each class that derives from G3dObj
#define NW4R_G3D_TYPE_DECL(Class, Base)                                                                                \
public:                                                                                                                \
    virtual const TypeObj GetTypeObj() const { return TypeObj(TYPE_NAME); }                                            \
    static const TypeObj GetTypeObjStatic() { return TypeObj(TYPE_NAME); }                                             \
    virtual const char* GetTypeName() const { return GetTypeObj().GetTypeName(); }                                     \
    virtual bool IsDerivedFrom(TypeObj type) const {                                                                   \
        return type == GetTypeObjStatic() ? true : Base::IsDerivedFrom(type);                                          \
    }                                                                                                                  \
                                                                                                                       \
private:                                                                                                               \
    static const ResNameDataT<sizeof(#Class)> TYPE_NAME

#define NW4R_G3D_TYPE_DEF(Class) const G3dObj::ResNameDataT<sizeof(#Class)> Class::TYPE_NAME = {sizeof(#Class), #Class}

class AnmObj : public G3dObj {
public:
    enum AnmFlag {
        FLAG_CACHE_OBSOLETE = 1 << 1,
        FLAG_ANM_BOUND = 1 << 2,
        FLAG_QUATERNION_BLEND = 1 << 3, // For AnmObjChrBlend
        FLAG_ACCURATE_SCALE_BLEND = 1 << 4,
    };

    AnmObj(MEMAllocator* allocator, G3dObj* parent) : G3dObj(allocator, parent), flags_(0) {}
    virtual void G3dProc(u32 task, u32 param, void* info) = 0;
    virtual ~AnmObj() {}

    virtual void SetFrame(float frame) = 0;
    virtual float GetFrame() const = 0;
    virtual void UpdateFrame() = 0;
    virtual void SetUpdateRate(float rate) = 0;
    virtual float GetUpdateRate() const = 0;
    virtual bool Bind(const ResMdl model) = 0;
    virtual void Release();

    void SetAnmFlag(AnmFlag flag, bool value);
    bool TestAnmFlag(AnmFlag flag) const;
    bool IsBound() const { return TestAnmFlag(FLAG_ANM_BOUND); }

private:
    u32 flags_;

    NW4R_G3D_TYPE_DECL(AnmObj, G3dObj);
};

typedef float (*PlayPolicyFunc)(float start, float end, float frame);

float PlayPolicy_Onetime(float start, float end, float frame);
float PlayPolicy_Loop(float start, float end, float frame);

inline PlayPolicyFunc GetAnmPlayPolicy(AnmPolicy policy) {
    static PlayPolicyFunc policies[ANM_POLICY_MAX] = {PlayPolicy_Onetime, PlayPolicy_Loop};
    return policies[policy];
}

// The point of an animation, and how it goes to the next one
class FrameCtrl {
public:
    FrameCtrl(float start, float end, PlayPolicyFunc policy)
        : frame_(0.0f), updateRate_(1.0f), startFrame_(start), endFrame_(end), playPolicy_(policy) {}

    float GetFrm() const { return frame_; }
    void SetFrm(float frame) { frame_ = playPolicy_(startFrame_, endFrame_, frame); }
    void UpdateFrm() { SetFrm(updateRate_ * smBaseUpdateRate + frame_); }
    float GetRate() const { return updateRate_; }
    void SetRate(float rate) { updateRate_ = rate; }
    void SetPlayPolicy(PlayPolicyFunc policy) { playPolicy_ = policy; }

    // How many frames all the animations advance in an update
    static void SetBaseUpdateRate(float rate) { smBaseUpdateRate = rate; }

private:
    float frame_;
    float updateRate_;
    float startFrame_;
    float endFrame_;
    PlayPolicyFunc playPolicy_;

    static float smBaseUpdateRate;
};

class AnmObjChrRes;

// An animation that moves the nodes of a model
class AnmObjChr : public AnmObj {
public:
    enum BindOption {
        BIND_ONE,
        BIND_PARTIAL,
    };

    AnmObjChr(MEMAllocator* allocator, u16* binding, int bindingCount);
    virtual void G3dProc(u32 task, u32 param, void* info) = 0;
    virtual ~AnmObjChr() {}

    virtual void SetFrame(float frame) = 0;
    virtual float GetFrame() const = 0;
    virtual void UpdateFrame() = 0;
    virtual void SetUpdateRate(float rate) = 0;
    virtual float GetUpdateRate() const = 0;
    virtual bool Bind(const ResMdl model) = 0;
    virtual void Release();

    // Returns `result` or a result kept by the animation
    virtual const ChrAnmResult* GetResult(ChrAnmResult* result, u32 index) = 0;

    virtual AnmObjChrRes* Attach(int index, AnmObjChrRes* animation);
    virtual AnmObjChrRes* Detach(int index);
    virtual void DetachAll();
    virtual void SetWeight(int index, float weight);
    virtual float GetWeight(int index) const;

    // For one node. BIND_PARTIAL includes the ones below it.
    virtual bool Bind(const ResMdl model, u32 node, BindOption option) = 0;
    virtual void Release(const ResMdl model, u32 node, BindOption option) = 0;

    bool TestExistence(u32 index) const;
    bool TestDefined(u32 index) const;

protected:
    enum {
        BINDING_ID_MASK = (1 << 14) - 1,
        BINDING_INVALID = 1 << 14,
        BINDING_UNDEFINED = 1 << 15,
    };

    int bindingCount_;
    u16* const binding_; // The part of the animation for each part of the model

    NW4R_G3D_TYPE_DECL(AnmObjChr, AnmObj);
};

// A group of animations. The binding of a part only says if some animation has it: 0 or BINDING_UNDEFINED.
class AnmObjChrNode : public AnmObjChr {
public:
    AnmObjChrNode(MEMAllocator* allocator, u16* binding, int bindingCount, AnmObjChrRes** children, int childCount);
    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual ~AnmObjChrNode();

    virtual void SetFrame(float frame);
    virtual float GetFrame() const;
    virtual void UpdateFrame();
    virtual void SetUpdateRate(float rate);
    virtual float GetUpdateRate() const;
    virtual bool Bind(const ResMdl model);
    virtual void Release();
    virtual AnmObjChrRes* Attach(int index, AnmObjChrRes* animation);
    virtual AnmObjChrRes* Detach(int index);
    virtual void DetachAll();
    virtual bool Bind(const ResMdl model, u32 node, BindOption option);
    virtual void Release(const ResMdl model, u32 node, BindOption option);

protected:
    int childCount_;
    AnmObjChrRes** children_;

    NW4R_G3D_TYPE_DECL(AnmObjChrNode, AnmObjChr);
};

// A mix of the animations. Each one has a weight.
class AnmObjChrBlend : public AnmObjChrNode {
public:
    static AnmObjChrBlend* Construct(MEMAllocator* allocator, u32* size, ResMdl model, int childCount);

    AnmObjChrBlend(MEMAllocator* allocator, u16* binding, int bindingCount, AnmObjChrRes** children, int childCount,
                   float* weights);
    virtual ~AnmObjChrBlend() {}

    virtual const ChrAnmResult* GetResult(ChrAnmResult* result, u32 index);
    virtual void SetWeight(int index, float weight);
    virtual float GetWeight(int index) const;

private:
    float* weights_;

    NW4R_G3D_TYPE_DECL(AnmObjChrBlend, AnmObjChrNode);
};

// An animation from a file
class AnmObjChrRes : public AnmObjChr, protected FrameCtrl {
public:
    // With `size`, returns how much memory the animation needs. With `cache`, keeps the result of every part.
    static AnmObjChrRes* Construct(MEMAllocator* allocator, u32* size, ResAnmChr animation, ResMdl model, bool cache);

    AnmObjChrRes(MEMAllocator* allocator, ResAnmChr animation, u16* binding, int bindingCount, ChrAnmResult* cache);
    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual ~AnmObjChrRes() {}

    virtual void SetFrame(float frame);
    virtual float GetFrame() const;
    virtual void UpdateFrame();
    virtual void SetUpdateRate(float rate);
    virtual float GetUpdateRate() const;
    virtual bool Bind(const ResMdl model);
    using AnmObjChr::Release;
    virtual const ChrAnmResult* GetResult(ChrAnmResult* result, u32 index);
    virtual bool Bind(const ResMdl model, u32 node, BindOption option);
    virtual void Release(const ResMdl model, u32 node, BindOption option);

    void UpdateCache();

    ResAnmChr GetResAnm() { return animation_; }
    void SetPlayPolicy(PlayPolicyFunc policy) { FrameCtrl::SetPlayPolicy(policy); }

private:
    ResAnmChr animation_;
    ChrAnmResult* const cache_;

    NW4R_G3D_TYPE_DECL(AnmObjChrRes, AnmObjChr);
};

class AnmObjVisRes;

// Shows and hides the nodes of a model
class AnmObjVis : public AnmObj {
public:
    AnmObjVis(MEMAllocator* allocator, u16* binding, int bindingCount);
    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual ~AnmObjVis() {}

    virtual void SetFrame(float frame) = 0;
    virtual float GetFrame() const = 0;
    virtual void UpdateFrame() = 0;
    virtual void SetUpdateRate(float rate) = 0;
    virtual float GetUpdateRate() const = 0;
    virtual bool Bind(const ResMdl model) = 0;
    virtual void Release();

    virtual bool GetResult(u32 index) = 0;

    virtual AnmObjVisRes* Attach(int index, AnmObjVisRes* animation);
    virtual AnmObjVisRes* Detach(int index);
    void DetachAll();

    bool TestExistence(u32 index) const;
    bool TestDefined(u32 index) const;

protected:
    enum {
        BINDING_ID_MASK = (1 << 14) - 1,
        BINDING_INVALID = 1 << 14,
        BINDING_UNDEFINED = 1 << 15,
    };
    enum {
        MAX_CHILDREN = 4,
    };

    int bindingCount_;
    u16* const binding_; // The part of the animation for each part of the model

    NW4R_G3D_TYPE_DECL(AnmObjVis, AnmObj);
};

// A group of animations. The binding of a part only says if some animation has it: 0 or BINDING_UNDEFINED.
class AnmObjVisNode : public AnmObjVis {
public:
    AnmObjVisNode(MEMAllocator* allocator, u16* binding, int bindingCount);
    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual ~AnmObjVisNode();

    virtual void SetFrame(float frame);
    virtual float GetFrame() const;
    virtual void UpdateFrame();
    virtual void SetUpdateRate(float rate);
    virtual float GetUpdateRate() const;
    virtual bool Bind(const ResMdl model);
    virtual void Release();
    virtual bool GetResult(u32 index) = 0;
    virtual AnmObjVisRes* Attach(int index, AnmObjVisRes* animation);
    virtual AnmObjVisRes* Detach(int index);

protected:
    AnmObjVisRes* children_[MAX_CHILDREN];

    NW4R_G3D_TYPE_DECL(AnmObjVisNode, AnmObjVis);
};

// A node is visible when all the animations show it
class AnmObjVisOR : public AnmObjVisNode {
public:
    static AnmObjVisOR* Construct(MEMAllocator* allocator, u32* size, ResMdl model);

    AnmObjVisOR(MEMAllocator* allocator, u16* binding, int bindingCount)
        : AnmObjVisNode(allocator, binding, bindingCount) {}
    virtual ~AnmObjVisOR() {}

    virtual bool GetResult(u32 index);

    NW4R_G3D_TYPE_DECL(AnmObjVisOR, AnmObjVisNode);
};

// An animation from a file
class AnmObjVisRes : public AnmObjVis, protected FrameCtrl {
public:
    // With `size`, returns how much memory the animation needs.
    static AnmObjVisRes* Construct(MEMAllocator* allocator, u32* size, ResAnmVis animation, ResMdl model);

    AnmObjVisRes(MEMAllocator* allocator, ResAnmVis animation, u16* binding, int bindingCount);
    virtual ~AnmObjVisRes() {}

    virtual void SetFrame(float frame);
    virtual float GetFrame() const;
    virtual void UpdateFrame();
    virtual void SetUpdateRate(float rate);
    virtual float GetUpdateRate() const;
    virtual bool Bind(const ResMdl model);
    virtual bool GetResult(u32 index);

    ResAnmVis GetResAnm() { return animation_; }
    void SetPlayPolicy(PlayPolicyFunc policy) { FrameCtrl::SetPlayPolicy(policy); }

private:
    ResAnmVis animation_;

    NW4R_G3D_TYPE_DECL(AnmObjVisRes, AnmObjVis);
};

class AnmObjMatClrRes;

// Changes the colors of the materials of a model
class AnmObjMatClr : public AnmObj {
public:
    AnmObjMatClr(MEMAllocator* allocator, u16* binding, int bindingCount);
    virtual void G3dProc(u32 task, u32 param, void* info) = 0;
    virtual ~AnmObjMatClr() {}

    virtual void SetFrame(float frame) = 0;
    virtual float GetFrame() const = 0;
    virtual void UpdateFrame() = 0;
    virtual void SetUpdateRate(float rate) = 0;
    virtual float GetUpdateRate() const = 0;
    virtual bool Bind(const ResMdl model) = 0;
    virtual void Release();

    // Returns `result` or a result kept by the animation
    virtual const ClrAnmResult* GetResult(ClrAnmResult* result, u32 index) = 0;

    virtual AnmObjMatClrRes* Attach(int index, AnmObjMatClrRes* animation);
    virtual AnmObjMatClrRes* Detach(int index);
    virtual void DetachAll();

    bool TestExistence(u32 index) const;
    bool TestDefined(u32 index) const;

protected:
    enum {
        BINDING_ID_MASK = (1 << 14) - 1,
        BINDING_INVALID = 1 << 14,
        BINDING_UNDEFINED = 1 << 15,
    };

    int bindingCount_;
    u16* const binding_; // The part of the animation for each part of the model

    NW4R_G3D_TYPE_DECL(AnmObjMatClr, AnmObj);
};

// A group of animations. The binding of a part only says if some animation has it: 0 or BINDING_UNDEFINED.
class AnmObjMatClrNode : public AnmObjMatClr {
public:
    AnmObjMatClrNode(MEMAllocator* allocator, u16* binding, int bindingCount, AnmObjMatClrRes** children,
                     int childCount);
    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual ~AnmObjMatClrNode();

    virtual void SetFrame(float frame);
    virtual float GetFrame() const;
    virtual void UpdateFrame();
    virtual void SetUpdateRate(float rate);
    virtual float GetUpdateRate() const;
    virtual bool Bind(const ResMdl model);
    virtual void Release();
    virtual AnmObjMatClrRes* Attach(int index, AnmObjMatClrRes* animation);
    virtual AnmObjMatClrRes* Detach(int index);
    virtual void DetachAll();

protected:
    int childCount_;
    AnmObjMatClrRes** children_;

    NW4R_G3D_TYPE_DECL(AnmObjMatClrNode, AnmObjMatClr);
};

// The last animation with the material wins
class AnmObjMatClrOverride : public AnmObjMatClrNode {
public:
    static AnmObjMatClrOverride* Construct(MEMAllocator* allocator, u32* size, ResMdl model, int childCount);

    AnmObjMatClrOverride(MEMAllocator* allocator, u16* binding, int bindingCount, AnmObjMatClrRes** children,
                         int childCount)
        : AnmObjMatClrNode(allocator, binding, bindingCount, children, childCount) {}
    virtual ~AnmObjMatClrOverride() {}

    virtual const ClrAnmResult* GetResult(ClrAnmResult* result, u32 index);

    NW4R_G3D_TYPE_DECL(AnmObjMatClrOverride, AnmObjMatClrNode);
};

// An animation from a file
class AnmObjMatClrRes : public AnmObjMatClr, protected FrameCtrl {
public:
    // With `size`, returns how much memory the animation needs. With `cache`, keeps the result of every part.
    static AnmObjMatClrRes* Construct(MEMAllocator* allocator, u32* size, ResAnmClr animation, ResMdl model,
                                       bool cache);

    AnmObjMatClrRes(MEMAllocator* allocator, ResAnmClr animation, u16* binding, int bindingCount, ClrAnmResult* cache);
    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual ~AnmObjMatClrRes() {}

    virtual void SetFrame(float frame);
    virtual float GetFrame() const;
    virtual void UpdateFrame();
    virtual void SetUpdateRate(float rate);
    virtual float GetUpdateRate() const;
    virtual bool Bind(const ResMdl model);
    virtual const ClrAnmResult* GetResult(ClrAnmResult* result, u32 index);

    void UpdateCache();

    ResAnmClr GetResAnm() { return animation_; }
    void SetPlayPolicy(PlayPolicyFunc policy) { FrameCtrl::SetPlayPolicy(policy); }

private:
    ResAnmClr animation_;
    ClrAnmResult* const cache_;

    NW4R_G3D_TYPE_DECL(AnmObjMatClrRes, AnmObjMatClr);
};

class AnmObjTexPatRes;

// Changes the textures of the materials of a model
class AnmObjTexPat : public AnmObj {
public:
    AnmObjTexPat(MEMAllocator* allocator, u16* binding, int bindingCount);
    virtual void G3dProc(u32 task, u32 param, void* info) = 0;
    virtual ~AnmObjTexPat() {}

    virtual void SetFrame(float frame) = 0;
    virtual float GetFrame() const = 0;
    virtual void UpdateFrame() = 0;
    virtual void SetUpdateRate(float rate) = 0;
    virtual float GetUpdateRate() const = 0;
    virtual bool Bind(const ResMdl model) = 0;
    virtual void Release();

    // Returns `result` or a result kept by the animation
    virtual const TexPatAnmResult* GetResult(TexPatAnmResult* result, u32 index) = 0;

    virtual AnmObjTexPatRes* Attach(int index, AnmObjTexPatRes* animation);
    virtual AnmObjTexPatRes* Detach(int index);
    virtual void DetachAll();

    bool TestExistence(u32 index) const;
    bool TestDefined(u32 index) const;

protected:
    enum {
        BINDING_ID_MASK = (1 << 14) - 1,
        BINDING_INVALID = 1 << 14,
        BINDING_UNDEFINED = 1 << 15,
    };

    int bindingCount_;
    u16* const binding_; // The part of the animation for each part of the model

    NW4R_G3D_TYPE_DECL(AnmObjTexPat, AnmObj);
};

// A group of animations. The binding of a part only says if some animation has it: 0 or BINDING_UNDEFINED.
class AnmObjTexPatNode : public AnmObjTexPat {
public:
    AnmObjTexPatNode(MEMAllocator* allocator, u16* binding, int bindingCount, AnmObjTexPatRes** children,
                     int childCount);
    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual ~AnmObjTexPatNode();

    virtual void SetFrame(float frame);
    virtual float GetFrame() const;
    virtual void UpdateFrame();
    virtual void SetUpdateRate(float rate);
    virtual float GetUpdateRate() const;
    virtual bool Bind(const ResMdl model);
    virtual void Release();
    virtual AnmObjTexPatRes* Attach(int index, AnmObjTexPatRes* animation);
    virtual AnmObjTexPatRes* Detach(int index);
    virtual void DetachAll();

protected:
    int childCount_;
    AnmObjTexPatRes** children_;

    NW4R_G3D_TYPE_DECL(AnmObjTexPatNode, AnmObjTexPat);
};

// The last animation with the material wins
class AnmObjTexPatOverride : public AnmObjTexPatNode {
public:
    static AnmObjTexPatOverride* Construct(MEMAllocator* allocator, u32* size, ResMdl model, int childCount);

    AnmObjTexPatOverride(MEMAllocator* allocator, u16* binding, int bindingCount, AnmObjTexPatRes** children,
                         int childCount)
        : AnmObjTexPatNode(allocator, binding, bindingCount, children, childCount) {}
    virtual ~AnmObjTexPatOverride() {}

    virtual const TexPatAnmResult* GetResult(TexPatAnmResult* result, u32 index);

    NW4R_G3D_TYPE_DECL(AnmObjTexPatOverride, AnmObjTexPatNode);
};

// An animation from a file
class AnmObjTexPatRes : public AnmObjTexPat, protected FrameCtrl {
public:
    // With `size`, returns how much memory the animation needs. With `cache`, keeps the result of every part.
    static AnmObjTexPatRes* Construct(MEMAllocator* allocator, u32* size, ResAnmTexPat animation, ResMdl model,
                                       bool cache);

    AnmObjTexPatRes(MEMAllocator* allocator, ResAnmTexPat animation, u16* binding, int bindingCount,
                    TexPatAnmResult* cache);
    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual ~AnmObjTexPatRes() {}

    virtual void SetFrame(float frame);
    virtual float GetFrame() const;
    virtual void UpdateFrame();
    virtual void SetUpdateRate(float rate);
    virtual float GetUpdateRate() const;
    virtual bool Bind(const ResMdl model);
    virtual const TexPatAnmResult* GetResult(TexPatAnmResult* result, u32 index);

    void UpdateCache();

    ResAnmTexPat GetResAnm() { return animation_; }
    void SetPlayPolicy(PlayPolicyFunc policy) { FrameCtrl::SetPlayPolicy(policy); }

private:
    ResAnmTexPat animation_;
    TexPatAnmResult* const cache_;

    NW4R_G3D_TYPE_DECL(AnmObjTexPatRes, AnmObjTexPat);
};

class AnmObjTexSrtRes;

// Moves the textures of a model
class AnmObjTexSrt : public AnmObj {
public:
    AnmObjTexSrt(MEMAllocator* allocator, u16* binding, int bindingCount);
    virtual void G3dProc(u32 task, u32 param, void* info) = 0;
    virtual ~AnmObjTexSrt() {}

    virtual void SetFrame(float frame) = 0;
    virtual float GetFrame() const = 0;
    virtual void UpdateFrame() = 0;
    virtual void SetUpdateRate(float rate) = 0;
    virtual float GetUpdateRate() const = 0;
    virtual bool Bind(const ResMdl model) = 0;
    virtual void Release();

    // Returns `result` or a result kept by the animation
    virtual const TexSrtAnmResult* GetResult(TexSrtAnmResult* result, u32 index) = 0;

    virtual AnmObjTexSrtRes* Attach(int index, AnmObjTexSrtRes* animation);
    virtual AnmObjTexSrtRes* Detach(int index);
    virtual void DetachAll();

    bool TestExistence(u32 index) const;
    bool TestDefined(u32 index) const;

protected:
    enum {
        BINDING_ID_MASK = (1 << 14) - 1,
        BINDING_INVALID = 1 << 14,
        BINDING_UNDEFINED = 1 << 15,
    };

    int bindingCount_;
    u16* const binding_; // The part of the animation for each part of the model

    NW4R_G3D_TYPE_DECL(AnmObjTexSrt, AnmObj);
};

// A group of animations. The binding of a part only says if some animation has it: 0 or BINDING_UNDEFINED.
class AnmObjTexSrtNode : public AnmObjTexSrt {
public:
    AnmObjTexSrtNode(MEMAllocator* allocator, u16* binding, int bindingCount, AnmObjTexSrtRes** children,
                     int childCount);
    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual ~AnmObjTexSrtNode();

    virtual void SetFrame(float frame);
    virtual float GetFrame() const;
    virtual void UpdateFrame();
    virtual void SetUpdateRate(float rate);
    virtual float GetUpdateRate() const;
    virtual bool Bind(const ResMdl model);
    virtual void Release();
    virtual AnmObjTexSrtRes* Attach(int index, AnmObjTexSrtRes* animation);
    virtual AnmObjTexSrtRes* Detach(int index);
    virtual void DetachAll();

protected:
    int childCount_;
    AnmObjTexSrtRes** children_;

    NW4R_G3D_TYPE_DECL(AnmObjTexSrtNode, AnmObjTexSrt);
};

// The last animation with the material wins
class AnmObjTexSrtOverride : public AnmObjTexSrtNode {
public:
    static AnmObjTexSrtOverride* Construct(MEMAllocator* allocator, u32* size, ResMdl model, int childCount);

    AnmObjTexSrtOverride(MEMAllocator* allocator, u16* binding, int bindingCount, AnmObjTexSrtRes** children,
                         int childCount)
        : AnmObjTexSrtNode(allocator, binding, bindingCount, children, childCount) {}
    virtual ~AnmObjTexSrtOverride() {}

    virtual const TexSrtAnmResult* GetResult(TexSrtAnmResult* result, u32 index);

    NW4R_G3D_TYPE_DECL(AnmObjTexSrtOverride, AnmObjTexSrtNode);
};

// An animation from a file
class AnmObjTexSrtRes : public AnmObjTexSrt, protected FrameCtrl {
public:
    // With `size`, returns how much memory the animation needs. With `cache`, keeps the result of every part.
    static AnmObjTexSrtRes* Construct(MEMAllocator* allocator, u32* size, ResAnmTexSrt animation, ResMdl model,
                                       bool cache);

    AnmObjTexSrtRes(MEMAllocator* allocator, ResAnmTexSrt animation, u16* binding, int bindingCount,
                    TexSrtAnmResult* cache);
    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual ~AnmObjTexSrtRes() {}

    virtual void SetFrame(float frame);
    virtual float GetFrame() const;
    virtual void UpdateFrame();
    virtual void SetUpdateRate(float rate);
    virtual float GetUpdateRate() const;
    virtual bool Bind(const ResMdl model);
    virtual const TexSrtAnmResult* GetResult(TexSrtAnmResult* result, u32 index);

    void UpdateCache();

    ResAnmTexSrt GetResAnm() { return animation_; }
    void SetPlayPolicy(PlayPolicyFunc policy) { FrameCtrl::SetPlayPolicy(policy); }

private:
    ResAnmTexSrt animation_;
    TexSrtAnmResult* const cache_;

    NW4R_G3D_TYPE_DECL(AnmObjTexSrtRes, AnmObjTexSrt);
};

class AnmObjShpRes;

// Changes the shapes of a model
class AnmObjShp : public AnmObj {
public:
    AnmObjShp(MEMAllocator* allocator, u16* binding, int bindingCount);
    virtual void G3dProc(u32 task, u32 param, void* info) = 0;
    virtual ~AnmObjShp() {}

    virtual void SetFrame(float frame) = 0;
    virtual float GetFrame() const = 0;
    virtual void UpdateFrame() = 0;
    virtual void SetUpdateRate(float rate) = 0;
    virtual float GetUpdateRate() const = 0;
    virtual bool Bind(const ResMdl model) = 0;
    virtual void Release();

    // Returns `result` or a result kept by the animation
    virtual const ShpAnmResult* GetResult(ShpAnmResult* result, u32 index) = 0;

    virtual AnmObjShpRes* Attach(int index, AnmObjShpRes* animation);
    virtual AnmObjShpRes* Detach(int index);
    virtual void DetachAll();
    virtual void SetWeight(int index, float weight);
    virtual float GetWeight(int index) const;

    bool TestExistence(u32 index) const;
    bool TestDefined(u32 index) const;

protected:
    enum {
        BINDING_ID_MASK = (1 << 14) - 1,
        BINDING_INVALID = 1 << 14,
        BINDING_UNDEFINED = 1 << 15,
    };

    int bindingCount_;
    u16* const binding_; // The part of the animation for each part of the model

    NW4R_G3D_TYPE_DECL(AnmObjShp, AnmObj);
};

// A group of animations. The binding of a part only says if some animation has it: 0 or BINDING_UNDEFINED.
class AnmObjShpNode : public AnmObjShp {
public:
    AnmObjShpNode(MEMAllocator* allocator, u16* binding, int bindingCount, AnmObjShpRes** children, int childCount);
    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual ~AnmObjShpNode();

    virtual void SetFrame(float frame);
    virtual float GetFrame() const;
    virtual void UpdateFrame();
    virtual void SetUpdateRate(float rate);
    virtual float GetUpdateRate() const;
    virtual bool Bind(const ResMdl model);
    virtual void Release();
    virtual AnmObjShpRes* Attach(int index, AnmObjShpRes* animation);
    virtual AnmObjShpRes* Detach(int index);
    virtual void DetachAll();

protected:
    int childCount_;
    AnmObjShpRes** children_;

    NW4R_G3D_TYPE_DECL(AnmObjShpNode, AnmObjShp);
};

// An animation from a file
class AnmObjShpRes : public AnmObjShp, protected FrameCtrl {
public:
    // With `size`, returns how much memory the animation needs. With `cache`, keeps the result of every part.
    static AnmObjShpRes* Construct(MEMAllocator* allocator, u32* size, ResAnmShp animation, ResMdl model, bool cache);

    AnmObjShpRes(MEMAllocator* allocator, ResAnmShp animation, u16* binding, ShpAnmVtxSet* vertices, int bindingCount,
                 ShpAnmResult* cache);
    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual ~AnmObjShpRes() {}

    virtual void SetFrame(float frame);
    virtual float GetFrame() const;
    virtual void UpdateFrame();
    virtual void SetUpdateRate(float rate);
    virtual float GetUpdateRate() const;
    virtual bool Bind(const ResMdl model);
    virtual const ShpAnmResult* GetResult(ShpAnmResult* result, u32 index);

    void UpdateCache();

    ResAnmShp GetResAnm() { return animation_; }
    void SetPlayPolicy(PlayPolicyFunc policy) { FrameCtrl::SetPlayPolicy(policy); }

private:
    ResAnmShp animation_;
    ShpAnmVtxSet* const vertices_;
    ShpAnmResult* const cache_;

    NW4R_G3D_TYPE_DECL(AnmObjShpRes, AnmObjShp);
};

struct CameraData {
    enum Flags {
        FLAG_LOOKAT = 1 << 0,
        FLAG_ROTATE = 1 << 1,
        FLAG_AIM = 1 << 2,
        FLAG_CAMERA_READY = 1 << 3, // The matrix is up to date
        FLAG_FRUSTUM = 1 << 4,
        FLAG_PERSPECTIVE = 1 << 5,
        FLAG_ORTHO = 1 << 6,
        FLAG_PROJECTION_READY = 1 << 7,
        FLAG_ODD_FIELD = 1 << 8,
    };

    math::MTX34 cameraMtx;
    math::MTX44 projectionMtx;
    u32 flags;
    math::VEC3 position;
    math::VEC3 up;
    math::VEC3 target;
    math::VEC3 rotation;
    float twist;
    GXProjectionType projection;
    float fovY;
    float aspect;
    float near;
    float far;
    float top;
    float bottom;
    float left;
    float right;
    float lightScaleS;
    float lightScaleT;
    float lightTransS;
    float lightTransT;
    math::VEC2 viewportOrigin;
    math::VEC2 viewportSize;
    float viewportNear;
    float viewportFar;
    u32 scissorX;
    u32 scissorY;
    u32 scissorWidth;
    u32 scissorHeight;
    s32 scissorOffsetX;
    s32 scissorOffsetY;
};

class Camera : public ResCommon<CameraData> {
public:
    enum PostureType {
        POSTURE_LOOKAT, // To the target, with a vector for up
        POSTURE_ROTATE,
        POSTURE_AIM, // To the target, with an angle around that line
    };

    struct PostureInfo {
        PostureType type;
        math::VEC3 up;
        math::VEC3 target;
        math::VEC3 rotation;
        float twist;
    };

    explicit Camera(CameraData* data);

    void Init();
    void Init(u16 efbWidth, u16 efbHeight, u16 xfbWidth, u16 xfbHeight, u16 viWidth, u16 viHeight);
    void SetPosition(float x, float y, float z);
    void SetPosition(const math::VEC3& position);
    void GetPosition(math::VEC3* position) const;
    void SetPosture(const PostureInfo& posture);
    void GetPosture(PostureInfo* posture) const;
    void SetCameraMtxDirectly(const math::MTX34& mtx);
    void SetPerspective(float fovY, float aspect, float near, float far);
    void SetFrustum(float top, float bottom, float left, float right, float near, float far);
    void SetOrtho(float top, float bottom, float left, float right, float near, float far);
    void SetProjectionMtxDirectly(const math::MTX44* mtx);
    void SetTexMtxParam(float scaleS, float scaleT, float transS, float transT);
    void SetScissor(u32 x, u32 y, u32 width, u32 height);
    void SetScissorBoxOffset(s32 x, s32 y);
    void SetViewport(float x, float y, float width, float height);
    void SetViewportZRange(float near, float far);
    void GetViewport(float* x, float* y, float* width, float* height, float* near, float* far) const;
    // The point of the picture where a point of the world is
    void Project(math::VEC3* result, const math::VEC3& position) const;
    void GetCameraMtx(math::MTX34* mtx) const;
    void GetProjectionMtx(math::MTX44* mtx) const;
    void GetProjectionTexMtx(math::MTX34* mtx) const;
    void GetEnvironmentTexMtx(math::MTX34* mtx) const;

    GXProjectionType GetProjectionType() const { return ref().projection; }
    float GetAspect() const { return ref().aspect; }

    // To draw without the library
    void GXSetViewport() const;
    void GXSetProjection() const;
    void GXSetScissor() const;
    void GXSetScissorBoxOffset() const;

private:
    void UpdateCameraMtx() const;
    void UpdateProjectionMtx() const;
};

// The other animations of the files. Incomplete: only what the game code uses so far.
// The lights of a scene, in groups
class LightObj {
public:
    LightObj() : flags_(0) {}
    ~LightObj() {}
    LightObj& operator=(const LightObj& other);
    operator GXLightObj*() { return &light_; }
    operator const GXLightObj*() const { return &light_; }

    void Clear();
    void InitLightColor(GXColor color);
    void InitLightPos(float x, float y, float z);
    void InitLightDir(float x, float y, float z);
    void InitSpecularDir(float x, float y, float z);
    void InitLightSpot(float cutoff, GXSpotFn function);
    void InitLightAttnA(float a0, float a1, float a2);
    void InitLightDistAttn(float distance, float brightness, GXDistAttnFn function);
    void InitLightAttnK(float k0, float k1, float k2);
    void InitLightShininess(float shininess);
    void GetLightPos(math::VEC3* position) const;
    void GetLightDir(math::VEC3* direction) const;
    void ApplyViewMtx(const math::MTX34& camera);

    void Enable() { flags_ |= FLAG_ENABLED; }
    void Disable() { flags_ &= ~FLAG_ENABLED; }
    void DisableColor() { flags_ |= FLAG_NO_COLOR; }
    void DisableAlpha() { flags_ |= FLAG_NO_ALPHA; }
    bool IsEnable() const { return (flags_ & FLAG_ENABLED) ? true : false; }
    bool IsColorEnable() const { return !(flags_ & FLAG_NO_COLOR); }
    bool IsAlphaEnable() const { return !(flags_ & FLAG_NO_ALPHA); }
    bool IsSpecularLight() const { return (flags_ & FLAG_SPECULAR) ? true : false; }
    bool IsSpecularDir() const { return (flags_ & FLAG_SPECULAR_DIRECTION) ? true : false; }
    bool IsDiffuseLight() const { return !IsSpotLight() && !IsSpecularLight(); }
    bool IsSpotLight() const { return (flags_ & FLAG_SPOT) ? true : false; }

private:
    enum Flags {
        FLAG_SPOT = 1 << 0,
        FLAG_SPECULAR = 1 << 1,
        FLAG_ENABLED = 1 << 2,
        FLAG_SPECULAR_DIRECTION = 1 << 3,
        FLAG_NO_COLOR = 1 << 4,
        FLAG_NO_ALPHA = 1 << 5,
    };

    u32 flags_;
    GXLightObj light_;
};

struct LightSetData {
    enum {
        MAX_LIGHTS = 8,
    };

    s8 lights[MAX_LIGHTS]; // -1 for none
    s8 ambientLight;
    u8 unused[3];
};

class LightSetting;

// The lights that reach a model at the same time
class LightSet {
public:
    LightSet(LightSetting* setting, LightSetData* data) : setting_(setting), data_(data) {}
    ~LightSet() {}

    bool IsValid() const { return setting_ != NULL && data_ != NULL; }
    LightObj* GetLightObj(u32 index); // NULL when the set has no such light
    // A negative light leaves the place empty
    bool SelectLightObj(u32 index, int light);
    bool SelectAmbLightObj(int light);

private:
    LightSetting* setting_;
    LightSetData* data_;
};

// The light that reaches every side of a model
struct AmbLightObj {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
};

// All the lights of a scene
class LightSetting {
public:
    LightSetting(LightObj* lights, AmbLightObj* ambientLights, u32 lightCount, LightSetData* lightSets,
                 u32 lightSetCount);
    ~LightSetting() {}

    bool Import(const LightSetting& other);
    void ApplyViewMtx(const math::MTX34& camera, u32 lightCount);

    u32 GetNumLightObj() const { return lightCount_; }
    u32 GetNumLightSet() const { return lightSetCount_; }
    LightObj* GetLightObjArray() const { return lights_; }
    AmbLightObj* GetAmbLightObjArray() const { return ambientLights_; }
    LightSet GetLightSet(int index) {
        if (index < lightSetCount_ && index >= 0) {
            return LightSet(this, &lightSets_[index]);
        }
        return LightSet(this, NULL);
    }

private:
    u16 lightCount_;
    u16 lightSetCount_;
    LightObj* lights_;
    AmbLightObj* ambientLights_;
    LightSetData* lightSets_;
};

struct FogData {
    GXFogType type;
    float start;
    float end;
    float near;
    float far;
    GXColor color;
    GXBool isAdjusted;
    u8 unused;
    u16 center;
    GXFogAdjTable table;
};

class Fog : public ResCommon<FogData> {
public:
    explicit Fog(FogData* data);

    void Init();
    Fog CopyTo(void* target) const;
    // For a picture of `width`, whose sides are farther than the center
    void SetFogRangeAdjParam(u16 width, u16 center, const math::MTX44& projection);
    void SetGP() const;

    void SetFogType(GXFogType type) {
        if (!IsValid()) {
            return;
        }
        ref().type = type;
    }
    void SetZ(float start, float end) {
        if (!IsValid()) {
            return;
        }
        FogData& data = ref();
        data.start = start;
        data.end = end;
    }
    void SetNearFar(float near, float far) {
        if (!IsValid()) {
            return;
        }
        FogData& data = ref();
        data.near = near;
        data.far = far;
    }
    void SetFogColor(GXColor color) {
        if (!IsValid()) {
            return;
        }
        ref().color = color;
    }
    bool IsFogRangeAdjEnable() const { return IsValid() && ref().isAdjusted == TRUE; }
};

namespace detail {

inline u32 GetAligned4(u32 size) {
    return (size + 3) & ~3;
}

} // namespace detail

class AnmScnRes;
struct LightAnmResult;
struct FogAnmResult;
struct AmbLightAnmResult;

// An animation for a whole scene
class AnmScn : public G3dObj {
public:
    explicit AnmScn(MEMAllocator* allocator);
    virtual ~AnmScn();

    virtual void SetFrame(float frame) = 0;
    virtual float GetFrame() const = 0;
    virtual void SetUpdateRate(float rate) = 0;
    virtual float GetUpdateRate() const = 0;
    virtual void UpdateFrame() = 0;
    virtual AnmScnRes* Attach(int index, AnmScnRes* animation);
    virtual AnmScnRes* Detach(int index);
    virtual u32 GetNumLightSet() const = 0;
    virtual u32 GetNumAmbLight() const = 0;
    virtual u32 GetNumDiffuseLight() const = 0;
    virtual u32 GetNumSpecularLight() const = 0;
    virtual u32 GetNumFog() const = 0;
    virtual u32 GetNumCamera() const = 0;
    virtual u32 GetLightSetMaxRefNumber() const = 0;
    virtual u32 GetAmbLightMaxRefNumber() const = 0;
    virtual u32 GetDiffuseLightMaxRefNumber() const = 0;
    virtual u32 GetFogMaxRefNumber() const = 0;
    virtual u32 GetCameraMaxRefNumber() const = 0;
    virtual bool GetLightSet(LightSet set, u32 refNumber) = 0;
    virtual ut::Color GetAmbLightColor(u32 refNumber) = 0;
    virtual void GetLight(LightObj* diffuse, LightObj* specular, u32 refNumber) = 0;
    virtual void GetFog(Fog fog, u32 refNumber) = 0;
    virtual bool GetCamera(Camera camera, u32 refNumber) = 0;
    virtual u32 GetSpecularLightID(u32 refNumber) const = 0;
    virtual bool HasSpecularLight(u32 refNumber) const = 0;
    // These return `result` or a result kept by the animation
    virtual AmbLightAnmResult* GetAmbLightResult(AmbLightAnmResult* result, u32 refNumber) = 0;
    virtual LightAnmResult* GetLightResult(LightAnmResult* result, u32 refNumber) = 0;
    virtual FogAnmResult* GetFogResult(FogAnmResult* result, u32 refNumber) = 0;
    virtual CameraAnmResult* GetCameraResult(CameraAnmResult* result, u32 refNumber) = 0;

    // Puts all the lights in `setting`
    void GetLightSetting(LightSetting* setting);

private:
    NW4R_G3D_TYPE_DECL(AnmScn, G3dObj);
};

// An animation from a file
class AnmScnRes : public AnmScn, protected FrameCtrl {
public:
    // With `size`, returns how much memory the animation needs. With `cache`, keeps the result of every part.
    static AnmScnRes* Construct(MEMAllocator* allocator, u32* size, ResAnmScn animation, bool cache);

    AnmScnRes(MEMAllocator* allocator, ResAnmScn animation, AmbLightAnmResult* ambientLights, LightAnmResult* lights,
              FogAnmResult* fogs, CameraAnmResult* cameras);
    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual ~AnmScnRes();

    virtual void SetFrame(float frame);
    virtual float GetFrame() const;
    virtual void SetUpdateRate(float rate);
    virtual float GetUpdateRate() const;
    virtual void UpdateFrame();
    virtual u32 GetNumLightSet() const;
    virtual u32 GetNumAmbLight() const;
    virtual u32 GetNumDiffuseLight() const;
    virtual u32 GetNumSpecularLight() const;
    virtual u32 GetNumFog() const;
    virtual u32 GetNumCamera() const;
    virtual u32 GetLightSetMaxRefNumber() const { return animation_.GetNumLightSet(); }
    virtual u32 GetAmbLightMaxRefNumber() const;
    virtual u32 GetDiffuseLightMaxRefNumber() const;
    virtual u32 GetFogMaxRefNumber() const;
    virtual u32 GetCameraMaxRefNumber() const;
    virtual bool GetLightSet(LightSet set, u32 refNumber);
    virtual ut::Color GetAmbLightColor(u32 refNumber);
    virtual void GetLight(LightObj* diffuse, LightObj* specular, u32 refNumber);
    virtual void GetFog(Fog fog, u32 refNumber);
    virtual bool GetCamera(Camera camera, u32 refNumber);
    virtual u32 GetSpecularLightID(u32 refNumber) const;
    virtual bool HasSpecularLight(u32 refNumber) const;
    virtual AmbLightAnmResult* GetAmbLightResult(AmbLightAnmResult* result, u32 refNumber);
    virtual LightAnmResult* GetLightResult(LightAnmResult* result, u32 refNumber);
    virtual FogAnmResult* GetFogResult(FogAnmResult* result, u32 refNumber);
    virtual CameraAnmResult* GetCameraResult(CameraAnmResult* result, u32 refNumber);

    void UpdateCache();

private:
    enum {
        FLAG_CACHE = 1 << 0,
    };

    ResAnmScn animation_;
    u32 flags_;
    AmbLightAnmResult* ambientLightCache_;
    LightAnmResult* lightCache_;
    FogAnmResult* fogCache_;
    CameraAnmResult* cameraCache_;

    NW4R_G3D_TYPE_DECL(AnmScnRes, AnmScn);
};

enum ResMdlDrawMode {
    RESMDL_DRAWMODE_SORT_OPA_Z = 1 << 0,
    RESMDL_DRAWMODE_SORT_XLU_Z = 1 << 1,
    RESMDL_DRAWMODE_IGNORE_MATERIAL = 1 << 2,
    RESMDL_DRAWMODE_FORCE_LIGHTOFF = 1 << 3,
    RESMDL_DRAWMODE_NOPPCSYNC = 1 << 4,
    RESMDL_DRAWMODE_DEFAULT = RESMDL_DRAWMODE_SORT_XLU_Z,
};

// What the camera sees. Without it, the library draws every object.
extern const math::FRUSTUM* gpCullingFrustum;

class IScnObjCallback;

// An object of the scene
class ScnObj : public G3dObj {
public:
    enum ForEachResult {
        FOREACHRESULT_OK,
        FOREACHRESULT_CONTINUE,
        FOREACHRESULT_RETURN,
        FOREACHRESULT_GOBACK,
    };

    enum ScnObjMtxType {
        MTX_LOCAL,
        MTX_WORLD,
        MTX_VIEW,
        MTX_TYPE_MAX,
    };

    enum ScnObjOption {
        OPTION_NONE,
        OPTION_DISABLE_GATHER_SCNOBJ,
        OPTION_DISABLE_CALC_WORLD,
        OPTION_DISABLE_CALC_MAT,
        OPTION_DISABLE_CALC_VTX,
        OPTION_DISABLE_CALC_VIEW,
        OPTION_DISABLE_DRAW_OPA,
        OPTION_DISABLE_DRAW_XLU,
        OPTION_DISABLE_UPDATEFRAME,
        OPTION_ENABLE_CULLING,

        OPTION_IGNORE_TRANSLATION = 0x20001, // Of the animations of the nodes
    };

    enum ScnObjBoundingVolumeType {
        BOUNDINGVOLUME_AABB_LOCAL,
        BOUNDINGVOLUME_AABB_WORLD,
        BOUNDINGVOLUME_MAX,
    };

    enum Timing {
        CALLBACK_TIMING_A = 1 << 0, // Before the work
        CALLBACK_TIMING_B = 1 << 1,
        CALLBACK_TIMING_C = 1 << 2, // After it
    };

    enum ExecOp {
        EXECOP_CALC_WORLD = 1 << 0,
        EXECOP_CALC_MAT = 1 << 1,
        EXECOP_CALC_VIEW = 1 << 2,
        EXECOP_DRAW_OPA = 1 << 4,
        EXECOP_DRAW_XLU = 1 << 5,
    };

    typedef ForEachResult (*ForEachFunc)(ScnObj* object, void* info);

    explicit ScnObj(MEMAllocator* allocator);
    virtual void G3dProc(u32 task, u32 param, void* info) = 0;
    virtual ~ScnObj();

    virtual ForEachResult ForEach(ForEachFunc function, void* info, bool postOrder) = 0;
    virtual bool SetScnObjOption(u32 option, u32 value);
    virtual bool GetScnObjOption(u32 option, u32* value) const;
    virtual float GetValueForSortOpa() const;
    virtual float GetValueForSortXlu() const;
    virtual void CalcWorldMtx(const math::MTX34* parent, u32* param);

    void CalcViewMtx(const math::MTX34* camera);
    bool SetMtx(ScnObjMtxType type, const math::MTX34* mtx); // NULL for the identity
    bool SetMtx(ScnObjMtxType type, const math::MTX34& mtx);
    bool GetMtx(ScnObjMtxType type, math::MTX34* mtx) const;
    const math::MTX34* GetMtxPtr(ScnObjMtxType type) const { return &transforms_[type]; }

    // From 0 to 255. The lowest goes first.
    void SetPriorityDrawOpa(int priority);
    void SetPriorityDrawXlu(int priority);
    int GetPriorityDrawOpa() const { return priorityOpaque_; }
    int GetPriorityDrawXlu() const { return priorityTranslucent_; }

    void SetCallback(IScnObjCallback* callback) { callback_ = callback; }
    void EnableScnObjCallbackTiming(Timing timing);
    void DisableScnObjCallbackTiming(Timing timing);
    void EnableScnObjCallbackExecOp(ExecOp operation);
    bool SetBoundingVolume(ScnObjBoundingVolumeType type, const math::AABB* volume); // NULL for none
    bool GetBoundingVolume(ScnObjBoundingVolumeType type, math::AABB* volume) const;

protected:
    enum ScnObjFlag {
        SCNOBJFLAG_DISABLE_CALC_WORLD = 1 << 0,
        SCNOBJFLAG_DISABLE_CALC_MAT = 1 << 1,
        SCNOBJFLAG_DISABLE_CALC_VTX = 1 << 2,
        SCNOBJFLAG_DISABLE_CALC_VIEW = 1 << 3,
        SCNOBJFLAG_DISABLE_GATHER_SCNOBJ = 1 << 4,
        SCNOBJFLAG_DISABLE_DRAW_OPA = 1 << 5,
        SCNOBJFLAG_DISABLE_DRAW_XLU = 1 << 6,
        SCNOBJFLAG_DISABLE_UPDATEFRAME = 1 << 7,
        SCNOBJFLAG_IGNORE_TRANSLATION = 1 << 8, // Of the animations of the nodes
        SCNOBJFLAG_ENABLE_CULLING = 1 << 28,
        SCNOBJFLAG_NOT_GATHER_DRAW_OPA = 1 << 29,
        SCNOBJFLAG_NOT_GATHER_DRAW_XLU = 1 << 30,
        SCNOBJFLAG_MTX_LOCAL_IDENTITY = 1 << 31,
        SCNOBJFLAG_DISABLE_DRAW = SCNOBJFLAG_DISABLE_DRAW_OPA | SCNOBJFLAG_DISABLE_DRAW_XLU,
    };

    void SetScnObjFlag(ScnObjFlag flag, u32 isSet) {
        if (isSet) {
            flags_ |= flag;
        } else {
            flags_ &= ~flag;
        }
    }
    u32 TestScnObjFlag(ScnObjFlag flag) const { return (flags_ & flag) != 0; }
    bool IsG3dProcDisabled(u32 task) const {
        if (task < G3DPROC_OPTIONAL_END && ((1 << (task - 1)) & flags_)) {
            return true;
        }
        return false;
    }

    inline void CheckCallback_CALC_VIEW(Timing timing, u32 param, void* info);
    inline void CheckCallback_CALC_MAT(Timing timing, u32 param, void* info);
    inline void CheckCallback_CALC_WORLD(Timing timing, u32 param, void* info);
    inline void CheckCallback_DRAW_OPA(Timing timing, u32 param, void* info);
    inline void CheckCallback_DRAW_XLU(Timing timing, u32 param, void* info);

    math::MTX34 transforms_[MTX_TYPE_MAX];
    math::AABB volumes_[BOUNDINGVOLUME_MAX];

private:
    u32 flags_;
    u8 priorityOpaque_;
    u8 priorityTranslucent_;
    u8 unused_;
    u8 unusedToo_;
    IScnObjCallback* callback_;
    u8 callbackTiming_;
    u8 callbackDeleteOption_;
    u16 callbackOperations_;

    NW4R_G3D_TYPE_DECL(ScnObj, G3dObj);
};

// A list of the objects to draw
class IScnObjGather {
public:
    typedef bool (*LessThanFunc)(const ScnObj* a, const ScnObj* b);

    enum CullingStatus {
        CULLINGSTATUS_INTERSECT,
        CULLINGSTATUS_INSIDE,
        CULLINGSTATUS_OUTSIDE,
        CULLINGSTATUS_NOTEST,
    };

    enum CheckStatus {
        CHECKSTATUS_GATHER_SCNOBJ,
        CHECKSTATUS_IGNORE_SCNOBJ,
    };

    virtual ~IScnObjGather() {}
    virtual CullingStatus Add(ScnObj* object, bool isOpaque, bool isTranslucent) = 0;
    virtual void Clear() = 0;
    virtual void ZSort() = 0;
    virtual void Sort() = 0;
    virtual void Sort(LessThanFunc opaque, LessThanFunc translucent) = 0;
    virtual void DrawOpa(ResMdlDrawMode* mode) = 0;
    virtual void DrawXlu(ResMdlDrawMode* mode) = 0;
};

// Receives the work of an object of the scene
class IScnObjCallback {
public:
    virtual ~IScnObjCallback() {}
    virtual void ExecCallback_CALC_WORLD(ScnObj::Timing timing, ScnObj* object, u32 param, void* info) {}
    virtual void ExecCallback_CALC_MAT(ScnObj::Timing timing, ScnObj* object, u32 param, void* info) {}
    virtual void ExecCallback_CALC_VIEW(ScnObj::Timing timing, ScnObj* object, u32 param, void* info) {}
    virtual void ExecCallback_DRAW_OPA(ScnObj::Timing timing, ScnObj* object, u32 param, void* info) {}
    virtual void ExecCallback_DRAW_XLU(ScnObj::Timing timing, ScnObj* object, u32 param, void* info) {}
};

void ScnObj::CheckCallback_CALC_VIEW(Timing timing, u32 param, void* info) {
    if (callback_ != NULL && (callbackOperations_ & EXECOP_CALC_VIEW) && (callbackTiming_ & timing)) {
        callback_->ExecCallback_CALC_VIEW(timing, this, param, info);
    }
}

void ScnObj::CheckCallback_CALC_MAT(Timing timing, u32 param, void* info) {
    if (callback_ != NULL && (callbackOperations_ & EXECOP_CALC_MAT) && (callbackTiming_ & timing)) {
        callback_->ExecCallback_CALC_MAT(timing, this, param, info);
    }
}

void ScnObj::CheckCallback_CALC_WORLD(Timing timing, u32 param, void* info) {
    if (callback_ != NULL && (callbackOperations_ & EXECOP_CALC_WORLD) && (callbackTiming_ & timing)) {
        callback_->ExecCallback_CALC_WORLD(timing, this, param, info);
    }
}

void ScnObj::CheckCallback_DRAW_OPA(Timing timing, u32 param, void* info) {
    if (callback_ != NULL && (callbackOperations_ & EXECOP_DRAW_OPA) && (callbackTiming_ & timing)) {
        callback_->ExecCallback_DRAW_OPA(timing, this, param, info);
    }
}

void ScnObj::CheckCallback_DRAW_XLU(Timing timing, u32 param, void* info) {
    if (callback_ != NULL && (callbackOperations_ & EXECOP_DRAW_XLU) && (callbackTiming_ & timing)) {
        callback_->ExecCallback_DRAW_XLU(timing, this, param, info);
    }
}

class FuncObjCalcWorld;
class WorldMtxManip;

// Can change the nodes of a model while the library calculates their positions
class ICalcWorldCallback {
public:
    virtual ~ICalcWorldCallback() {}
    virtual void ExecCallbackA(ChrAnmResult* result, ResMdl model, FuncObjCalcWorld* function) {}
    virtual void ExecCallbackB(WorldMtxManip* matrix, ResMdl model, FuncObjCalcWorld* function) {}
    virtual void ExecCallbackC(math::MTX34* matrices, ResMdl model, FuncObjCalcWorld* function) {}
};

// An object without others inside
class ScnLeaf : public ScnObj {
public:
    enum ScaleProperty {
        NOT_SCALED,
        UNIFORM_SCALED,
        NONUNIFORM_SCALED,
    };

    enum ScnLeafOption {
        OPTION_DISABLE_DRAW_ALL = 0x10001,
    };

    explicit ScnLeaf(MEMAllocator* allocator) : ScnObj(allocator), scale_(1.0f, 1.0f, 1.0f) {}
    virtual void G3dProc(u32 task, u32 param, void* info) = 0;
    virtual ~ScnLeaf() {}

    virtual ForEachResult ForEach(ForEachFunc function, void* info, bool postOrder);
    virtual bool SetScnObjOption(u32 option, u32 value);
    virtual bool GetScnObjOption(u32 option, u32* value) const;
    virtual void CalcWorldMtx(const math::MTX34* parent, u32* param);

    ScaleProperty GetScaleProperty() const;

protected:
    void DefG3dProcScnLeaf(u32 task, u32 param, void* info);

private:
    math::VEC3 scale_;

    NW4R_G3D_TYPE_DECL(ScnLeaf, ScnObj);
};

// Objects that go together
class ScnGroup : public ScnObj {
public:
    static ScnGroup* Construct(MEMAllocator* allocator, u32* size, u32 childCapacity);

    ScnGroup(MEMAllocator* allocator, ScnObj** children, u32 childCapacity);
    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual ~ScnGroup();

    virtual ForEachResult ForEach(ForEachFunc function, void* info, bool postOrder);
    virtual bool Insert(u32 index, ScnObj* object);
    virtual ScnObj* Remove(u32 index);
    virtual bool Remove(ScnObj* object);

    bool IsEmpty() const { return childCount_ == 0; }
    u32 GetChildCount() const { return childCount_; }
    ScnObj* operator[](u32 index) { return children_[index]; }
    bool PushBack(ScnObj* object) { return Insert(childCount_, object); }
    ScnObj* PopBack() {
        if (!IsEmpty()) {
            return Remove(GetChildCount() - 1);
        }
        return NULL;
    }
    void Clear() {
        while (!IsEmpty()) {
            PopBack();
        }
    }

protected:
    void DefG3dProcScnGroup(u32 task, u32 param, void* info);

private:
    void ScnGroup_G3DPROC_GATHER_SCNOBJ(u32 param, IScnObjGather* gather);
    void ScnGroup_G3DPROC_CALC_WORLD(u32 param, const math::MTX34* parent);
    void ScnGroup_G3DPROC_CALC_MAT(u32 param, void* info);
    void ScnGroup_G3DPROC_CALC_VIEW(u32 param, const math::MTX34* camera);

    ScnObj** children_;
    u32 childCapacity_;
    u32 childCount_;

    NW4R_G3D_TYPE_DECL(ScnGroup, ScnObj);
};

namespace detail {

class ModelDrawGather;

} // namespace detail

// Objects that share a model. The library sets each material once and draws that part of all of them.
class ScnGroupEx : public ScnGroup {
public:
    static ScnGroupEx* Construct(MEMAllocator* allocator, u32* size, u32 childCapacity, u32 modelCapacity,
                                 ResMdl model);

    ScnGroupEx(MEMAllocator* allocator, ScnObj** children, u32 childCapacity, detail::ModelDrawGather* gatherer)
        : ScnGroup(allocator, children, childCapacity), gatherer_(gatherer) {
        SetScnObjFlag(SCNOBJFLAG_NOT_GATHER_DRAW_OPA, FALSE);
        SetScnObjFlag(SCNOBJFLAG_NOT_GATHER_DRAW_XLU, FALSE);
    }
    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual ~ScnGroupEx();

    detail::ModelDrawGather* GetGather() const { return gatherer_; }

private:
    detail::ModelDrawGather* gatherer_;

    NW4R_G3D_TYPE_DECL(ScnGroupEx, ScnGroup);
};

// The whole scene
class ScnRoot : public ScnGroup {
public:
    enum ScnRootFlag {
        SCNROOTFLAG_FORCE_DRAWMODE = 1 << 0,
    };

    static ScnRoot* Construct(MEMAllocator* allocator, u32* size, u32 maxChildren, u32 maxObjects, u32 lightCount,
                              u32 lightSetCount);
    static ScnRoot* Construct(MEMAllocator* allocator, u32* size, u32 maxChildren, u32 maxObjects) {
        return Construct(allocator, size, maxChildren, maxObjects, G3DState::LIGHT_COUNT, G3DState::LIGHT_SET_COUNT);
    }

    ScnRoot(MEMAllocator* allocator, IScnObjGather* gatherer, ScnObj** children, u32 maxChildren, u32 lightCount,
            u32 lightSetCount, LightObj* lights, AmbLightObj* ambientLights, LightSetData* lightSets);
    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual ~ScnRoot();

    Camera GetCamera(int index);
    Camera GetCurrentCamera();
    void SetCurrentCamera(int index);
    Fog GetFog(int index);
    LightSet GetLightSet(int index);
    // Changes how all the models are drawn
    void ForceDrawMode(bool isForced, ResMdlDrawMode mode);

    // For each picture, in this order
    void UpdateFrame();
    void CalcWorld();
    void CalcVtx();
    void CalcMaterial();
    void CalcView();
    void GatherDrawScnObj();
    void ZSort();
    void DrawOpa();
    void DrawXlu();

    u32 TestScnRootFlag(ScnRootFlag flag) const { return (rootFlags_ & flag) != 0; }
    void SetScnRootFlag(ScnRootFlag flag, u32 isSet) {
        if (isSet) {
            rootFlags_ |= flag;
        } else {
            rootFlags_ &= ~flag;
        }
    }
    LightSetting& GetLightSetting() { return lightSetting_; }
    AnmScn* GetAnmScn() const { return animation_; }

private:
    void SetGlbSettings();
    void CalcAnmScn();

    IScnObjGather* gatherer_;
    ResMdlDrawMode drawMode_;
    u32 rootFlags_;
    u8 camera_;
    u8 unused_[3];
    CameraData cameras_[G3DState::CAMERA_COUNT];
    FogData fogs_[G3DState::FOG_COUNT];
    LightSetting lightSetting_;
    AnmScn* animation_;

    NW4R_G3D_TYPE_DECL(ScnRoot, ScnGroup);
};

// The objects to draw, in two lists. An object can be in both.
class ScnObjGather : public IScnObjGather {
public:
    ScnObjGather(ScnObj** opaque, ScnObj** translucent, u32 capacity);
    virtual ~ScnObjGather() {}

    virtual CullingStatus Add(ScnObj* object, bool isOpaque, bool isTranslucent);
    virtual void Clear() { opaqueCount_ = translucentCount_ = 0; }
    virtual void ZSort();
    virtual void Sort();
    virtual void Sort(LessThanFunc opaque, LessThanFunc translucent);
    virtual void DrawOpa(ResMdlDrawMode* mode);
    virtual void DrawXlu(ResMdlDrawMode* mode);
    virtual CheckStatus CheckScnObj(ScnObj* object);

protected:
    ScnObj** opaque_;
    ScnObj** translucent_;
    u32 capacity_;
    u32 opaqueCount_;
    u32 translucentCount_;
};

// A model of the scene.
class ScnMdlSimple : public ScnLeaf {
public:
    enum AnmObjType {
        ANMOBJTYPE_CHR,
        ANMOBJTYPE_VIS,
        ANMOBJTYPE_MATCLR,
        ANMOBJTYPE_TEXPAT,
        ANMOBJTYPE_TEXSRT,
        ANMOBJTYPE_SHP,
        ANMOBJTYPE_NOT_SPECIFIED,
    };

    enum ByteCodeType {
        BYTE_CODE_CALC,
        BYTE_CODE_MIX,
        BYTE_CODE_DRAW_OPA,
        BYTE_CODE_DRAW_XLU,
    };

    // With `size`, only calculates how much memory the model needs
    static ScnMdlSimple* Construct(MEMAllocator* allocator, u32* size, ResMdl model, int viewCount);

    ScnMdlSimple(MEMAllocator* allocator, ResMdl model, math::MTX34* worldMatrices, u32* worldMatrixAttributes,
                 math::MTX34* viewMatrices, math::MTX33* viewNormalMatrices, math::MTX34* viewTextureMatrices,
                 int viewCount, int viewMatrixCount);
    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual ~ScnMdlSimple();

    virtual bool SetScnObjOption(u32 option, u32 value);
    virtual bool GetScnObjOption(u32 option, u32* value) const;

    virtual bool SetAnmObj(AnmObj* animation, AnmObjType type);
    virtual bool RemoveAnmObj(AnmObj* animation);
    virtual AnmObj* RemoveAnmObj(AnmObjType type);
    virtual AnmObj* GetAnmObj(AnmObjType type);
    virtual const AnmObj* GetAnmObj(AnmObjType type) const;

    ResMdl GetResMdl() { return model_; }
    const ResMdl GetResMdl() const { return model_; }

    bool GetScnMtxPos(math::MTX34* transform, ScnObjMtxType type, u32 node) const;
    // The matrices of the current view
    math::MTX34* GetViewPosMtxArray();
    const math::MTX34* GetViewPosMtxArray() const;
    math::MTX33* GetViewNrmMtxArray();
    const math::MTX33* GetViewNrmMtxArray() const;
    math::MTX34* GetViewTexMtxArray();
    const math::MTX34* GetViewTexMtxArray() const;
    u32 GetNumViewMtx() const { return viewMatrixCount_; }
    ResMdlDrawMode GetDrawMode() const { return drawMode_; }

    // The commands of the model
    const u8* GetByteCode(ByteCodeType type) const;
    const u8* GetByteCodeCalc() { return calcCode_; }
    const u8* GetByteCodeMix() { return mixCode_; }
    const u8* GetByteCodeDrawOpa() { return opaqueCode_; }
    const u8* GetByteCodeDrawXlu() { return translucentCode_; }

    // The transform of each node, from the node to the world
    math::MTX34* GetWldMtxArray() { return worldMatrices_; }
    const math::MTX34* GetWldMtxArray() const { return worldMatrices_; }
    u32* GetWldMtxAttribArray() { return worldMatrixAttributes_; }

    AnmObjChr* GetAnmObjChr() { return nodeAnimation_; }
    AnmObjVis* GetAnmObjVis() { return visibilityAnimation_; }
    AnmObjMatClr* GetAnmObjMatClr() { return colorAnimation_; }
    AnmObjTexPat* GetAnmObjTexPat() { return textureAnimation_; }
    AnmObjTexSrt* GetAnmObjTexSrt() { return textureMatrixAnimation_; }
    void UpdateFrame();

    void SetScnMdlCallback(ICalcWorldCallback* callback) { nodeCallback_ = callback; }
    void SetScnMdlCallbackNodeID(u32 node) { callbackNode_ = node; }
    void EnableScnMdlCallbackTiming(Timing timing);
    void DisableScnMdlCallbackTiming(Timing timing);
    ICalcWorldCallback* GetScnMdlCallback() { return nodeCallback_; }
    u8 GetScnMdlCallbackTiming() const { return nodeCallbackTiming_; }
    u32 GetScnMdlCallbackNodeID() const { return callbackNode_; }

protected:
    enum {
        VIEW_MAX = 16,
        // How many matrices a model needs to have to go through the locked cache
        CACHE_MATRIX_MIN = 9,
        CACHE_MATRIX_MAX = 0x4000 / sizeof(math::MTX34),
    };

    enum ScnMdlSimpleFlag {
        FLAG_WORLD_IN_CACHE = 1 << 0, // The matrices of the nodes went to the memory without the normal cache
    };

    void CalcPosture(u32 param, const math::MTX34* parent);
    void GatherScnObj(u32 param, IScnObjGather* list);
    void CalcWorldTask(u32 param, const math::MTX34* parent);
    void CalcMatTask(u32 param, void* info);
    void CalcViewTask(u32 param, const math::MTX34* camera);
    void DrawOpaTask(u32 param, void* info);
    void DrawXluTask(u32 param, void* info);
    void UpdateFrameTask(u32 param, void* info) { UpdateFrame(); }

private:
    ResMdl model_;
    math::MTX34* worldMatrices_;
    u32* worldMatrixAttributes_;
    math::MTX34* viewMatrices_;
    math::MTX33* viewNormalMatrices_;
    math::MTX34* viewTextureMatrices_;
    u8 viewCount_;
    u8 view_;
    u16 viewMatrixCount_;
    u32 modelFlags_;
    const u8* calcCode_;
    const u8* mixCode_;
    const u8* opaqueCode_;
    const u8* translucentCode_;
    ResMdlDrawMode drawMode_;
    ICalcWorldCallback* nodeCallback_;
    u8 nodeCallbackTiming_;
    u8 nodeCallbackDeleteOption_;
    u16 callbackNode_;
    AnmObjChr* nodeAnimation_;
    AnmObjVis* visibilityAnimation_;
    AnmObjMatClr* colorAnimation_;
    AnmObjTexPat* textureAnimation_;
    AnmObjTexSrt* textureMatrixAnimation_;

    NW4R_G3D_TYPE_DECL(ScnMdlSimple, ScnLeaf);
};

// What to use in place of the parts of a model. NULL for the ones of the model.
struct DrawResMdlReplacement {
    enum {
        FLAG_NO_VERTICES = 1 << 0,
    };

    u32 flags;
    u8* visibilities; // Of the nodes
    ResTexObjData* textures;
    ResTlutObjData* palettes;
    ResTexSrtData* textureMatrices;
    ResChanData* channels;
    ResGenModeData* generationModes;
    ResMatMiscData* misc;
    ResPixDL* pixels;
    ResTevColorDL* colors;
    ResIndMtxAndScaleDL* indirectMatrices;
    ResTexCoordGenDL* coordinates;
    ResTevData* tevs;
    ResVtxPosData** positions;
    ResVtxNrmData** normals;
    ResVtxClrData** vertexColors;
};

// A model with its own copy of the parts that an animation or the game can change
class ScnMdl : public ScnMdlSimple {
public:
    // Which parts to copy
    enum BufferOption {
        BUFFER_RESTEXOBJ = 1 << 0,
        BUFFER_RESTLUTOBJ = 1 << 1,
        BUFFER_RESTEXSRT = 1 << 2,
        BUFFER_RESMATCHAN = 1 << 3,
        BUFFER_RESGENMODE = 1 << 4,
        BUFFER_RESMATMISC = 1 << 5,
        BUFFER_RESANMVIS = 1 << 6,
        BUFFER_RESMATPIX = 1 << 7,
        BUFFER_RESMATTEVCOLOR = 1 << 8,
        BUFFER_RESMATINDMTXSCALE = 1 << 9,
        BUFFER_RESMATTEXCOORDGEN = 1 << 10,
        BUFFER_RESTEV = 1 << 11,
        BUFFER_RESVTXPOS = 1 << 12,
        BUFFER_RESVTXNRM = 1 << 13,
        BUFFER_RESVTXCLR = 1 << 14,
        BUFFER_RESTORE_VERTICES = 1 << 24, // When an animation of the shapes leaves
    };

    enum ScnMdlOption {
        OPTION_REFRESH_VISIBILITY = 0x30001,
    };

    // The parts of a material that the model copied
    class CopiedMatAccess {
    public:
        CopiedMatAccess(ScnMdl* model, u32 material);

        bool IsValid() const { return model_ != NULL; }

        // `isChanged` tells the model to calculate the material again
        ResTexObj GetResTexObj(bool isChanged);
        ResTlutObj GetResTlutObj(bool isChanged);
        ResTexSrt GetResTexSrt(bool isChanged);
        ResMatPix GetResMatPix(bool isChanged);
        ResGenMode GetResGenMode(bool isChanged);
        ResMatTevColor GetResMatTevColor(bool isChanged);
        ResMatTexCoordGen GetResMatTexCoordGen(bool isChanged);
        ResTev GetResTev(bool isChanged);

    private:
        ScnMdl* model_;
        u32 material_;
        ResTexObj textures_;
        ResTlutObj palettes_;
        ResTexSrt textureMatrices_;
        ResMatChan channels_;
        ResGenMode generationMode_;
        ResMatMisc misc_;
        ResMatPix pixel_;
        ResMatTevColor colors_;
        ResMatIndMtxAndScale indirectMatrices_;
        ResMatTexCoordGen coordinates_;
        ResTev tev_;
    };

    // If a node is visible in this model
    class CopiedVisAccess {
    public:
        CopiedVisAccess(ScnMdl* model, u32 node);

        bool IsVisible() const;

    private:
        ScnMdl* model_;
        u32 node_;
        u8* visibility_;
    };

    static ScnMdl* Construct(MEMAllocator* allocator, u32* size, ResMdl model, u32 bufferOption, int viewCount);

    ScnMdl(MEMAllocator* allocator, ResMdl model, math::MTX34* worldMatrices, u32* worldMatrixAttributes,
           math::MTX34* viewMatrices, math::MTX33* viewNormalMatrices, math::MTX34* viewTextureMatrices, int viewCount,
           int viewMatrixCount, DrawResMdlReplacement* replacement, u32* dirtyMaterials, u32 bufferFlags);
    virtual void G3dProc(u32 task, u32 param, void* info);
    virtual ~ScnMdl();

    virtual bool SetScnObjOption(u32 option, u32 value);
    virtual bool GetScnObjOption(u32 option, u32* value) const;
    virtual bool SetAnmObj(AnmObj* animation, AnmObjType type);
    virtual bool RemoveAnmObj(AnmObj* animation);
    virtual AnmObj* RemoveAnmObj(AnmObjType type);
    virtual AnmObj* GetAnmObj(AnmObjType type);
    virtual const AnmObj* GetAnmObj(AnmObjType type) const;

    AnmObjShp* GetAnmObjShp() { return shapeAnimation_; }

    // These copy the parts of the model again
    void InitBuffer();
    void CleanMatBuffer(u32 material, u32 options);
    void CleanVisBuffer();

protected:
    void CalcWorldTask(u32 param, const math::MTX34* parent);
    void CalcMatTask(u32 param, void* info);
    void CalcVtxTask(u32 param, void* info);
    void DrawOpaTask(u32 param, void* info);
    void DrawXluTask(u32 param, void* info);

private:
    enum VisibilityFlag {
        VISIBILITY_DIRTY = 1 << 0,
        VISIBILITY_NO_REFRESH = 1 << 1,
    };

    enum ScnMdlBufferFlag {
        FLAG_RESTORE_VERTICES = 1 << 0,
    };

    bool IsVisBufferDirty() const { return visibilityFlags_ & VISIBILITY_DIRTY; }
    bool IsVisBufferRefreshNeeded() const { return !(visibilityFlags_ & VISIBILITY_NO_REFRESH); }
    void VisBufferDirty() { visibilityFlags_ |= VISIBILITY_DIRTY; }
    bool IsMatBufferDirty(u32 material, u32 option) const { return option & dirtyMaterials_[material]; }
    void MatBufferDirty(u32 material, u32 options) { dirtyMaterials_[material] |= options; }

    AnmObjShp* shapeAnimation_;
    u32 visibilityFlags_;
    u32* dirtyMaterials_; // The BufferOption of each material that an animation changed
    DrawResMdlReplacement replacement_;
    u32 bufferFlags_;

    NW4R_G3D_TYPE_DECL(ScnMdl, ScnMdlSimple);
};

namespace fastcast {
namespace detail {

// Every thread that uses G3D needs these registers. GQR6 has 5 fraction bits and GQR7 has 8.
inline void Init() {
    OSInitFastCast();
    OSSetGQR6(OS_GQR_TYPE_S16, 5);
    OSSetGQR7(OS_GQR_TYPE_S16, 8);
}

} // namespace detail
} // namespace fastcast
} // namespace g3d
} // namespace nw4r

#endif
