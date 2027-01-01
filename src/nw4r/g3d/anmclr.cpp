#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

NW4R_G3D_TYPE_DEF(AnmObjMatClr);
NW4R_G3D_TYPE_DEF(AnmObjMatClrNode);
NW4R_G3D_TYPE_DEF(AnmObjMatClrOverride);
NW4R_G3D_TYPE_DEF(AnmObjMatClrRes);

AnmObjMatClr::AnmObjMatClr(MEMAllocator* allocator, u16* binding, int bindingCount)
    : AnmObj(allocator, NULL), bindingCount_(bindingCount), binding_(binding) {
    Release();
}

bool AnmObjMatClr::TestExistence(u32 index) const {
    return !(binding_[index] & (BINDING_UNDEFINED | BINDING_INVALID));
}

bool AnmObjMatClr::TestDefined(u32 index) const {
    return !(binding_[index] & BINDING_UNDEFINED);
}

void AnmObjMatClr::Release() {
    for (int i = 0; i < bindingCount_; i++) {
        binding_[i] = BINDING_UNDEFINED;
    }
    SetAnmFlag(FLAG_ANM_BOUND, false);
}

AnmObjMatClrRes* AnmObjMatClr::Attach(int index, AnmObjMatClrRes* animation) {
    return NULL;
}

AnmObjMatClrRes* AnmObjMatClr::Detach(int index) {
    return NULL;
}

void AnmObjMatClr::DetachAll() {}

AnmObjMatClrNode::AnmObjMatClrNode(MEMAllocator* allocator, u16* binding, int bindingCount, AnmObjMatClrRes** children,
                                   int childCount)
    : AnmObjMatClr(allocator, binding, bindingCount), childCount_(childCount), children_(children) {
    for (int i = 0; i < childCount_; i++) {
        children_[i] = NULL;
    }
}

AnmObjMatClrNode::~AnmObjMatClrNode() {
    DetachAll();
}

AnmObjMatClrRes* AnmObjMatClrNode::Attach(int index, AnmObjMatClrRes* animation) {
    AnmObjMatClrRes* old = Detach(index);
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

AnmObjMatClrRes* AnmObjMatClrNode::Detach(int index) {
    AnmObjMatClrRes* old = children_[index];
    if (old != NULL) {
        old->G3dProc(G3DPROC_DETACH_PARENT, 0, this);
        children_[index] = NULL;

        bool isUsed = false;
        for (u32 i = 0; i < bindingCount_; i++) {
            u16 binding = BINDING_UNDEFINED;
            for (int j = 0; j < childCount_; j++) {
                AnmObjMatClrRes* child = children_[j];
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

void AnmObjMatClrNode::DetachAll() {
    for (int i = 0; i < childCount_; i++) {
        Detach(i);
    }
}

void AnmObjMatClrNode::UpdateFrame() {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->UpdateFrame();
        }
    }
}

void AnmObjMatClrNode::SetFrame(float frame) {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->SetFrame(frame);
        }
    }
}

float AnmObjMatClrNode::GetFrame() const {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            return children_[i]->GetFrame();
        }
    }
    return 0.0f;
}

void AnmObjMatClrNode::SetUpdateRate(float rate) {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->SetUpdateRate(rate);
        }
    }
}

float AnmObjMatClrNode::GetUpdateRate() const {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            return children_[i]->GetUpdateRate();
        }
    }
    return 1.0f;
}

bool AnmObjMatClrNode::Bind(const ResMdl model) {
    bool isBound = false;
    for (int i = 0; i < childCount_; i++) {
        AnmObjMatClrRes* child = children_[i];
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

void AnmObjMatClrNode::Release() {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->Release();
        }
    }
    AnmObjMatClr::Release();
}

