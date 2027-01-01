#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

NW4R_G3D_TYPE_DEF(AnmObjTexPat);
NW4R_G3D_TYPE_DEF(AnmObjTexPatNode);
NW4R_G3D_TYPE_DEF(AnmObjTexPatOverride);
NW4R_G3D_TYPE_DEF(AnmObjTexPatRes);

AnmObjTexPat::AnmObjTexPat(MEMAllocator* allocator, u16* binding, int bindingCount)
    : AnmObj(allocator, NULL), bindingCount_(bindingCount), binding_(binding) {
    Release();
}

bool AnmObjTexPat::TestExistence(u32 index) const {
    return !(binding_[index] & (BINDING_UNDEFINED | BINDING_INVALID));
}

bool AnmObjTexPat::TestDefined(u32 index) const {
    return !(binding_[index] & BINDING_UNDEFINED);
}

void AnmObjTexPat::Release() {
    for (int i = 0; i < bindingCount_; i++) {
        binding_[i] = BINDING_UNDEFINED;
    }
    SetAnmFlag(FLAG_ANM_BOUND, false);
}

AnmObjTexPatRes* AnmObjTexPat::Attach(int index, AnmObjTexPatRes* animation) {
    return NULL;
}

AnmObjTexPatRes* AnmObjTexPat::Detach(int index) {
    return NULL;
}

void AnmObjTexPat::DetachAll() {}

AnmObjTexPatNode::AnmObjTexPatNode(MEMAllocator* allocator, u16* binding, int bindingCount, AnmObjTexPatRes** children,
                                   int childCount)
    : AnmObjTexPat(allocator, binding, bindingCount), childCount_(childCount), children_(children) {
    for (int i = 0; i < childCount_; i++) {
        children_[i] = NULL;
    }
}

AnmObjTexPatNode::~AnmObjTexPatNode() {
    DetachAll();
}

AnmObjTexPatRes* AnmObjTexPatNode::Attach(int index, AnmObjTexPatRes* animation) {
    AnmObjTexPatRes* old = Detach(index);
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

AnmObjTexPatRes* AnmObjTexPatNode::Detach(int index) {
    AnmObjTexPatRes* old = children_[index];
    if (old != NULL) {
        old->G3dProc(G3DPROC_DETACH_PARENT, 0, this);
        children_[index] = NULL;

        bool isUsed = false;
        for (u32 i = 0; i < bindingCount_; i++) {
            u16 binding = BINDING_UNDEFINED;
            for (int j = 0; j < childCount_; j++) {
                AnmObjTexPatRes* child = children_[j];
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

void AnmObjTexPatNode::DetachAll() {
    for (int i = 0; i < childCount_; i++) {
        Detach(i);
    }
}

void AnmObjTexPatNode::UpdateFrame() {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->UpdateFrame();
        }
    }
}

void AnmObjTexPatNode::SetFrame(float frame) {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->SetFrame(frame);
        }
    }
}

float AnmObjTexPatNode::GetFrame() const {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            return children_[i]->GetFrame();
        }
    }
    return 0.0f;
}

void AnmObjTexPatNode::SetUpdateRate(float rate) {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->SetUpdateRate(rate);
        }
    }
}

float AnmObjTexPatNode::GetUpdateRate() const {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            return children_[i]->GetUpdateRate();
        }
    }
    return 1.0f;
}

bool AnmObjTexPatNode::Bind(const ResMdl model) {
    bool isBound = false;
    for (int i = 0; i < childCount_; i++) {
        AnmObjTexPatRes* child = children_[i];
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

void AnmObjTexPatNode::Release() {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->Release();
        }
    }
    AnmObjTexPat::Release();
}

