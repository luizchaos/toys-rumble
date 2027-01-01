#ifndef NW4R_G3D_RES_H
#define NW4R_G3D_RES_H

#include "nw4r/g3d.h"
#include "nw4r/ut_binary_file.h"
#include "revolution/gx/GXFifoPort.h"
#include "revolution/os/OSAddress.h"
#include "revolution/os/OSCache.h"

// The parts of the resource files that only the library uses

// A field of a command, with the "shift, width" names of GXRegs.h. The shift comes first, unlike in GX.
#define RES_GET_BITS(reg, shift, width) ((reg) >> (shift) & ((1 << (width)) - 1))
#define RES_GET(reg, field) RES_GET_BITS(reg, field)

namespace nw4r {
namespace g3d {

namespace DC {

inline void StoreRange(void* base, u32 size) {
    DCStoreRange(base, size);
}
inline void StoreRangeNoSync(void* base, u32 size) {
    DCStoreRangeNoSync(base, size);
}
inline void FlushRangeNoSync(void* base, u32 size) {
    DCFlushRangeNoSync(base, size);
}
inline void InvalidateRange(void* base, u32 size) {
    DCInvalidateRange(base, size);
}

} // namespace DC

namespace detail {

// The commands of the graphics chip in a display list
enum {
    CP_COMMAND_SIZE = 6,

    COMMAND_LOAD_CP = 0x08,
    COMMAND_LOAD_XF = 0x10,
    COMMAND_LOAD_BP = 0x61,

    CP_ARRAY_BASE = 0xA0,
    CP_ARRAY_STRIDE = 0xB0,
    BP_MASK = 0xFE,
};

inline u8 ResRead_u8(const u8* data) {
    return *data;
}
inline u32 ResRead_u32(const u8* data) {
    u32 value = ResRead_u8(data++) << 24;
    value |= ResRead_u8(data++) << 16;
    value |= ResRead_u8(data++) << 8;
    value |= ResRead_u8(data++) << 0;
    return value;
}

inline void ResWrite_u8(u8* data, u8 value) {
    *data = value;
}
inline void ResWrite_u16(u8* data, u16 value) {
    ResWrite_u8(data++, value >> 8);
    ResWrite_u8(data++, value >> 0);
}
inline void ResWrite_u32(u8* data, u32 value) {
    ResWrite_u8(data++, value >> 24);
    ResWrite_u8(data++, value >> 16);
    ResWrite_u8(data++, value >> 8);
    ResWrite_u8(data++, value >> 0);
}

inline void ResReadBPCmd(const u8* command, u32* value) {
    *value = ResRead_u32(command + 1);
}
inline void ResReadXFCmd(const u8* command, u32* value) {
    *value = ResRead_u32(command + 5);
}
void ResWriteBPCmd(u8* command, u32 value);
void ResWriteBPCmd(u8* command, u32 value, u32 mask);
void ResWriteCPCmd(u8* command, u8 address, u32 value);
void ResWriteXFCmd(u8* command, u16 address, u32 value);
void ResWriteSSMask(u8* command, u32 mask);

void Copy32ByteBlocks(void* target, const void* source, u32 size);
void ZeroMemory32ByteBlocks(void* target, u32 size);
void ZeroMemory16ByteBlocks(void* target, u32 size);

} // namespace detail

inline void GXFastCallDisplayList(const void* list, u32 size) {
    GX_PUT8(0x40);
    GX_PUT32((u32)list);
    GX_PUT32(size);
}

// A display list in a file
struct ResTagDLData {
    u32 bufferSize;
    u32 commandSize;
    s32 offset;
};

class ResTagDL : public ResCommon<ResTagDLData> {
public:
    explicit ResTagDL(void* data) : ResCommon<ResTagDLData>(data) {}