void AnmObjMatClrNode::G3dProc(u32 task, u32 param, void* info) {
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

AnmObjMatClrOverride* AnmObjMatClrOverride::Construct(MEMAllocator* allocator, u32* size, ResMdl model,
                                                      int childCount) {
    if (!model.IsValid()) {
        return NULL;
    }
    int partCount = model.GetResMatNumEntries();
    int bindingCount = partCount;
    u32 objectSize = sizeof(AnmObjMatClrOverride);
    u32 bindingSize = bindingCount * sizeof(u16);
    u32 childrenSize = childCount * sizeof(AnmObjMatClrRes*);
    u32 bindingOffset = detail::GetAligned4(objectSize);
    u32 childrenOffset = detail::GetAligned4(bindingOffset + bindingSize);
    u32 total = detail::GetAligned4(childrenOffset + childrenSize);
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
    return new (memory) AnmObjMatClrOverride(allocator, reinterpret_cast<u16*>(memory + bindingOffset), bindingCount,
                                             reinterpret_cast<AnmObjMatClrRes**>(memory + childrenOffset), childCount);
}

const ClrAnmResult* AnmObjMatClrOverride::GetResult(ClrAnmResult* result, u32 index) {
    for (int i = childCount_ - 1; i >= 0; i--) {
        AnmObjMatClrRes* child = children_[i];
        if (child == NULL || !child->TestExistence(index)) {
            continue;
        }
        const ClrAnmResult* childResult = child->GetResult(result, index);
        if (childResult->exists != 0) {
            return childResult;
        }
    }
    result->exists = 0;
    return result;
}

AnmObjMatClrRes* AnmObjMatClrRes::Construct(MEMAllocator* allocator, u32* size, ResAnmClr animation, ResMdl model,
                                            bool cache) {
    if (!animation.IsValid() || !model.IsValid()) {
        return NULL;
    }
    int animationCount = animation.GetNumMaterial();
    int partCount = model.GetResMatNumEntries();
    int bindingCount = partCount;
    int cacheCount = cache ? animationCount : 0;
    u32 bindingSize = bindingCount * sizeof(u16);
    u32 cacheSize = cacheCount * sizeof(ClrAnmResult);
    u32 total = bindingSize + cacheSize + sizeof(AnmObjMatClrRes);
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
    ClrAnmResult* cacheBuffer = cache ? reinterpret_cast<ClrAnmResult*>(memory + sizeof(AnmObjMatClrRes)) : NULL;
    u16* binding = reinterpret_cast<u16*>(cacheSize + (memory + sizeof(AnmObjMatClrRes)));
    return new (memory) AnmObjMatClrRes(allocator, animation, binding, bindingCount, cacheBuffer);
}

AnmObjMatClrRes::AnmObjMatClrRes(MEMAllocator* allocator, ResAnmClr animation, u16* binding, int bindingCount,
                                 ClrAnmResult* cache)
    : AnmObjMatClr(allocator, binding, bindingCount),
      FrameCtrl(0.0f, animation.GetNumFrame(), GetAnmPlayPolicy(animation.GetAnmPolicy())),
      animation_(animation),
      cache_(cache) {
    if (cache_ != NULL) {
        UpdateCache();
    }
}

void AnmObjMatClrRes::SetFrame(float frame) {
    SetFrm(frame);
    if (cache_ != NULL) {
        UpdateCache();
    }
}

float AnmObjMatClrRes::GetFrame() const {
    return GetFrm();
}

void AnmObjMatClrRes::SetUpdateRate(float rate) {
    SetRate(rate);
    if (rate == 0.0f && cache_ != NULL) {
        UpdateCache();
    }
}

float AnmObjMatClrRes::GetUpdateRate() const {
    return GetRate();
}

void AnmObjMatClrRes::UpdateFrame() {
    if (GetRate() != 0.0f) {
        UpdateFrm();
        if (cache_ != NULL) {
            UpdateCache();
        }
    }
}

bool AnmObjMatClrRes::Bind(const ResMdl model) {
    int count = animation_.GetNumMaterial();
    bool isBound = false;
    for (u16 i = 0; i < count; i++) {
        const ResAnmClrMatData* data = animation_.GetMatAnm(i);
        ResName name(detail::AddOffset(data, data->nameOffset - 4));
        ResMat material = model.GetResMat(name);
        if (!material.IsValid()) {
            continue;
        }
        binding_[material.GetID()] = i;
        isBound = true;
    }
    SetAnmFlag(FLAG_ANM_BOUND, true);
    return isBound;
}

const ClrAnmResult* AnmObjMatClrRes::GetResult(ClrAnmResult* result, u32 index) {
    u32 id = binding_[index];
    if (id & (BINDING_UNDEFINED | BINDING_INVALID)) {
        result->exists = 0;
        return result;
    }
    if (cache_ != NULL) {
        return &cache_[id];
    }
    animation_.GetAnmResult(result, id, GetFrm());
    return result;
}

void AnmObjMatClrRes::UpdateCache() {
    float frame = GetFrm();
    for (u32 i = 0; i < bindingCount_; i++) {
        u16 binding = binding_[i];
        if (!(binding & BINDING_UNDEFINED)) {
            u32 id = binding & BINDING_ID_MASK;
            animation_.GetAnmResult(&cache_[id], id, frame);
        }
    }
}

void AnmObjMatClrRes::G3dProc(u32 task, u32 param, void* info) {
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

// Puts the colors in the commands of a material
void ApplyClrAnmResult(ResMatChan channels, ResMatTevColor stages, const ClrAnmResult* result) {
    const u32 BLACK = 0x000000FF;
    ut::Color color;
    if (result->exists & (1 << ClrAnmResult::MATERIAL_0 | 1 << ClrAnmResult::MATERIAL_1 |
                          1 << ClrAnmResult::AMBIENT_0 | 1 << ClrAnmResult::AMBIENT_1)) {
        if (result->exists & (1 << ClrAnmResult::MATERIAL_0)) {
            GXColor& target = channels.ref().channels[0].materialColor;
            color = target;
            target = (color & result->masks[ClrAnmResult::MATERIAL_0]) | result->colors[ClrAnmResult::MATERIAL_0];
        }
        if (result->exists & (1 << ClrAnmResult::AMBIENT_0)) {
            GXColor& target = channels.ref().channels[0].ambientColor;
            color = target;
            target = (color & result->masks[ClrAnmResult::AMBIENT_0]) | result->colors[ClrAnmResult::AMBIENT_0];
        }
        if (result->exists & (1 << ClrAnmResult::MATERIAL_1)) {
            GXColor& target = channels.ref().channels[1].materialColor;
            color = target;
            target = (color & result->masks[ClrAnmResult::MATERIAL_1]) | result->colors[ClrAnmResult::MATERIAL_1];
        }
        if (result->exists & (1 << ClrAnmResult::AMBIENT_1)) {
            GXColor& target = channels.ref().channels[1].ambientColor;
            color = target;
            target = (color & result->masks[ClrAnmResult::AMBIENT_1]) | result->colors[ClrAnmResult::AMBIENT_1];
        }
    }

    if (result->exists & (1 << ClrAnmResult::TEV_0 | 1 << ClrAnmResult::TEV_1 | 1 << ClrAnmResult::TEV_2 |
                          1 << ClrAnmResult::TEV_K0 | 1 << ClrAnmResult::TEV_K1 | 1 << ClrAnmResult::TEV_K2 |
                          1 << ClrAnmResult::TEV_K3)) {
        if (result->exists & (1 << ClrAnmResult::TEV_0)) {
            if (!stages.GXGetTevColor(GX_TEVREG0, &color)) {
                color = BLACK;
            }
            stages.GXSetTevColor(GX_TEVREG0, (color & result->masks[ClrAnmResult::TEV_0]) |
                                             result->colors[ClrAnmResult::TEV_0]);
        }
        if (result->exists & (1 << ClrAnmResult::TEV_1)) {
            if (!stages.GXGetTevColor(GX_TEVREG1, &color)) {
                color = BLACK;
            }
            stages.GXSetTevColor(GX_TEVREG1, (color & result->masks[ClrAnmResult::TEV_1]) |
                                             result->colors[ClrAnmResult::TEV_1]);
        }
        if (result->exists & (1 << ClrAnmResult::TEV_2)) {
            if (!stages.GXGetTevColor(GX_TEVREG2, &color)) {
                color = BLACK;
            }
            stages.GXSetTevColor(GX_TEVREG2, (color & result->masks[ClrAnmResult::TEV_2]) |
                                             result->colors[ClrAnmResult::TEV_2]);
        }
        if (result->exists & (1 << ClrAnmResult::TEV_K0)) {
            if (!stages.GXGetTevKColor(GX_KCOLOR0, &color)) {
                color = BLACK;
            }
            stages.GXSetTevKColor(GX_KCOLOR0, (color & result->masks[ClrAnmResult::TEV_K0]) |
                                              result->colors[ClrAnmResult::TEV_K0]);
        }
        if (result->exists & (1 << ClrAnmResult::TEV_K1)) {
            if (!stages.GXGetTevKColor(GX_KCOLOR1, &color)) {
                color = BLACK;
            }
            stages.GXSetTevKColor(GX_KCOLOR1, (color & result->masks[ClrAnmResult::TEV_K1]) |
                                              result->colors[ClrAnmResult::TEV_K1]);
        }
        if (result->exists & (1 << ClrAnmResult::TEV_K2)) {
            if (!stages.GXGetTevKColor(GX_KCOLOR2, &color)) {
                color = BLACK;
            }
            stages.GXSetTevKColor(GX_KCOLOR2, (color & result->masks[ClrAnmResult::TEV_K2]) |
                                              result->colors[ClrAnmResult::TEV_K2]);
        }
        if (result->exists & (1 << ClrAnmResult::TEV_K3)) {
            if (!stages.GXGetTevKColor(GX_KCOLOR3, &color)) {
                color = BLACK;
            }
            stages.GXSetTevKColor(GX_KCOLOR3, (color & result->masks[ClrAnmResult::TEV_K3]) |
                                              result->colors[ClrAnmResult::TEV_K3]);
        }
        stages.DCStore(false);
    }
}

} // namespace g3d
} // namespace nw4r
