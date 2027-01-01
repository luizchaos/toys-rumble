#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

NW4R_G3D_TYPE_DEF(AnmObjTexSrt);
NW4R_G3D_TYPE_DEF(AnmObjTexSrtNode);
NW4R_G3D_TYPE_DEF(AnmObjTexSrtOverride);
NW4R_G3D_TYPE_DEF(AnmObjTexSrtRes);

AnmObjTexSrt::AnmObjTexSrt(MEMAllocator* allocator, u16* binding, int bindingCount)
    : AnmObj(allocator, NULL), bindingCount_(bindingCount), binding_(binding) {
    Release();
}

bool AnmObjTexSrt::TestExistence(u32 index) const {
    return !(binding_[index] & (BINDING_UNDEFINED | BINDING_INVALID));
}

bool AnmObjTexSrt::TestDefined(u32 index) const {
    return !(binding_[index] & BINDING_UNDEFINED);
}

void AnmObjTexSrt::Release() {
    for (int i = 0; i < bindingCount_; i++) {
        binding_[i] = BINDING_UNDEFINED;
    }
    SetAnmFlag(FLAG_ANM_BOUND, false);
}

AnmObjTexSrtRes* AnmObjTexSrt::Attach(int index, AnmObjTexSrtRes* animation) {
    return NULL;
}

AnmObjTexSrtRes* AnmObjTexSrt::Detach(int index) {
    return NULL;
}

void AnmObjTexSrt::DetachAll() {}

AnmObjTexSrtNode::AnmObjTexSrtNode(MEMAllocator* allocator, u16* binding, int bindingCount, AnmObjTexSrtRes** children,
                                   int childCount)
    : AnmObjTexSrt(allocator, binding, bindingCount), childCount_(childCount), children_(children) {
    for (int i = 0; i < childCount_; i++) {
        children_[i] = NULL;
    }
}

AnmObjTexSrtNode::~AnmObjTexSrtNode() {
    DetachAll();
}

AnmObjTexSrtRes* AnmObjTexSrtNode::Attach(int index, AnmObjTexSrtRes* animation) {
    AnmObjTexSrtRes* old = Detach(index);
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

AnmObjTexSrtRes* AnmObjTexSrtNode::Detach(int index) {
    AnmObjTexSrtRes* old = children_[index];
    if (old != NULL) {
        old->G3dProc(G3DPROC_DETACH_PARENT, 0, this);
        children_[index] = NULL;

        bool isUsed = false;
        for (u32 i = 0; i < bindingCount_; i++) {
            u16 binding = BINDING_UNDEFINED;
            for (int j = 0; j < childCount_; j++) {
                AnmObjTexSrtRes* child = children_[j];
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

void AnmObjTexSrtNode::DetachAll() {
    for (int i = 0; i < childCount_; i++) {
        Detach(i);
    }
}

void AnmObjTexSrtNode::UpdateFrame() {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->UpdateFrame();
        }
    }
}

void AnmObjTexSrtNode::SetFrame(float frame) {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->SetFrame(frame);
        }
    }
}

float AnmObjTexSrtNode::GetFrame() const {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            return children_[i]->GetFrame();
        }
    }
    return 0.0f;
}

void AnmObjTexSrtNode::SetUpdateRate(float rate) {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->SetUpdateRate(rate);
        }
    }
}

float AnmObjTexSrtNode::GetUpdateRate() const {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            return children_[i]->GetUpdateRate();
        }
    }
    return 1.0f;
}

bool AnmObjTexSrtNode::Bind(const ResMdl model) {
    bool isBound = false;
    for (int i = 0; i < childCount_; i++) {
        AnmObjTexSrtRes* child = children_[i];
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

void AnmObjTexSrtNode::Release() {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->Release();
        }
    }
    AnmObjTexSrt::Release();
}