    u32 GetCmdSize() const { return ref().commandSize; }
    u8* GetDL() { return const_cast<u8*>(GetPointer<u8>(ref().offset)); }
    const u8* GetDL() const { return GetPointer<u8>(ref().offset); }
};

struct ResVtxPosData {
    u32 size;
    s32 modelOffset;
    s32 arrayOffset;
    s32 nameOffset;
    u32 id;
    GXCompCnt componentCount;
    GXCompType componentType;
    u8 fraction;
    u8 stride;
    u16 count;
    math::_VEC3 min;
    math::_VEC3 max;
};

// The vertex positions of a model
class ResVtxPos : public ResCommon<ResVtxPosData> {
public:
    explicit ResVtxPos(void* data = NULL) : ResCommon<ResVtxPosData>(data) {}

    void Init() { DCStore(false); }
    void SetArray();
    void GetArray(const void** base, u8* stride) const;
    void CopyTo(void* target) const;
    void DCStore(bool isSync);

    u32 GetID() const { return ref().id; }
    u16 GetCount() const { return ref().count; }
    u32 GetSize() const { return ref().size; }
    void* GetData() {
        ResVtxPosData& data = ref();
        if (data.arrayOffset != 0) {
            return reinterpret_cast<void*>(reinterpret_cast<u8*>(&data) + data.arrayOffset);
        }
        return NULL;
    }
    const void* GetData() const {
        const ResVtxPosData& data = ref();
        if (data.arrayOffset != 0) {
            return reinterpret_cast<const void*>(reinterpret_cast<const u8*>(&data) + data.arrayOffset);
        }
        return NULL;
    }
};

struct ResVtxNrmData {
    u32 size;
    s32 modelOffset;
    s32 arrayOffset;
    s32 nameOffset;
    u32 id;
    GXCompCnt componentCount;
    GXCompType componentType;
    u8 fraction;
    u8 stride;
    u16 count;
};

// The normals of a model
class ResVtxNrm : public ResCommon<ResVtxNrmData> {
public:
    explicit ResVtxNrm(void* data = NULL) : ResCommon<ResVtxNrmData>(data) {}

    void Init() { DCStore(false); }
    void SetArray();
    void GetArray(const void** base, u8* stride) const;
    void CopyTo(void* target) const;
    void DCStore(bool isSync);

    u32 GetID() const { return ref().id; }
    u16 GetCount() const { return ref().count; }
    u32 GetSize() const { return ref().size; }
    void* GetData() {
        ResVtxNrmData& data = ref();
        if (data.arrayOffset != 0) {
            return reinterpret_cast<void*>(reinterpret_cast<u8*>(&data) + data.arrayOffset);
        }
        return NULL;
    }
    const void* GetData() const {
        const ResVtxNrmData& data = ref();
        if (data.arrayOffset != 0) {
            return reinterpret_cast<const void*>(reinterpret_cast<const u8*>(&data) + data.arrayOffset);
        }
        return NULL;
    }
};

struct ResVtxClrData {
    u32 size;
    s32 modelOffset;
    s32 arrayOffset;
    s32 nameOffset;
    u32 id;
    GXCompCnt componentCount;
    GXCompType componentType;
    u8 stride;
    u8 unk1D;
    u16 count;
};

// The colors of a model
class ResVtxClr : public ResCommon<ResVtxClrData> {
public:
    explicit ResVtxClr(void* data = NULL) : ResCommon<ResVtxClrData>(data) {}

    void Init() { DCStore(false); }
    void SetArray(GXAttr attribute);
    void GetArray(const void** base, u8* stride) const;
    void CopyTo(void* target) const;
    void DCStore(bool isSync);

