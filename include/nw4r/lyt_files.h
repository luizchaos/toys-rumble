#ifndef NW4R_LYT_FILES_H
#define NW4R_LYT_FILES_H

#include "nw4r/math.h"
#include "revolution/gx.h"
#include "types.h"

// The layout files (.brlyt) and the animation files (.brlan). Both are a header and a list of blocks. The offsets
// start at the structure that has them, unless a comment says another thing.

namespace nw4r {
namespace lyt {

struct Size {
    Size() : width(0.0f), height(0.0f) {}
    Size(float width, float height) : width(width), height(height) {}
    Size(const Size& other) : width(other.width), height(other.height) {}

    float width;
    float height;
};

inline bool operator==(const Size& a, const Size& b) {
    return a.width == b.width && a.height == b.height;
}

namespace detail {

template <typename T> inline const T* AtOffset(const void* base, unsigned int offset) {
    return reinterpret_cast<const T*>(reinterpret_cast<u32>(base) + offset);
}

template <typename T> inline T* AtOffset(void* base, unsigned int offset) {
    return reinterpret_cast<T*>(reinterpret_cast<u32>(base) + offset);
}

} // namespace detail

// Some panes that animate the same way as another one
struct AnimationShareInfo {
    const char* GetSrcPaneName() const { return sourcePane; }
    const char* GetTargetGroupName() const { return targetGroup; }

    char sourcePane[17];
    char targetGroup[17];
    u8 padding[2];
};

struct AnimationGroupRef {
    const char* GetName() const { return name; }

    char name[17];
    u8 flags;
    u8 padding[2];
};

namespace res {

struct BinaryFileHeader {
    char signature[4];
    u16 byteOrder;
    u16 version;
    u32 fileSize;
    u16 headerSize;
    u16 blockCount;
};

struct DataBlockHeader {
    u32 kind; // 4 letters
    u32 size;
};

struct Layout {
    DataBlockHeader header;
    u8 originType;
    u8 padding[3];
    Size size;
};

// Followed by the names of the panes, with 16 letters each one
struct Group {
    DataBlockHeader header;
    char name[16];
    u16 paneCount;
    u8 padding[2];
};

struct ExtUserDataList {
    DataBlockHeader header;
    u16 count;
    u8 padding[2];
};

// A value that the designer of the layout wrote in a pane
struct ExtUserData {
    enum Type {
        TYPE_STRING,
        TYPE_INT,
        TYPE_FLOAT,
    };

    u32 nameOffset;
    u32 dataOffset;
    u16 count;
    u8 type;
    u8 padding;

    const char* GetName() const {
        return nameOffset != 0 ? reinterpret_cast<const char*>(this) + nameOffset : NULL;
    }
    Type GetType() const { return static_cast<Type>(type); }
    const s32* GetIntArray() const {
        return reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(this) + dataOffset);
    }
};

// The lists of files and materials. Followed by `count` offsets or items.

struct TextureList {
    DataBlockHeader header;
    u16 count;
    u8 padding[2];
};

// The offsets of the names start after the list
struct Texture {
    u32 nameOffset;
    u8 type;
    u8 padding[3];
};

struct FontList {
    DataBlockHeader header;
    u16 count;
    u8 padding[2];
};

struct Font {
    u32 nameOffset;
    u8 type;
    u8 padding[3];
};

struct MaterialList {
    DataBlockHeader header;
    u16 count;
    u8 padding[2];
};

// A texture of a material
struct TexMap {
    GXTexWrapMode GetWrapModeS() const { return static_cast<GXTexWrapMode>(wrapFilterS & 3); }
    GXTexWrapMode GetWrapModeT() const { return static_cast<GXTexWrapMode>(wrapFilterT & 3); }
    GXTexFilter GetMinFilter() const {
        u8 bits = (wrapFilterS >> 2) & 7;
        return static_cast<GXTexFilter>((bits + 1) & 7);
    }
    GXTexFilter GetMagFilter() const {
        u8 bits = (wrapFilterT >> 2) & 1;
        return static_cast<GXTexFilter>((bits + 1) & 1);
    }

