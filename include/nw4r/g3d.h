#ifndef NW4R_G3D_H
#define NW4R_G3D_H

#include "nw4r/math.h"
#include "revolution/gx.h"
#include "revolution/mem.h"
#include "revolution/os/OSFastCast.h"
#include <stddef.h>

namespace nw4r {
namespace g3d {

namespace detail {

inline void* AllocFromAllocator(MEMAllocator* allocator, u32 size) {
    return MEMAllocFromAllocator(allocator, size);
}

} // namespace detail

class G3DState {
public:
    enum {
        INVALIDATE_ALL = 0x7FF,
    };

    static GXRenderModeObj* GetRenderModeObj();

    // The library skips commands that would not change anything. Call this after using GX without the library.
    static void Invalidate(u32 what = INVALIDATE_ALL);
};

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
    };

    u32 flags;
    math::VEC3 scale;
    math::VEC3 rotation;
    math::MTX34 transform;
};

struct ResNodeData {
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
class ResNode {
public:
    explicit ResNode(const void* data) : data_(static_cast<const ResNodeData*>(data)) {}

    bool IsValid() const { return data_ != NULL; }
    const ResNodeData& ref() const { return *data_; }

    ResNode GetParentNode() const { return FromOffset(ref().parentOffset); }
    u32 GetMtxID() const { return IsValid() ? data_->matrixId : 0; }

    void PatchChrAnmResult(ChrAnmResult* result) const;

private:
    ResNode FromOffset(s32 offset) const {
        if (offset != 0) {
            return ResNode(reinterpret_cast<const u8*>(data_) + offset);
        }
        return ResNode(NULL);
    }

    const ResNodeData* data_;
};

struct ResMdlData;

// A model of a resource file
class ResMdl {
public:
    explicit ResMdl(ResMdlData* data) : data_(data) {}

    bool IsValid() const { return data_ != NULL; }
    ResNode GetResNode(int index) const;
    u32 GetResNodeNumEntries() const;

private:
    ResMdlData* data_;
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
        G3DPROC_CHILD_DETACHED = 0x10001,
        G3DPROC_ATTACH_PARENT = 0x10002,
        G3DPROC_DETACH_PARENT = 0x10003,
    };

    G3dObj(MEMAllocator* allocator, G3dObj* parent) : parent_(parent), allocator_(allocator) {}

    virtual bool IsDerivedFrom(TypeObj type) const { return type == GetTypeObjStatic(); }
    virtual void G3dProc(u32 task, u32 param, void* info) = 0; // Receives the messages of the library
    virtual ~G3dObj();
    virtual const TypeObj GetTypeObj() const { return TypeObj(TYPE_NAME); }
    virtual const char* GetTypeName() const { return GetTypeObj().GetTypeName(); }

    static const TypeObj GetTypeObjStatic() { return TypeObj(TYPE_NAME); }

    void SetParent(G3dObj* parent) { parent_ = parent; }

    static void* Alloc(MEMAllocator* allocator, u32 size) { return detail::AllocFromAllocator(allocator, size); }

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
        FLAG_ANM_BOUND = 1 << 2,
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

private:
    u32 flags_;

    NW4R_G3D_TYPE_DECL(AnmObj, G3dObj);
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
    virtual const ChrAnmResult* GetResult(ChrAnmResult* result, u32 node) = 0;

    virtual AnmObjChrRes* Attach(int index, AnmObjChrRes* animation);
    virtual AnmObjChrRes* Detach(int index);
    virtual void DetachAll();
    virtual void SetWeight(int index, float weight);
    virtual float GetWeight(int index) const;

    // For one node. BIND_PARTIAL includes the ones below it.
    virtual bool Bind(const ResMdl model, u32 node, BindOption option) = 0;
    virtual void Release(const ResMdl model, u32 node, BindOption option) = 0;

    bool TestDefined(u32 node) const;

protected:
    enum {
        BINDING_UNDEFINED = 1 << 15,
    };

    int bindingCount_;
    u16* const binding_; // The node of the animation for each node of the model

    NW4R_G3D_TYPE_DECL(AnmObjChr, AnmObj);
};

// A model on the screen. Incomplete: only what the game code uses so far.
class ScnMdlSimple {
public:
    // The transform of each node, from the node to the world
    const math::MTX34* GetWldMtxArray() const { return worldMatrices_; }

private:
    u8 unknown_[0xEC];
    math::MTX34* worldMatrices_;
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
