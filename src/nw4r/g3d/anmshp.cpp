#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

NW4R_G3D_TYPE_DEF(AnmObjShp);
NW4R_G3D_TYPE_DEF(AnmObjShpNode);
NW4R_G3D_TYPE_DEF(AnmObjShpRes);

AnmObjShp::AnmObjShp(MEMAllocator* allocator, u16* binding, int bindingCount)
    : AnmObj(allocator, NULL), bindingCount_(bindingCount), binding_(binding) {
    Release();
}

bool AnmObjShp::TestExistence(u32 index) const {
    return !(binding_[index] & (BINDING_UNDEFINED | BINDING_INVALID));
}

bool AnmObjShp::TestDefined(u32 index) const {
    return !(binding_[index] & BINDING_UNDEFINED);
}

void AnmObjShp::Release() {
    for (int i = 0; i < bindingCount_; i++) {
        binding_[i] = BINDING_UNDEFINED;
    }
    SetAnmFlag(FLAG_ANM_BOUND, false);
}

AnmObjShpRes* AnmObjShp::Attach(int index, AnmObjShpRes* animation) {
    return NULL;
}

AnmObjShpRes* AnmObjShp::Detach(int index) {
    return NULL;
}

void AnmObjShp::SetWeight(int index, float weight) {}

float AnmObjShp::GetWeight(int index) const {
    return 0.0f;
}

void AnmObjShp::DetachAll() {}

AnmObjShpNode::AnmObjShpNode(MEMAllocator* allocator, u16* binding, int bindingCount, AnmObjShpRes** children,
                             int childCount)
    : AnmObjShp(allocator, binding, bindingCount), childCount_(childCount), children_(children) {
    for (int i = 0; i < childCount_; i++) {
        children_[i] = NULL;
    }
}

AnmObjShpNode::~AnmObjShpNode() {
    DetachAll();
}

AnmObjShpRes* AnmObjShpNode::Attach(int index, AnmObjShpRes* animation) {
    AnmObjShpRes* old = Detach(index);
    bool isUsed = false;
    for (u32 i = 0; i < bindingCount_; i++) {
        if (!animation->TestDefined(i)) {
            continue;
        }
        isUsed = true;
        binding_[i] = 0;
    }
    if (isUsed) {
        SetAnmFlag(FLAG_ANM_BOUND, true);
    }
    children_[index] = animation;
    animation->G3dProc(G3DPROC_ATTACH_PARENT, 0, this);
    return old;
}

AnmObjShpRes* AnmObjShpNode::Detach(int index) {
    AnmObjShpRes* old = children_[index];
    if (old != NULL) {
        old->G3dProc(G3DPROC_DETACH_PARENT, 0, this);
        children_[index] = NULL;

        bool isUsed = false;
        for (u32 i = 0; i < bindingCount_; i++) {
            u16 binding = BINDING_UNDEFINED;
            for (int j = 0; j < childCount_; j++) {
                AnmObjShpRes* child = children_[j];
                if (child == NULL || !child->TestDefined(i)) {
                    continue;
                }
                isUsed = true;
                binding = 0;
                break;
            }
            binding_[i] = binding;
        }
        if (!isUsed) {
            SetAnmFlag(FLAG_ANM_BOUND, false);
        }
    }
    return old;
}

void AnmObjShpNode::DetachAll() {
    for (int i = 0; i < childCount_; i++) {
        Detach(i);
    }
}

void AnmObjShpNode::UpdateFrame() {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->UpdateFrame();
        }
    }
}

void AnmObjShpNode::SetFrame(float frame) {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->SetFrame(frame);
        }
    }
}

float AnmObjShpNode::GetFrame() const {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            return children_[i]->GetFrame();
        }
    }
    return 0.0f;
}

void AnmObjShpNode::SetUpdateRate(float rate) {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->SetUpdateRate(rate);
        }
    }
}

float AnmObjShpNode::GetUpdateRate() const {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            return children_[i]->GetUpdateRate();
        }
    }
    return 1.0f;
}

bool AnmObjShpNode::Bind(const ResMdl model) {
    bool isBound = false;
    for (int i = 0; i < childCount_; i++) {
        AnmObjShpRes* child = children_[i];
        if (child == NULL) {
            continue;
        }
        bool isChildBound = child->Bind(model);
        isBound = isBound || isChildBound;
        for (u32 j = 0; j < bindingCount_; j++) {
            if (child->TestDefined(j)) {
                binding_[j] = 0;
            }
        }
    }
    SetAnmFlag(FLAG_ANM_BOUND, true);
    return isBound;
}

void AnmObjShpNode::Release() {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->Release();
        }
    }
    AnmObjShp::Release();
}

void AnmObjShpNode::G3dProc(u32 task, u32 param, void* info) {
    switch (task) {
    case G3DPROC_CHILD_DETACHED: {
        for (int i = 0; i < childCount_; i++) {
            if (children_[i] == info) {
                Detach(i);
                return;
            }
        }
        break;
    }
    case G3DPROC_DETACH_PARENT: {
        SetParent(NULL);
        break;
    }
    case G3DPROC_ATTACH_PARENT: {
        SetParent(static_cast<G3dObj*>(info));
        break;
    }
    }
}

