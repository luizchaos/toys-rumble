#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

NW4R_G3D_TYPE_DEF(AnmObjChr);
NW4R_G3D_TYPE_DEF(AnmObjChrNode);
NW4R_G3D_TYPE_DEF(AnmObjChrBlend);
NW4R_G3D_TYPE_DEF(AnmObjChrRes);

namespace {

// The number after the last node below `id`
u32 GetPartialNodeEndId(const ResMdl model, u32 id) {
    ResNode first = model.GetResNode(id);
    ResNode node = first;
    ResNode end = node.GetNextSibling();
    while (!end.IsValid()) {
        node = node.GetParentNode();
        if (!node.IsValid()) {
            break;
        }
        end = node.GetNextSibling();
    }
    if (end.IsValid()) {
        return end.GetID();
    }
    return model.GetResNodeNumEntries();
}

} // namespace

AnmObjChr::AnmObjChr(MEMAllocator* allocator, u16* binding, int bindingCount)
    : AnmObj(allocator, NULL), bindingCount_(bindingCount), binding_(binding) {
    Release();
}

bool AnmObjChr::TestExistence(u32 index) const {
    return !(binding_[index] & (BINDING_UNDEFINED | BINDING_INVALID));
}

bool AnmObjChr::TestDefined(u32 index) const {
    return (binding_[index] & BINDING_UNDEFINED) == 0;
}

void AnmObjChr::Release() {
    for (int i = 0; i < bindingCount_; i++) {
        binding_[i] = BINDING_UNDEFINED;
    }
    SetAnmFlag(FLAG_ANM_BOUND, false);
}

AnmObjChrRes* AnmObjChr::Attach(int index, AnmObjChrRes* animation) {
    return NULL;
}

AnmObjChrRes* AnmObjChr::Detach(int index) {
    return NULL;
}

void AnmObjChr::SetWeight(int index, float weight) {}

float AnmObjChr::GetWeight(int index) const {
    return 0.0f;
}

void AnmObjChr::DetachAll() {}

AnmObjChrNode::AnmObjChrNode(MEMAllocator* allocator, u16* binding, int bindingCount, AnmObjChrRes** children,
                             int childCount)
    : AnmObjChr(allocator, binding, bindingCount), childCount_(childCount), children_(children) {
    for (int i = 0; i < childCount_; i++) {
        children_[i] = NULL;
    }
}

AnmObjChrNode::~AnmObjChrNode() {
    DetachAll();
}

AnmObjChrRes* AnmObjChrNode::Attach(int index, AnmObjChrRes* animation) {
    AnmObjChrRes* old = Detach(index);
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

AnmObjChrRes* AnmObjChrNode::Detach(int index) {
    AnmObjChrRes* old = children_[index];
    if (old != NULL) {
        old->G3dProc(G3DPROC_DETACH_PARENT, 0, this);
        children_[index] = NULL;

        bool isUsed = false;
        for (u32 i = 0; i < bindingCount_; i++) {
            u16 binding = BINDING_UNDEFINED;
            for (int j = 0; j < childCount_; j++) {
                AnmObjChrRes* child = children_[j];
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

void AnmObjChrNode::DetachAll() {
    for (int i = 0; i < childCount_; i++) {
        Detach(i);
    }
}

void AnmObjChrNode::UpdateFrame() {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->UpdateFrame();
        }
    }
}

void AnmObjChrNode::SetFrame(float frame) {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->SetFrame(frame);
        }
    }
}

float AnmObjChrNode::GetFrame() const {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            return children_[i]->GetFrame();
        }
    }
    return 0.0f;
}

void AnmObjChrNode::SetUpdateRate(float rate) {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->SetUpdateRate(rate);
        }
    }
}

float AnmObjChrNode::GetUpdateRate() const {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            return children_[i]->GetUpdateRate();
        }
    }
    return 1.0f;
}