    u32 GetID() const { return ref().id; }
    u16 GetCount() const { return ref().count; }
    u32 GetSize() const { return ref().size; }
    void* GetData() {
        ResVtxClrData& data = ref();
        if (data.arrayOffset != 0) {
            return reinterpret_cast<void*>(reinterpret_cast<u8*>(&data) + data.arrayOffset);
        }
        return NULL;
    }
    const void* GetData() const {
        const ResVtxClrData& data = ref();
        if (data.arrayOffset != 0) {
            return reinterpret_cast<const void*>(reinterpret_cast<const u8*>(&data) + data.arrayOffset);
        }
        return NULL;
    }
};

struct ResVtxTexCoordData {
    u32 size;
    s32 modelOffset;
    s32 arrayOffset;
    s32 nameOffset;
    u32 id;
    GXCompCnt componentCount;
    GXCompType componentType;
    u8 fraction;
    u8 stride;
    u16 count;
    math::_VEC2 min;
    math::_VEC2 max;
};

// The texture coordinates of a model
class ResVtxTexCoord : public ResCommon<ResVtxTexCoordData> {
public:
    explicit ResVtxTexCoord(void* data = NULL) : ResCommon<ResVtxTexCoordData>(data) {}

    void Init() { DCStore(false); }
    void GetArray(const void** base, u8* stride) const;
    void DCStore(bool isSync);

    u32 GetSize() const { return ref().size; }
    void* GetData() {
        ResVtxTexCoordData& data = ref();
        if (data.arrayOffset != 0) {
            return reinterpret_cast<void*>(reinterpret_cast<u8*>(&data) + data.arrayOffset);
        }
        return NULL;
    }
    const void* GetData() const {
        const ResVtxTexCoordData& data = ref();
        if (data.arrayOffset != 0) {
            return reinterpret_cast<const void*>(reinterpret_cast<const u8*>(&data) + data.arrayOffset);
        }
        return NULL;
    }
};

struct ResVtxFurPosData {
    u32 size;
    s32 modelOffset;
    s32 arrayOffset;
    s32 nameOffset;
    u32 id;
    GXCompCnt componentCount;
    GXCompType componentType;
    u8 fraction;
    u8 stride;
    u16 count;
    u32 layerCount;
    u32 layerOffset;
};

// The positions of the layers of the fur of a model
class ResVtxFurPos : public ResCommon<ResVtxFurPosData> {
public:
    explicit ResVtxFurPos(void* data = NULL) : ResCommon<ResVtxFurPosData>(data) {}

    void Init() { DCStore(false); }
    void SetArray(u16 layer);
    void GetArray(const void** base, u8* stride) const;
    void DCStore(bool isSync);

    u32 GetSize() const { return ref().size; }
    void* GetData(int layer) {
        ResVtxFurPosData& data = ref();
        return (data.arrayOffset != 0 && layer < (int)data.layerCount && layer >= 0)
                   ? reinterpret_cast<void*>(reinterpret_cast<u8*>(&data) + data.arrayOffset + layer * data.layerOffset)
                   : NULL;
    }
};

struct ResVtxFurVecData {
    u32 size;
    s32 modelOffset;
    s32 arrayOffset;
    s32 nameOffset;
    u32 id;
    u16 count;
};

// The directions of the fur of a model
class ResVtxFurVec : public ResCommon<ResVtxFurVecData> {
public:
    explicit ResVtxFurVec(void* data = NULL) : ResCommon<ResVtxFurVecData>(data) {}

    void Init() { DCStore(false); }
    void GetArray(const void** base, u8* stride) const;
    void DCStore(bool isSync);

    u32 GetSize() const { return ref().size; }
    void* GetData() {
        ResVtxFurVecData& data = ref();
        if (data.arrayOffset != 0) {
            return reinterpret_cast<void*>(reinterpret_cast<u8*>(&data) + data.arrayOffset);
        }
        return NULL;
    }
    const void* GetData() const {
        const ResVtxFurVecData& data = ref();
        if (data.arrayOffset != 0) {
            return reinterpret_cast<const void*>(reinterpret_cast<const u8*>(&data) + data.arrayOffset);
        }
        return NULL;
    }
};

// The commands before the triangles of a shape
struct ResPrePrimDL {
    u8 cullMode[10];
    u8 vertexDescriptors[21];
    u8 unk1F;
    u8 vertexFormats[detail::CP_COMMAND_SIZE * 3];
    u8 arrays[GX_POS_MTX_ARRAY - GX_VA_POS][detail::CP_COMMAND_SIZE * 2];
    u8 unkC2[0xE0 - 0xC2];
};

class ResShpPrePrim : public ResCommon<ResPrePrimDL> {
public:
    explicit ResShpPrePrim(void* data) : ResCommon<ResPrePrimDL>(data) {}

