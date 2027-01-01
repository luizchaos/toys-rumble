#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

NW4R_G3D_TYPE_DEF(AnmObjVis);
NW4R_G3D_TYPE_DEF(AnmObjVisNode);
NW4R_G3D_TYPE_DEF(AnmObjVisOR);
NW4R_G3D_TYPE_DEF(AnmObjVisRes);

AnmObjVis::AnmObjVis(MEMAllocator* allocator, u16* binding, int bindingCount)
    : AnmObj(allocator, NULL), bindingCount_(bindingCount), binding_(binding) {
    Release();
}

bool AnmObjVis::TestExistence(u32 index) const {
    return !(binding_[index] & (BINDING_UNDEFINED | BINDING_INVALID));
}

bool AnmObjVis::TestDefined(u32 index) const {
    return !(binding_[index] & BINDING_UNDEFINED);
}

void AnmObjVis::Release() {
    for (int i = 0; i < bindingCount_; i++) {
        binding_[i] = BINDING_UNDEFINED;
    }
    SetAnmFlag(FLAG_ANM_BOUND, false);
}

AnmObjVisRes* AnmObjVis::Attach(int index, AnmObjVisRes* animation) {
    return NULL;
}

AnmObjVisRes* AnmObjVis::Detach(int index) {
    return NULL;
}

void AnmObjVis::DetachAll() {
    for (int i = 0; i < MAX_CHILDREN; i++) {
        Detach(i);
    }
}