bool AnmObjChrNode::Bind(const ResMdl model) {
    bool isBound = false;
    for (int i = 0; i < childCount_; i++) {
        AnmObjChrRes* child = children_[i];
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

bool AnmObjChrNode::Bind(const ResMdl model, u32 node, BindOption option) {
    bool isBound = false;
    for (int i = 0; i < childCount_; i++) {
        AnmObjChrRes* child = children_[i];
        if (child == NULL) {
            continue;
        }
        bool isChildBound = child->Bind(model, node, option);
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

void AnmObjChrNode::Release() {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->Release();
        }
    }
    AnmObjChr::Release();
}

void AnmObjChrNode::Release(const ResMdl model, u32 node, BindOption option) {
    for (int i = 0; i < childCount_; i++) {
        AnmObjChrRes* child = children_[i];
        if (child != NULL) {
            child->Release(model, node, option);
        }
    }
    AnmObjChr::Release();

    for (int i = 0; i < childCount_; i++) {
        AnmObjChrRes* child = children_[i];
        if (child == NULL) {
            continue;
        }
        for (u32 j = 0; j < bindingCount_; j++) {
            if (child->TestDefined(j)) {
                binding_[j] = 0;
            }
        }
    }
}

void AnmObjChrNode::G3dProc(u32 task, u32 param, void* info) {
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

AnmObjChrBlend* AnmObjChrBlend::Construct(MEMAllocator* allocator, u32* size, ResMdl model, int childCount) {
    if (!model.IsValid()) {
        return NULL;
    }
    int bindingCount = model.GetResNodeNumEntries();
    u32 bindingSize = bindingCount * sizeof(u16);
    u32 childrenSize = childCount * sizeof(AnmObjChrRes*);
    u32 weightsSize = childCount * sizeof(float);
    u32 bindingOffset = ut::RoundUp(sizeof(AnmObjChrBlend), 4);
    u32 childrenOffset = ut::RoundUp(bindingOffset + bindingSize, 4);
    u32 weightsOffset = ut::RoundUp(childrenOffset + childrenSize, 4);
    u32 total = ut::RoundUp(weightsOffset + weightsSize, 4);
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
    return new (memory) AnmObjChrBlend(allocator, reinterpret_cast<u16*>(memory + bindingOffset), bindingCount,
                                       reinterpret_cast<AnmObjChrRes**>(memory + childrenOffset), childCount,
                                       reinterpret_cast<float*>(memory + weightsOffset));
}

AnmObjChrBlend::AnmObjChrBlend(MEMAllocator* allocator, u16* binding, int bindingCount, AnmObjChrRes** children,
                               int childCount, float* weights)
    : AnmObjChrNode(allocator, binding, bindingCount, children, childCount), weights_(weights) {
    for (int i = 0; i < childCount_; i++) {
        weights_[i] = 1.0f;
    }
}

const ChrAnmResult* AnmObjChrBlend::GetResult(ChrAnmResult* result, u32 index) {
    AnmObjChrRes* first = NULL;
    int count = 0;
    float weightSum = 0.0f;
    for (u32 i = 0; static_cast<int>(i) < childCount_; i++) {
        float weight = weights_[i];
        AnmObjChrRes* child = children_[i];
        if (child == NULL) {
            continue;
        }
        if (weight == 0.0f || !child->TestExistence(index)) {
            continue;
        }
        count++;
        weightSum += weight;
        if (first == NULL) {
            first = child;
        }
    }
    if (count == 0) {
        result->flags = 0;
        return result;
    }
    if (count == 1) {
        return first->GetResult(result, index);
    }

    bool usesQuaternions = TestAnmFlag(FLAG_QUATERNION_BLEND);
    bool isScaleAccurate = TestAnmFlag(FLAG_ACCURATE_SCALE_BLEND);
    float logX = 0.0f;
    float logY = 0.0f;
    float logZ = 0.0f;
    math::QUAT rotation(0.0f, 0.0f, 0.0f, 1.0f);
    float currentSum = 0.0f;
    math::MTX33 firstRotation;
    float inverseSum = math::FInv(weightSum);
    result->flags = 0xFFFFFFFF;
    result->scale.x = 0.0f;
    result->scale.y = 0.0f;
    result->scale.z = 0.0f;
    math::MTX34Zero(&result->transform);

    for (int i = 0; i < childCount_; i++) {
        ChrAnmResult buffer;
        AnmObjChrRes* child = children_[i];
        float weight = weights_[i];
        if (child == NULL || weight == 0.0f || !child->TestExistence(index)) {
            continue;
        }
        const ChrAnmResult* current = child->GetResult(&buffer, index);
        float ratio = weight * inverseSum;
        u32 flags = current->flags;

        if (isScaleAccurate) {
            if (!(flags & ChrAnmResult::FLAG_SCALE_ONE)) {
                logX += ratio * math::FLog(current->scale.x);
                logY += ratio * math::FLog(current->scale.y);
                logZ += ratio * math::FLog(current->scale.z);
            }
        } else if (!(flags & ChrAnmResult::FLAG_SCALE_ONE)) {
            result->scale.x += current->scale.x * ratio;
            result->scale.y += current->scale.y * ratio;
            result->scale.z += current->scale.z * ratio;
        } else {
            result->scale.x += ratio;
            result->scale.y += ratio;
            result->scale.z += ratio;
        }

        if (usesQuaternions) {
            math::QUAT currentRotation;
            if (!(flags & ChrAnmResult::FLAG_ROT_ZERO)) {
                math::MTX34ToQUAT(&currentRotation, &current->transform);
            } else {
                currentRotation.x = 0.0f;
                currentRotation.y = 0.0f;
                currentRotation.z = 0.0f;
                currentRotation.w = 1.0f;
            }
            currentSum += weight;
            float inverse = math::FInv(currentSum);
            float t = weight * inverse;
            math::C_QUATSlerp(&rotation, &rotation, &currentRotation, t);
        } else if (!(flags & ChrAnmResult::FLAG_ROT_ZERO)) {
            if (i == 0) {
                firstRotation.m[0][0] = current->transform.m[0][0];
                firstRotation.m[0][1] = current->transform.m[0][1];
                firstRotation.m[0][2] = current->transform.m[0][2];
                firstRotation.m[1][0] = current->transform.m[1][0];
                firstRotation.m[1][1] = current->transform.m[1][1];
                firstRotation.m[1][2] = current->transform.m[1][2];
                firstRotation.m[2][0] = current->transform.m[2][0];
                firstRotation.m[2][1] = current->transform.m[2][1];
                firstRotation.m[2][2] = current->transform.m[2][2];
            }
            result->transform.m[0][0] += current->transform.m[0][0] * ratio;
            result->transform.m[0][1] += current->transform.m[0][1] * ratio;
            result->transform.m[0][2] += current->transform.m[0][2] * ratio;
            result->transform.m[1][0] += current->transform.m[1][0] * ratio;
            result->transform.m[1][1] += current->transform.m[1][1] * ratio;
            result->transform.m[1][2] += current->transform.m[1][2] * ratio;
        } else {
            if (i == 0) {
                math::MTX33Identity(&firstRotation);
            }
            result->transform.m[0][0] += ratio;
            result->transform.m[1][1] += ratio;
        }

        if (!(flags & ChrAnmResult::FLAG_TRANS_ZERO)) {
            result->transform.m[0][3] += current->transform.m[0][3] * ratio;
            result->transform.m[1][3] += current->transform.m[1][3] * ratio;
            result->transform.m[2][3] += current->transform.m[2][3] * ratio;
        }
        result->flags &= flags;
    }

    if (isScaleAccurate) {
        result->scale.x = math::FExp(logX);
        result->scale.y = math::FExp(logY);
        result->scale.z = math::FExp(logZ);
    }

    if (usesQuaternions) {
        Vec translation;
        translation.x = result->transform.m[0][3];
        translation.y = result->transform.m[1][3];
        translation.z = result->transform.m[2][3];
        math::QUATToMTX34(&result->transform, &rotation);
        result->transform.m[0][3] = translation.x;
        result->transform.m[1][3] = translation.y;
        result->transform.m[2][3] = translation.z;
    } else {
        // The sum of rotations is not a rotation
        math::VEC3* row0 = reinterpret_cast<math::VEC3*>(&result->transform.m[0][0]);
        math::VEC3* row1 = reinterpret_cast<math::VEC3*>(&result->transform.m[1][0]);
        math::VEC3* row2 = reinterpret_cast<math::VEC3*>(&result->transform.m[2][0]);
        math::VEC3Cross(row2, row0, row1);
        if (math::VEC3LenSq(row0) == 0.0f || math::VEC3LenSq(row2) == 0.0f) {
            result->transform.m[0][0] = firstRotation.m[0][0];
            result->transform.m[0][1] = firstRotation.m[0][1];
            result->transform.m[0][2] = firstRotation.m[0][2];
            result->transform.m[1][0] = firstRotation.m[1][0];
            result->transform.m[1][1] = firstRotation.m[1][1];
            result->transform.m[1][2] = firstRotation.m[1][2];
            result->transform.m[2][0] = firstRotation.m[2][0];
            result->transform.m[2][1] = firstRotation.m[2][1];
            result->transform.m[2][2] = firstRotation.m[2][2];
        } else {
            math::VEC3Normalize(row0, row0);
            math::VEC3Normalize(row2, row2);
            math::VEC3Cross(row1, row2, row0);
        }
    }

    result->flags &= ~ChrAnmResult::FLAG_ROT_RAW_FMT;
    return result;
}

void AnmObjChrBlend::SetWeight(int index, float weight) {
    weights_[index] = weight;
}

float AnmObjChrBlend::GetWeight(int index) const {
    return weights_[index];
}

AnmObjChrRes* AnmObjChrRes::Construct(MEMAllocator* allocator, u32* size, ResAnmChr animation, ResMdl model,
                                      bool cache) {
    if (!animation.IsValid() || !model.IsValid()) {
        return NULL;
    }
    int animationCount = animation.GetNumNode();
    int partCount = model.GetResNodeNumEntries();
    int bindingCount = partCount;
    int cacheCount = cache ? animationCount : 0;
    u32 bindingSize = bindingCount * sizeof(u16);
    u32 cacheSize = cacheCount * sizeof(ChrAnmResult);
    u32 total = bindingSize + cacheSize + sizeof(AnmObjChrRes);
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
    ChrAnmResult* cacheBuffer = cache ? reinterpret_cast<ChrAnmResult*>(memory + sizeof(AnmObjChrRes)) : NULL;
    u16* binding = reinterpret_cast<u16*>(cacheSize + (memory + sizeof(AnmObjChrRes)));
    return new (memory) AnmObjChrRes(allocator, animation, binding, bindingCount, cacheBuffer);
}

AnmObjChrRes::AnmObjChrRes(MEMAllocator* allocator, ResAnmChr animation, u16* binding, int bindingCount,
                           ChrAnmResult* cache)
    : AnmObjChr(allocator, binding, bindingCount),
      FrameCtrl(0.0f, animation.GetNumFrame(), GetAnmPlayPolicy(animation.GetAnmPolicy())),
      animation_(animation),
      cache_(cache) {
    if (cache_ != NULL) {
        UpdateCache();
    }
}

void AnmObjChrRes::SetFrame(float frame) {
    SetFrm(frame);
    if (cache_ != NULL) {
        UpdateCache();
    }
}

float AnmObjChrRes::GetFrame() const {
    return GetFrm();
}

void AnmObjChrRes::SetUpdateRate(float rate) {
    SetRate(rate);
    if (rate == 0.0f && cache_ != NULL) {
        UpdateCache();
    }
}

float AnmObjChrRes::GetUpdateRate() const {
    return GetRate();
}

void AnmObjChrRes::UpdateFrame() {
    if (GetRate() != 0.0f) {
        UpdateFrm();
        if (cache_ != NULL) {
            UpdateCache();
        }
    }
}

bool AnmObjChrRes::Bind(const ResMdl model) {
    int count = animation_.GetNumNode();
    bool isBound = false;
    for (u16 i = 0; i < count; i++) {
        const ResAnmChrNodeData* data = animation_.GetNodeAnm(i);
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

bool AnmObjChrRes::Bind(const ResMdl model, u32 node, BindOption option) {
    bool isBound = false;
    switch (option) {
    case BIND_PARTIAL: {
        u32 begin = node;
        u32 end = GetPartialNodeEndId(model, begin);
        for (u32 i = begin; i < end; i++) {
            ResNode resNode = model.GetResNode(i);
            ResName name = resNode.GetResName();
            int id = animation_.GetNodeAnmIndex(name);
            if (id != ResDic::NOT_FOUND) {
                binding_[i] = static_cast<u16>(id);
                isBound = true;
            }
        }
        break;
    }
    case BIND_ONE: {
        ResNode resNode = model.GetResNode(node);
        ResName name = resNode.GetResName();
        int id = animation_.GetNodeAnmIndex(name);
        if (id != ResDic::NOT_FOUND) {
            binding_[node] = static_cast<u16>(id);
            isBound = true;
        }
        break;
    }
    default: {
        break;
    }
    }
    SetAnmFlag(FLAG_ANM_BOUND, true);
    return isBound;
}

void AnmObjChrRes::Release(const ResMdl model, u32 node, BindOption option) {
    switch (option) {
    case BIND_PARTIAL: {
        u32 begin = node;
        u32 end = GetPartialNodeEndId(model, begin);
        for (u32 i = begin; i < end; i++) {
            binding_[i] = BINDING_UNDEFINED;
        }
        break;
    }
    case BIND_ONE: {
        binding_[node] = BINDING_UNDEFINED;
        break;
    }
    default: {
        break;
    }
    }
}

const ChrAnmResult* AnmObjChrRes::GetResult(ChrAnmResult* result, u32 index) {
    u32 id = binding_[index];
    if (id & (BINDING_UNDEFINED | BINDING_INVALID)) {
        result->flags = 0;
        return result;
    }
    if (cache_ != NULL) {
        return &cache_[id];
    }
    animation_.GetAnmResult(result, id, GetFrm());
    return result;
}

void AnmObjChrRes::UpdateCache() {
    float frame = GetFrm();
    for (u32 i = 0; i < bindingCount_; i++) {
        u16 binding = binding_[i];
        if (!(binding & BINDING_UNDEFINED)) {
            u32 id = binding & BINDING_ID_MASK;
            animation_.GetAnmResult(&cache_[id], id, frame);
        }
    }
}

void AnmObjChrRes::G3dProc(u32 task, u32 param, void* info) {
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