    void DCStore(bool isSync);
};

// The vertex format of a shape, to load it only when it changes
struct ResCacheVtxDescv {
    u32 registers[3];

    void Clear() { registers[0] = registers[1] = registers[2] = 0; }
    bool operator==(const ResCacheVtxDescv& other) const {
        return registers[0] == other.registers[0] && registers[1] == other.registers[1] &&
               registers[2] == other.registers[2];
    }
};

struct ResShpData {
    enum {
        MATRIX_INDEX_ENVELOPE = 1 << 31, // The vertices follow several nodes
    };
    enum {
        FLAG_ENVELOPE = 1 << 0,
        FLAG_INVISIBLE = 1 << 1,
    };

    u32 size;
    s32 modelOffset;
    s32 matrixIndex;
    ResCacheVtxDescv descriptorCache;
    ResTagDLData prePrimitives;
    ResTagDLData primitives;
    u32 attributes;
    u32 flags;
    s32 nameOffset;
    u32 id;
    u32 vertexCount;
    u32 polygonCount;
    s16 positionId; // The ones that the shape does not have are -1
    s16 normalId;
    s16 colorIds[GX_VA_TEX0 - GX_VA_CLR0];
    s16 texCoordIds[GX_POS_MTX_ARRAY - GX_VA_TEX0];
    s16 furVectorId;
    s16 furPositionId;
    s32 matricesOffset;
};

// The triangles of a model that use one material
class ResShp : public ResCommon<ResShpData> {
public:
    explicit ResShp(void* data = NULL) : ResCommon<ResShpData>(data) {}

    void Init();
    void Terminate();

    ResMdl GetParent() const;
    ResVtxPos GetResVtxPos() const;
    ResVtxNrm GetResVtxNrm() const;
    ResVtxClr GetResVtxClr(u32 index) const;
    ResVtxTexCoord GetResVtxTexCoord(u32 index) const;
    ResVtxFurPos GetResVtxFurPos() const;

    bool IsVisible() const { return !(ref().flags & ResShpData::FLAG_INVISIBLE); }
    bool ExistVtxDesc(GXAttr attribute) const { return ref().attributes & (1 << attribute); }
    void GXSetArray(GXAttr attribute, const void* base, u8 stride);
    void DisableSetArray(GXAttr attribute);
    void CallPrePrimitiveDisplayList(bool isSync, bool isSameCache) const;
    void CallPrimitiveDisplayList(bool isSync) const;
    void DCStore(bool isSync);

    ResTagDL GetPrePrimDLTag() { return ResTagDL(&ref().prePrimitives); }
    ResTagDL GetPrePrimDLTag() const { return ResTagDL(const_cast<ResTagDLData*>(&ref().prePrimitives)); }
    ResTagDL GetPrimDLTag() { return ResTagDL(&ref().primitives); }
    ResTagDL GetPrimDLTag() const { return ResTagDL(const_cast<ResTagDLData*>(&ref().primitives)); }
    ResShpPrePrim GetResShpPrePrim() { return ResShpPrePrim(GetPrePrimDLTag().GetDL()); }
};

// The materials that use a texture
struct ResTexPlttInfoOffsetData {
    u32 size;
    u32 unk4;
    s32 offsets[1];
};

class ResTexPlttInfoOffset : public ResCommon<ResTexPlttInfoOffsetData> {
public:
    explicit ResTexPlttInfoOffset(void* data) : ResCommon<ResTexPlttInfoOffsetData>(data) {}
};

struct ResFileData {
    ut::BinaryFileHeader header;
    ResBlockHeaderData blockHeader;
    ResDicData kinds;
};

} // namespace g3d
} // namespace nw4r

#endif