void AnmObjTexSrtNode::G3dProc(u32 task, u32 param, void* info) {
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

AnmObjTexSrtOverride* AnmObjTexSrtOverride::Construct(MEMAllocator* allocator, u32* size, ResMdl model,
                                                      int childCount) {
    if (!model.IsValid()) {
        return NULL;
    }
    int partCount = model.GetResMatNumEntries();
    int bindingCount = partCount;
    u32 objectSize = sizeof(AnmObjTexSrtOverride);
    u32 bindingSize = bindingCount * sizeof(u16);
    u32 childrenSize = childCount * sizeof(AnmObjTexSrtRes*);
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
    return new (memory) AnmObjTexSrtOverride(allocator, reinterpret_cast<u16*>(memory + bindingOffset), bindingCount,
                                             reinterpret_cast<AnmObjTexSrtRes**>(memory + childrenOffset), childCount);
}

const TexSrtAnmResult* AnmObjTexSrtOverride::GetResult(TexSrtAnmResult* result, u32 index) {
    for (int i = childCount_ - 1; i >= 0; i--) {
        AnmObjTexSrtRes* child = children_[i];
        if (child == NULL || !child->TestExistence(index)) {
            continue;
        }
        const TexSrtAnmResult* childResult = child->GetResult(result, index);
        if (childResult->flags != 0 || childResult->indirectFlags != 0) {
            return childResult;
        }
    }
    result->flags = 0;
    result->indirectFlags = 0;
    return result;
}

AnmObjTexSrtRes* AnmObjTexSrtRes::Construct(MEMAllocator* allocator, u32* size, ResAnmTexSrt animation, ResMdl model,
                                            bool cache) {
    if (!animation.IsValid() || !model.IsValid()) {
        return NULL;
    }
    int animationCount = animation.GetNumMaterial();
    int partCount = model.GetResMatNumEntries();
    int bindingCount = partCount;
    int cacheCount = cache ? animationCount : 0;
    u32 bindingSize = bindingCount * sizeof(u16);
    u32 cacheSize = cacheCount * sizeof(TexSrtAnmResult);
    u32 total = bindingSize + cacheSize + sizeof(AnmObjTexSrtRes);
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
    TexSrtAnmResult* cacheBuffer = cache ? reinterpret_cast<TexSrtAnmResult*>(memory + sizeof(AnmObjTexSrtRes)) : NULL;
    u16* binding = reinterpret_cast<u16*>(cacheSize + (memory + sizeof(AnmObjTexSrtRes)));
    return new (memory) AnmObjTexSrtRes(allocator, animation, binding, bindingCount, cacheBuffer);
}

AnmObjTexSrtRes::AnmObjTexSrtRes(MEMAllocator* allocator, ResAnmTexSrt animation, u16* binding, int bindingCount,
                                 TexSrtAnmResult* cache)
    : AnmObjTexSrt(allocator, binding, bindingCount),
      FrameCtrl(0.0f, animation.GetNumFrame(), GetAnmPlayPolicy(animation.GetAnmPolicy())),
      animation_(animation),
      cache_(cache) {
    if (cache_ != NULL) {
        UpdateCache();
    }
}

void AnmObjTexSrtRes::SetFrame(float frame) {
    SetFrm(frame);
    if (cache_ != NULL) {
        UpdateCache();
    }
}

float AnmObjTexSrtRes::GetFrame() const {
    return GetFrm();
}

void AnmObjTexSrtRes::SetUpdateRate(float rate) {
    SetRate(rate);
    if (rate == 0.0f && cache_ != NULL) {
        UpdateCache();
    }
}

float AnmObjTexSrtRes::GetUpdateRate() const {
    return GetRate();
}

void AnmObjTexSrtRes::UpdateFrame() {
    if (GetRate() != 0.0f) {
        UpdateFrm();
        if (cache_ != NULL) {
            UpdateCache();
        }
    }
}

bool AnmObjTexSrtRes::Bind(const ResMdl model) {
    int count = animation_.GetNumMaterial();
    bool isBound = false;
    for (u16 i = 0; i < count; i++) {
        const ResAnmTexSrtMatData* data = animation_.GetMatAnm(i);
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

const TexSrtAnmResult* AnmObjTexSrtRes::GetResult(TexSrtAnmResult* result, u32 index) {
    u32 id = binding_[index];
    if (id & (BINDING_UNDEFINED | BINDING_INVALID)) {
        result->flags = 0;
        result->indirectFlags = 0;
        return result;
    }
    if (cache_ != NULL) {
        return &cache_[id];
    }
    animation_.GetAnmResult(result, id, GetFrm());
    return result;
}

void AnmObjTexSrtRes::UpdateCache() {
    float frame = GetFrm();
    for (u32 i = 0; i < bindingCount_; i++) {
        u16 binding = binding_[i];
        if (!(binding & BINDING_UNDEFINED)) {
            u32 id = binding & BINDING_ID_MASK;
            animation_.GetAnmResult(&cache_[id], id, frame);
        }
    }
}

void AnmObjTexSrtRes::G3dProc(u32 task, u32 param, void* info) {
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

void ApplyTexSrtAnmResult(ResTexSrt matrices, const TexSrtAnmResult* result) {
    ResTexSrtData& data = matrices.ref();
    u32 modelFlags = data.flags;
    u32 flags = result->flags;
    u32 mask = 0x0F;
    for (int i = 0; modelFlags != 0 && flags != 0;
         modelFlags >>= TexSrt::FLAG_COUNT, flags >>= TexSrt::FLAG_COUNT, mask <<= 4, i++) {
        if (!(modelFlags & TexSrt::FLAG_EXISTS) || !(flags & TexSrt::FLAG_EXISTS)) {
            continue;
        }
        data.matrixMode = result->matrixMode;
        data.transforms[i] = result->matrices[i];
        data.flags = (data.flags & ~mask) | (result->flags & mask);
    }
}

void ApplyTexSrtAnmResult(ResTexSrt matrices, ResMatIndMtxAndScale indirectMatrices, const TexSrtAnmResult* result) {
    ApplyTexSrtAnmResult(matrices, result);

    u32 flags = result->indirectFlags;
    for (int i = TexSrtAnmResult::MATRIX_COUNT; flags != 0; i++, flags >>= TexSrt::FLAG_COUNT) {
        if (!(flags & 1)) {
            continue;
        }
        math::MTX34 matrix;
        CalcTexMtx(&matrix, true, result->matrices[i], static_cast<TexSrt::Flags>(flags & 0xF));

        // The processor takes numbers from -1 to 1 and an exponent for all of them
        s8 exponent;
        float largest = 0.000000000000000001f;
        largest = ut::Max(largest, ut::Abs(matrix.m[0][0]));
        largest = ut::Max(largest, ut::Abs(matrix.m[0][1]));
        largest = ut::Max(largest, ut::Abs(matrix.m[0][3]));
        largest = ut::Max(largest, ut::Abs(matrix.m[1][0]));
        largest = ut::Max(largest, ut::Abs(matrix.m[1][1]));
        largest = ut::Max(largest, ut::Abs(matrix.m[1][3]));
        exponent = static_cast<s8>(math::FGetExpPart(largest) + 1);
        float scale = static_cast<float>(ldexp(1.0, -exponent));
        matrix.m[0][0] *= scale;
        matrix.m[0][1] *= scale;
        matrix.m[0][2] = matrix.m[0][3] * scale;
        matrix.m[1][0] *= scale;
        matrix.m[1][1] *= scale;
        matrix.m[1][2] = matrix.m[1][3] * scale;
        GXIndTexMtxID id = static_cast<GXIndTexMtxID>(i - TexSrtAnmResult::MATRIX_COUNT + 1);
        indirectMatrices.GXSetIndTexMtx(id, matrix, exponent);
    }
}

} // namespace g3d
} // namespace nw4r