void AnmObjVis::G3dProc(u32 task, u32 param, void* info) {
    switch (task) {
    case G3DPROC_UPDATEFRAME: {
        SetAnmFlag(FLAG_CACHE_OBSOLETE, true);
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

AnmObjVisNode::AnmObjVisNode(MEMAllocator* allocator, u16* binding, int bindingCount)
    : AnmObjVis(allocator, binding, bindingCount) {
    for (int i = 0; i < MAX_CHILDREN; i++) {
        children_[i] = NULL;
    }
}

AnmObjVisNode::~AnmObjVisNode() {
    DetachAll();
}

AnmObjVisRes* AnmObjVisNode::Attach(int index, AnmObjVisRes* animation) {
    AnmObjVisRes* old = Detach(index);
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

AnmObjVisRes* AnmObjVisNode::Detach(int index) {
    AnmObjVisRes* old = children_[index];
    if (old != NULL) {
        old->G3dProc(G3DPROC_DETACH_PARENT, 0, this);
        children_[index] = NULL;

        bool isUsed = false;
        for (u32 i = 0; i < bindingCount_; i++) {
            u16 binding = BINDING_UNDEFINED;
            for (int j = 0; j < MAX_CHILDREN; j++) {
                AnmObjVisRes* child = children_[j];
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

void AnmObjVisNode::UpdateFrame() {
    for (int i = 0; i < MAX_CHILDREN; i++) {
        if (children_[i] != NULL) {
            children_[i]->UpdateFrame();
        }
    }
}

void AnmObjVisNode::SetFrame(float frame) {
    for (int i = 0; i < MAX_CHILDREN; i++) {
        if (children_[i] != NULL) {
            children_[i]->SetFrame(frame);
        }
    }
}

float AnmObjVisNode::GetFrame() const {
    for (int i = 0; i < MAX_CHILDREN; i++) {
        if (children_[i] != NULL) {
            return children_[i]->GetFrame();
        }
    }
    return 0.0f;
}

void AnmObjVisNode::SetUpdateRate(float rate) {
    for (int i = 0; i < MAX_CHILDREN; i++) {
        if (children_[i] != NULL) {
            children_[i]->SetUpdateRate(rate);
        }
    }
}

float AnmObjVisNode::GetUpdateRate() const {
    for (int i = 0; i < MAX_CHILDREN; i++) {
        if (children_[i] != NULL) {
            return children_[i]->GetUpdateRate();
        }
    }
    return 1.0f;
}

bool AnmObjVisNode::Bind(ResMdl model) {
    bool isBound = false;
    for (int i = 0; i < MAX_CHILDREN; i++) {
        AnmObjVisRes* child = children_[i];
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

void AnmObjVisNode::Release() {
    for (int i = 0; i < MAX_CHILDREN; i++) {
        if (children_[i] != NULL) {
            children_[i]->Release();
        }
    }
    AnmObjVis::Release();
}

void AnmObjVisNode::G3dProc(u32 task, u32 param, void* info) {
    switch (task) {
    case G3DPROC_CHILD_DETACHED: {
        for (int i = 0; i < MAX_CHILDREN; i++) {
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

AnmObjVisOR* AnmObjVisOR::Construct(MEMAllocator* allocator, u32* size, ResMdl model) {
    if (!model.IsValid()) {
        return NULL;
    }
    u32 nodeCount = model.GetResNodeNumEntries();
    int bindingCount = nodeCount;
    u32 bindingSize = bindingCount * sizeof(u16);
    u32 total = bindingSize + sizeof(AnmObjVisOR);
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
    u16* binding = reinterpret_cast<u16*>(memory + sizeof(AnmObjVisOR));
    AnmObjVisOR* object = new (memory) AnmObjVisOR(allocator, binding, bindingCount);
    return object;
}

bool AnmObjVisOR::GetResult(u32 index) {
    for (int i = 0; i < MAX_CHILDREN; i++) {
        AnmObjVisRes* child = children_[i];
        if (child == NULL || !child->TestExistence(index)) {
            continue;
        }
        if (!child->GetResult(index)) {
            return false;
        }
    }
    return true;
}

AnmObjVisRes* AnmObjVisRes::Construct(MEMAllocator* allocator, u32* size, ResAnmVis animation, ResMdl model) {
    if (!animation.IsValid() || !model.IsValid()) {
        return NULL;
    }
    u32 nodeCount = model.GetResNodeNumEntries();
    int bindingCount = nodeCount;
    u32 bindingSize = bindingCount * sizeof(u16);
    u32 total = bindingSize + sizeof(AnmObjVisRes);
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
    u16* binding = reinterpret_cast<u16*>(memory + sizeof(AnmObjVisRes));
    AnmObjVisRes* object = new (memory) AnmObjVisRes(allocator, animation, binding, bindingCount);
    return object;
}

AnmObjVisRes::AnmObjVisRes(MEMAllocator* allocator, ResAnmVis animation, u16* binding, int bindingCount)
    : AnmObjVis(allocator, binding, bindingCount),
      FrameCtrl(0.0f, animation.GetNumFrame(), GetAnmPlayPolicy(animation.GetAnmPolicy())),
      animation_(animation) {}

void AnmObjVisRes::SetFrame(float frame) {
    SetFrm(frame);
    G3dProc(G3DPROC_UPDATEFRAME, 0, NULL);
}

float AnmObjVisRes::GetFrame() const {
    return GetFrm();
}

void AnmObjVisRes::SetUpdateRate(float rate) {
    SetRate(rate);
}

float AnmObjVisRes::GetUpdateRate() const {
    return GetRate();
}

void AnmObjVisRes::UpdateFrame() {
    if (GetRate() != 0.0f) {
        UpdateFrm();
        G3dProc(G3DPROC_UPDATEFRAME, 0, NULL);
    }
}

bool AnmObjVisRes::Bind(ResMdl model) {
    int count = animation_.GetNumNode();
    bool isBound = false;
    for (u16 i = 0; i < count; i++) {
        const ResAnmVisNodeData* data = animation_.GetNodeAnm(i);
        ResName name(detail::AddOffset(data, data->nameOffset - 4));
        ResNode node = model.GetResNode(name);
        if (!node.IsValid()) {
            continue;
        }
        binding_[node.GetID()] = i;
        isBound = true;
    }
    SetAnmFlag(FLAG_ANM_BOUND, true);
    return isBound;
}

bool AnmObjVisRes::GetResult(u32 index) {
    u32 id = binding_[index];
    if ((id & BINDING_INVALID) || (id & BINDING_UNDEFINED)) {
        return true;
    }
    return animation_.GetAnmResult(id, GetFrm());
}

void ApplyVisAnmResult(ResMdl model, AnmObjVis* animation) {
    u32 nodeCount = model.GetResNodeNumEntries();
    for (u32 i = 0; i < nodeCount; i++) {
        if (!animation->TestExistence(i)) {
            continue;
        }
        ResNode node = model.GetResNode(i);
        node.SetVisibility(animation->GetResult(i));
    }
}

void ApplyVisAnmResult(u8* visibility, ResMdl model, AnmObjVis* animation) {
    u32 nodeCount = model.GetResNodeNumEntries();
    for (u32 i = 0; i < nodeCount; i++) {
        if (!animation->TestExistence(i)) {
            continue;
        }
        visibility[i] = animation->GetResult(i);
    }
}

} // namespace g3d
} // namespace nw4r