AnmObjShpRes* AnmObjShpRes::Construct(MEMAllocator* allocator, u32* size, ResAnmShp animation, ResMdl model,
                                      bool cache) {
    if (!animation.IsValid() || !model.IsValid()) {
        return NULL;
    }
    int shapeCount = animation.GetShapeAnmNumEntries();
    int partCount = model.GetResVtxPosNumEntries();
    int bindingCount = partCount;
    int vertexCount = animation.GetNumVtxNames();
    int cacheCount = cache ? shapeCount : 0;
    u32 bindingSize = bindingCount * sizeof(u16);
    u32 verticesSize = vertexCount * sizeof(ShpAnmVtxSet);
    u32 cacheSize = cacheCount * sizeof(ShpAnmResult);
    u32 bindingOffset = ut::RoundUp<u32>(sizeof(AnmObjShpRes), 2);
    u32 verticesOffset = ut::RoundUp<u32>(bindingOffset + bindingSize, 4);
    u32 cacheOffset = ut::RoundUp<u32>(verticesOffset + verticesSize, 4);
    u32 total = ut::RoundUp<u32>(cacheOffset + cacheSize, 4);
    if (size != NULL) {
        *size = total;
    }
    if (allocator == NULL) {
        return NULL;
    }
    u8* memory = reinterpret_cast<u8*>(Alloc(allocator, total));
    if (memory == NULL) {
        return NULL;
    }
    u16* const bindingBuffer = reinterpret_cast<u16*>(memory + bindingOffset);
    ShpAnmVtxSet* const verticesBuffer = reinterpret_cast<ShpAnmVtxSet*>(memory + verticesOffset);
    ShpAnmResult* const cacheBuffer = reinterpret_cast<ShpAnmResult*>(memory + cacheOffset);
    return new (memory) AnmObjShpRes(allocator, animation, bindingBuffer, verticesBuffer, bindingCount,
                                     cacheSize != 0 ? cacheBuffer : NULL);
}

AnmObjShpRes::AnmObjShpRes(MEMAllocator* allocator, ResAnmShp animation, u16* binding, ShpAnmVtxSet* vertices,
                           int bindingCount, ShpAnmResult* cache)
    : AnmObjShp(allocator, binding, bindingCount),
      FrameCtrl(0.0f, animation.GetNumFrame(), GetAnmPlayPolicy(animation.GetAnmPolicy())),
      animation_(animation),
      vertices_(vertices),
      cache_(cache) {
    if (cache_ != NULL) {
        UpdateCache();
    }
}

void AnmObjShpRes::SetFrame(float frame) {
    SetFrm(frame);
    if (cache_ != NULL) {
        UpdateCache();
    }
}

float AnmObjShpRes::GetFrame() const {
    return GetFrm();
}

void AnmObjShpRes::SetUpdateRate(float rate) {
    SetRate(rate);
    if (rate == 0.0f && cache_ != NULL) {
        UpdateCache();
    }
}

float AnmObjShpRes::GetUpdateRate() const {
    return GetRate();
}

void AnmObjShpRes::UpdateFrame() {
    if (GetRate() != 0.0f) {
        UpdateFrm();
        if (cache_ != NULL) {
            UpdateCache();
        }
    }
}

bool AnmObjShpRes::Bind(const ResMdl model) {
    bool isBound = false;
    u32 count = animation_.GetShapeAnmNumEntries();
    for (u16 i = 0; i < count; i++) {
        const ResAnmShpShapeData* data = animation_.GetShapeAnm(i);
        ResName name(detail::AddOffset(data, data->nameOffset - 4));
        ResVtxPos positions = model.GetResVtxPos(name);
        if (!positions.IsValid()) {
            continue;
        }
        binding_[positions.GetID()] = i;
        isBound = true;
    }

    int nameCount = animation_.GetNumVtxNames();
    const s32* names = animation_.GetVtxNameArray();
    for (int i = 0; i < nameCount; i++) {
        ShpAnmVtxSet& vertices = vertices_[i];
        s32 offset = names[i];
        ResName name = ResName((char*)names + offset - sizeof(u32));
        vertices.positions = model.GetResVtxPos(name);
        vertices.normals = model.GetResVtxNrm(name);
        vertices.colors = model.GetResVtxClr(name);
    }

    SetAnmFlag(FLAG_ANM_BOUND, true);
    return isBound;
}

const ShpAnmResult* AnmObjShpRes::GetResult(ShpAnmResult* result, u32 index) {
    u32 id = binding_[index];
    if (id & (BINDING_UNDEFINED | BINDING_INVALID)) {
        result->flags = 0;
        return result;
    }
    if (cache_ != NULL) {
        return &cache_[id];
    }
    animation_.GetAnmResult(result, id, GetFrm(), vertices_);
    return result;
}

void AnmObjShpRes::UpdateCache() {
    float frame = GetFrm();
    for (u32 i = 0; i < bindingCount_; i++) {
        u16 binding = binding_[i];
        if (!(binding & BINDING_UNDEFINED)) {
            u32 id = binding & BINDING_ID_MASK;
            animation_.GetAnmResult(&cache_[id], id, frame, vertices_);
        }
    }
}

void AnmObjShpRes::G3dProc(u32 task, u32 param, void* info) {
    switch (task) {
    case G3DPROC_UPDATEFRAME: {
        UpdateFrame();
        break;
    }
    case G3DPROC_DETACH_PARENT: {
        SetParent(NULL);
        break;
    }
    case G3DPROC_ATTACH_PARENT: {
        SetParent(static_cast<G3dObj*>(info));
        break;
    }
    }
}

} // namespace g3d
} // namespace nw4r