void AnmObjTexPatNode::G3dProc(u32 task, u32 param, void* info) {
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

AnmObjTexPatOverride* AnmObjTexPatOverride::Construct(MEMAllocator* allocator, u32* size, ResMdl model,
                                                      int childCount) {
    if (!model.IsValid()) {
        return NULL;
    }
    int partCount = model.GetResMatNumEntries();
    int bindingCount = partCount;
    u32 objectSize = sizeof(AnmObjTexPatOverride);
    u32 bindingSize = bindingCount * sizeof(u16);
    u32 childrenSize = childCount * sizeof(AnmObjTexPatRes*);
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
    return new (memory) AnmObjTexPatOverride(allocator, reinterpret_cast<u16*>(memory + bindingOffset), bindingCount,
                                             reinterpret_cast<AnmObjTexPatRes**>(memory + childrenOffset), childCount);
}

const TexPatAnmResult* AnmObjTexPatOverride::GetResult(TexPatAnmResult* result, u32 index) {
    for (int i = childCount_ - 1; i >= 0; i--) {
        AnmObjTexPatRes* child = children_[i];
        if (child == NULL || !child->TestExistence(index)) {
            continue;
        }
        const TexPatAnmResult* childResult = child->GetResult(result, index);
        if (childResult->textureExists != 0 || childResult->paletteExists) {
            return childResult;
        }
    }
    result->textureExists = 0;
    result->paletteExists = 0;
    return result;
}

AnmObjTexPatRes* AnmObjTexPatRes::Construct(MEMAllocator* allocator, u32* size, ResAnmTexPat animation, ResMdl model,
                                            bool cache) {
    if (!animation.IsValid() || !model.IsValid()) {
        return NULL;
    }
    int animationCount = animation.GetNumMaterial();
    int partCount = model.GetResMatNumEntries();
    int bindingCount = partCount;
    int cacheCount = cache ? animationCount : 0;
    u32 bindingSize = bindingCount * sizeof(u16);
    u32 cacheSize = cacheCount * sizeof(TexPatAnmResult);
    u32 total = bindingSize + cacheSize + sizeof(AnmObjTexPatRes);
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
    TexPatAnmResult* cacheBuffer = cache ? reinterpret_cast<TexPatAnmResult*>(memory + sizeof(AnmObjTexPatRes)) : NULL;
    u16* binding = reinterpret_cast<u16*>(cacheSize + (memory + sizeof(AnmObjTexPatRes)));
    return new (memory) AnmObjTexPatRes(allocator, animation, binding, bindingCount, cacheBuffer);
}

AnmObjTexPatRes::AnmObjTexPatRes(MEMAllocator* allocator, ResAnmTexPat animation, u16* binding, int bindingCount,
                                 TexPatAnmResult* cache)
    : AnmObjTexPat(allocator, binding, bindingCount),
      FrameCtrl(0.0f, animation.GetNumFrame(), GetAnmPlayPolicy(animation.GetAnmPolicy())),
      animation_(animation),
      cache_(cache) {
    if (cache_ != NULL) {
        UpdateCache();
    }
}

void AnmObjTexPatRes::SetFrame(float frame) {
    SetFrm(frame);
    if (cache_ != NULL) {
        UpdateCache();
    }
}

float AnmObjTexPatRes::GetFrame() const {
    return GetFrm();
}

void AnmObjTexPatRes::SetUpdateRate(float rate) {
    SetRate(rate);
    if (rate == 0.0f && cache_ != NULL) {
        UpdateCache();
    }
}

float AnmObjTexPatRes::GetUpdateRate() const {
    return GetRate();
}

void AnmObjTexPatRes::UpdateFrame() {
    if (GetRate() != 0.0f) {
        UpdateFrm();
        if (cache_ != NULL) {
            UpdateCache();
        }
    }
}

bool AnmObjTexPatRes::Bind(const ResMdl model) {
    int count = animation_.GetNumMaterial();
    bool isBound = false;
    for (u16 i = 0; i < count; i++) {
        const ResAnmTexPatMatData* data = animation_.GetMatAnm(i);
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

const TexPatAnmResult* AnmObjTexPatRes::GetResult(TexPatAnmResult* result, u32 index) {
    u32 id = binding_[index];
    if (id & (BINDING_UNDEFINED | BINDING_INVALID)) {
        result->textureExists = 0;
        result->paletteExists = 0;
        return result;
    }
    if (cache_ != NULL) {
        return &cache_[id];
    }
    animation_.GetAnmResult(result, id, GetFrm());
    return result;
}

void AnmObjTexPatRes::UpdateCache() {
    float frame = GetFrm();
    for (u32 i = 0; i < bindingCount_; i++) {
        u16 binding = binding_[i];
        if (!(binding & BINDING_UNDEFINED)) {
            u32 id = binding & BINDING_ID_MASK;
            animation_.GetAnmResult(&cache_[id], id, frame);
        }
    }
}

void AnmObjTexPatRes::G3dProc(u32 task, u32 param, void* info) {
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

// Puts the textures in the ones of a material
void ApplyTexPatAnmResult(ResTexObj textures, ResTlutObj palettes, const TexPatAnmResult* result) {
    u32 textureExists = result->textureExists;
    u32 i;
    for (i = 0; textureExists != 0; textureExists >>= 1, i++) {
        if (!(textureExists & 1)) {
            continue;
        }
        ResTex texture = result->textures[i];
        GXTexObj* object = textures.GetTexObj(static_cast<GXTexMapID>(i));
        GXTexFilter minFilter, magFilter;
        float minLod, maxLod, lodBias;
        GXBool clampsBias, hasEdgeLod, mipmap;
        GXAnisotropy anisotropy;
        void* image;
        u16 width, height;
        GXTexFmt format;
        GXCITexFmt paletteFormat;
        GXGetTexObjLODAll(object, &minFilter, &magFilter, &minLod, &maxLod, &lodBias, &clampsBias, &hasEdgeLod,
                          &anisotropy);
        GXTexWrapMode wrapS = GXGetTexObjWrapS(object);
        GXTexWrapMode wrapT = GXGetTexObjWrapT(object);
        if (texture.HasPalette()) {
            texture.GetTexObjCIParam(&image, &width, &height, &paletteFormat, &minLod, &maxLod, &mipmap);
            GXInitTexObjCI(object, image, width, height, paletteFormat, wrapS, wrapT, mipmap, static_cast<GXTlut>(i));
        } else {
            texture.GetTexObjParam(&image, &width, &height, &format, &minLod, &maxLod, &mipmap);
            GXInitTexObj(object, image, width, height, format, wrapS, wrapT, mipmap);
        }
        GXInitTexObjLOD(object, minFilter, magFilter, minLod, maxLod, lodBias, clampsBias, hasEdgeLod, anisotropy);
    }

    u32 paletteExists = result->paletteExists;
    for (i = 0; paletteExists != 0; paletteExists >>= 1, i++) {
        if (!(paletteExists & 1)) {
            continue;
        }
        ResPltt palette = result->palettes[i];
        void* colors = palette.GetPlttData();
        GXTlutFmt format = palette.GetFmt();
        u16 colorCount = palette.GetNumEntries();
        GXTlutObj* object = palettes.GetTlut(static_cast<GXTlut>(i));
        GXInitTlutObj(object, colors, format, colorCount);
    }
}

} // namespace g3d
} // namespace nw4r