    u16 texture;
    u8 wrapFilterS;
    u8 wrapFilterT;
};

// How many parts of each type a material has
struct MaterialResourceNum {
    u8 GetTexMapNum() const { return (bits >> 0) & 0xF; }
    u8 GetTexSRTNum() const { return (bits >> 4) & 0xF; }
    u8 GetTexCoordGenNum() const { return (bits >> 8) & 0xF; }
    bool HasTevSwapTable() const { return (bits >> 12) & 1; }
    u8 GetIndTexSRTNum() const { return (bits >> 13) & 3; }
    u8 GetIndTexStageNum() const { return (bits >> 15) & 7; }
    u8 GetTevStageNum() const { return (bits >> 18) & 0x1F; }
    bool HasAlphaCompare() const { return (bits >> 23) & 1; }
    bool HasBlendMode() const { return (bits >> 24) & 1; }
    u8 GetChanCtrlNum() const { return (bits >> 25) & 1; }
    u8 GetMatColNum() const { return (bits >> 27) & 1; }

    u32 bits;
};

struct Material {
    char name[20];
    GXColorS10 tevColors[3];
    GXColor tevKColors[4];
    MaterialResourceNum counts;
};

struct Pane {
    DataBlockHeader header;
    u8 flags;
    u8 basePosition;
    u8 alpha;
    u8 padding;
    char name[16];
    char userData[8];
    math::VEC3 translation;
    math::VEC3 rotation;
    math::VEC2 scale;
    Size size;
};

struct Bounding : Pane {};

struct Picture : Pane {
    u32 vertexColors[4];
    u16 material;
    u8 texCoordCount;
    u8 padding2;
};

struct TextBox : Pane {
    u16 bufferSize; // In bytes, like the next one
    u16 textSize;
    u16 material;
    u16 font;
    u8 textPosition;
    u8 textAlignment;
    u8 padding2[2];
    u32 textOffset;
    u32 textColors[2];
    Size fontSize;
    float charSpace;
    float lineSpace;
};

// How much the content of a window goes over its frame
struct InflationLRTB {
    float left;
    float right;
    float top;
    float bottom;
};

struct Window : Pane {
    InflationLRTB inflation;
    u8 frameCount;
    u8 padding2[3];
    u32 contentOffset;
    u32 frameTableOffset;
};

struct WindowContent {
    u32 vertexColors[4];
    u16 material;
    u8 texCoordCount;
    u8 padding;
};

struct WindowFrame {
    u16 material;
    u8 textureFlip;
    u8 padding;
};

// The curves of an animation: a list of contents, one for each pane or material. Each content has one information for
// each kind of value, and each information has one target for each value.
struct AnimationBlock {
    DataBlockHeader header;
    u16 frameSize;
    u8 isLoop;
    u8 padding;
    u16 fileCount;
    u16 contentCount;
    u32 contentTableOffset;
};

struct AnimationTagBlock {
    DataBlockHeader header;
    u16 order;
    u16 groupCount;
    u32 nameOffset;
    u32 groupsOffset;
    u16 startFrame;
    u16 endFrame;
    u8 flags;
    u8 padding[3];
};

struct AnimationShareBlock {
    DataBlockHeader header;
    u32 infoOffset;
    u16 count;
    u8 padding[2];
};

struct AnimationContent {
    enum Type {
        TYPE_PANE,
        TYPE_MATERIAL,
    };

    char name[20];
    u8 infoCount;
    u8 type;
    u8 padding[2];
};

struct AnimationInfo {
    u32 kind;
    u8 targetCount;
    u8 padding[3];
};

struct AnimationTarget {
    u8 id;
    u8 target;
    u8 curveType;
    u8 padding;
    u16 keyCount;
    u8 padding2[2];
    u32 keysOffset;
};

struct HermiteKey {
    float frame;
    float value;
    float slope;
};

struct StepKey {
    float frame;
    u16 value;
    u16 padding;
};

} // namespace res

class ResourceAccessor;

// The blocks that the panes of a file need
struct ResBlockSet {
    const res::TextureList* textures;
    const res::FontList* fonts;
    const res::MaterialList* materials;
    ResourceAccessor* accessor;
};

} // namespace lyt
} // namespace nw4r

#endif
