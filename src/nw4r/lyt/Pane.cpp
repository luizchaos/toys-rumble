#include "nw4r/lyt.h"
#include "nw4r/lyt_animation.h"

#include "revolution/gx.h"
#include "revolution/mtx.h"
#include <string.h>

namespace nw4r {
namespace lyt {

ut::detail::RuntimeTypeInfo Pane::typeInfo(NULL);

namespace detail {

PaneBase::PaneBase() {}

PaneBase::~PaneBase() {}

} // namespace detail

static const float DEGREES_TO_RADIANS = 3.1415927f / 180.0f;

Pane::Pane() {
    Init();
    basePosition_ = 4; // The center
    memset(name_, 0, sizeof(name_));
    memset(userData_, 0, sizeof(userData_));
    translation_ = math::VEC3(0.0f, 0.0f, 0.0f);
    rotation_ = math::VEC3(0.0f, 0.0f, 0.0f);
    scale_ = math::VEC2(1.0f, 1.0f);
    size_ = Size(0.0f, 0.0f);
    alpha_ = 0xFF;
    globalAlpha_ = 0xFF;
    flags_ = 0;
    SetVisible(true);
}

Pane::Pane(const res::Pane* file) {
    Init();
    basePosition_ = file->basePosition;
    SetName(file->name);
    SetUserData(file->userData);
    translation_ = file->translation;
    rotation_ = file->rotation;
    scale_ = file->scale;
    size_ = file->size;
    alpha_ = file->alpha;
    globalAlpha_ = alpha_;
    flags_ = file->flags;
}

void Pane::Init() {
    parent_ = NULL;
    material_ = NULL;
    isUserAllocated_ = false;
    userDataList_ = NULL;
}

Pane::~Pane() {
    for (PaneList::Iterator it = children_.GetBeginIter(); it != children_.GetEndIter();) {
        PaneList::Iterator current = it++;
        children_.Erase(current);
        if (!current->IsUserAllocated()) {
            Layout::DeleteObject(&*current);
        }
    }
    UnbindAnimationSelf(NULL);
    if (material_ != NULL && !material_->IsUserAllocated()) {
        Layout::DeleteObject(material_);
    }
}

void Pane::SetName(const char* name) {
    strncpy(name_, name, sizeof(name_) - 1);
    name_[sizeof(name_) - 1] = '\0';
}

void Pane::SetUserData(const char* data) {
    strncpy(userData_, data, sizeof(userData_) - 1);
    userData_[sizeof(userData_) - 1] = '\0';
}

void Pane::AppendChild(Pane* child) {
    InsertChild(children_.GetEndIter(), child);
}

void Pane::InsertChild(PaneList::Iterator next, Pane* child) {
    children_.Insert(next, child);
    child->parent_ = this;
}

void Pane::PrependChild(Pane* child) {
    children_.Insert(children_.GetBeginIter(), child);
    child->parent_ = this;
}

void Pane::RemoveChild(Pane* child) {
    children_.Erase(child);
    child->parent_ = NULL;
}

ut::Rect Pane::GetPaneRect() const {
    ut::Rect rect;
    math::VEC2 corner = GetVtxPos();
    rect.left = corner.x;
    rect.top = corner.y;
    rect.right = corner.x + size_.width;
    rect.bottom = corner.y - size_.height;
    return rect;
}

ut::Color Pane::GetVtxColor(u32) const {
    return 0xFFFFFFFF;
}

void Pane::SetVtxColor(u32, ut::Color) {}

u8 Pane::GetColorElement(u32 index) const {
    switch (index) {
    case ELEMENT_ALPHA:
        return alpha_;
    default:
        return GetVtxColorElement(index);
    }
}

void Pane::SetColorElement(u32 index, u8 value) {
    switch (index) {
    case ELEMENT_ALPHA:
        alpha_ = value;
        break;
    default:
        SetVtxColorElement(index, value);
        break;
    }
}

u8 Pane::GetVtxColorElement(u32) const {
    return 0xFF;
}

void Pane::SetVtxColorElement(u32, u8) {}

Pane* Pane::FindPaneByName(const char* name, bool recursive) {
    if (detail::EqualsResName(name_, name)) {
        return this;
    }
    if (recursive) {
        for (PaneList::Iterator it = children_.GetBeginIter(); it != children_.GetEndIter(); ++it) {
            Pane* pane = it->FindPaneByName(name, recursive);
            if (pane != NULL) {
                return pane;
            }
        }
    }
    return NULL;
}

Material* Pane::FindMaterialByName(const char* name, bool recursive) {
    if (material_ != NULL && detail::EqualsMaterialName(material_->GetName(), name)) {
        return material_;
    }
    if (recursive) {
        for (PaneList::Iterator it = children_.GetBeginIter(); it != children_.GetEndIter(); ++it) {
            Material* material = it->FindMaterialByName(name, recursive);
            if (material != NULL) {
                return material;
            }
        }
    }
    return NULL;
}

void Pane::CalculateMtx(const DrawInfo& info) {
    if (!IsVisibleForDraw() && !info.IsInvisiblePaneCalculateMtx()) {
        return;
    }

    math::MTX34 a, b;
    math::MTX34 rotation;
    math::VEC2 scale = scale_;
    if (info.IsLocationAdjust() && IsLocationAdjust()) {
        scale.x *= info.GetLocationAdjustScale().x;
        scale.y *= info.GetLocationAdjustScale().y;
    }
    PSMTXScale(b, scale.x, scale.y, 1.0f);
    PSMTXRotRad(rotation, 'x', rotation_.x * DEGREES_TO_RADIANS);
    PSMTXConcat(rotation, b, a);
    PSMTXRotRad(rotation, 'y', rotation_.y * DEGREES_TO_RADIANS);
    PSMTXConcat(rotation, a, b);
    PSMTXRotRad(rotation, 'z', rotation_.z * DEGREES_TO_RADIANS);
    PSMTXConcat(rotation, b, a);
    PSMTXTransApply(a, matrix_, translation_.x, translation_.y, translation_.z);

    if (parent_ != NULL) {
        math::MTX34Mult(&globalMatrix_, &parent_->globalMatrix_, &matrix_);
    } else if (info.IsMultipleViewMtxOnDraw()) {
        globalMatrix_ = matrix_;
    } else {
        math::MTX34Mult(&globalMatrix_, &info.GetViewMtx(), &matrix_);
    }

    if (info.IsInfluencedAlpha() && parent_ != NULL) {
        globalAlpha_ = static_cast<u8>(alpha_ * info.GetGlobalAlpha());
    } else {
        globalAlpha_ = alpha_;
    }

    // The children get the alpha of this pane
    float globalAlpha = info.GetGlobalAlpha();
    bool isInfluenced = info.IsInfluencedAlpha();
    bool isChanged = IsInfluencedAlpha() && alpha_ != 0xFF;
    if (isChanged) {
        DrawInfo& childInfo = const_cast<DrawInfo&>(info);
        childInfo.SetGlobalAlpha(globalAlpha * alpha_ * (1.0f / 255.0f));
        childInfo.SetInfluencedAlpha(true);
    }
    CalculateMtxChild(info);
    if (isChanged) {
        DrawInfo& childInfo = const_cast<DrawInfo&>(info);
        childInfo.SetGlobalAlpha(globalAlpha);
        childInfo.SetInfluencedAlpha(isInfluenced);
    }
}

void Pane::CalculateMtxChild(const DrawInfo& info) {
    for (PaneList::Iterator it = children_.GetBeginIter(); it != children_.GetEndIter(); ++it) {
        it->CalculateMtx(info);
    }
}

void Pane::Draw(const DrawInfo& info) {
    if (IsVisibleForDraw()) {
        if (GetAlpha() != 0) {
            DrawSelf(info);
        }
        for (PaneList::Iterator it = children_.GetBeginIter(); it != children_.GetEndIter(); ++it) {
            it->Draw(info);
        }
    }
}

void Pane::DrawSelf(const DrawInfo&) {}

void Pane::Animate(u32 option) {
    AnimateSelf(option);
    if (IsVisible() || (option & ANIMATE_ONLY_VISIBLE) == 0) {
        for (PaneList::Iterator it = children_.GetBeginIter(); it != children_.GetEndIter(); ++it) {
            it->Animate(option);
        }
    }
}

void Pane::AnimateSelf(u32 option) {
    for (AnimationLinkList::Iterator it = animations_.GetBeginIter(); it != animations_.GetEndIter(); ++it) {
        if (!it->IsEnable()) {
            continue;
        }
        AnimTransform* animation = it->GetAnimTransform();
        animation->Animate(it->GetIndex(), this);
    }
    if (IsVisible() || (option & ANIMATE_ONLY_VISIBLE) == 0) {
        if (material_ != NULL) {
            material_->Animate();
        }
    }
}

void Pane::BindAnimation(AnimTransform* animation, bool recursive, bool disable) {
    animation->Bind(this, recursive, disable);
}

void Pane::UnbindAnimation(AnimTransform* animation, bool recursive) {
    UnbindAnimationSelf(animation);
    if (recursive) {
        for (PaneList::Iterator it = children_.GetBeginIter(); it != children_.GetEndIter(); ++it) {
            it->UnbindAnimation(animation, recursive);
        }
    }
}

void Pane::UnbindAllAnimation(bool recursive) {
    UnbindAnimation(NULL, recursive);
}

void Pane::UnbindAnimationSelf(AnimTransform* animation) {
    if (material_ != NULL) {
        material_->UnbindAnimation(animation);
    }
    detail::UnbindAnimationLink(&animations_, animation);
}

void Pane::AddAnimationLink(AnimationLink* link) {
    animations_.PushBack(link);
}

AnimationLink* Pane::FindAnimationLinkSelf(AnimTransform* animation) {
    return detail::FindAnimationLink(&animations_, animation);
}

AnimationLink* Pane::FindAnimationLinkSelf(const AnimResource& resource) {
    return detail::FindAnimationLink(&animations_, resource);
}

void Pane::SetAnimationEnable(AnimTransform* animation, bool enable, bool recursive) {
    AnimationLink* link = FindAnimationLinkSelf(animation);
    if (link != NULL) {
        link->SetEnable(enable);
    }
    u8 materialCount = GetMaterialNum();
    for (u8 i = 0; i < materialCount; i++) {
        GetMaterial(i)->SetAnimationEnable(animation, enable);
    }
    if (recursive) {
        for (PaneList::Iterator it = children_.GetBeginIter(); it != children_.GetEndIter(); ++it) {
            it->SetAnimationEnable(animation, enable, recursive);
        }
    }
}

void Pane::SetAnimationEnable(const AnimResource& resource, bool enable, bool recursive) {
    AnimationLink* link = FindAnimationLinkSelf(resource);
    if (link != NULL) {
        link->SetEnable(enable);
    }
    u8 materialCount = GetMaterialNum();
    for (u8 i = 0; i < materialCount; i++) {
        GetMaterial(i)->SetAnimationEnable(resource, enable);
    }
    if (recursive) {
        for (PaneList::Iterator it = children_.GetBeginIter(); it != children_.GetEndIter(); ++it) {
            it->SetAnimationEnable(resource, enable, recursive);
        }
    }
}

void Pane::LoadMtx(const DrawInfo& info) {
    math::MTX34 viewMatrix;
    math::MTX34* matrix = NULL;
    if (info.IsMultipleViewMtxOnDraw()) {
        math::MTX34Mult(&viewMatrix, &info.GetViewMtx(), &globalMatrix_);
        matrix = &viewMatrix;
    } else {
        matrix = &globalMatrix_;
    }
    GXLoadPosMtxImm(*matrix, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
}

math::VEC2 Pane::GetVtxPos() const {
    math::VEC2 corner(0.0f, 0.0f);
    switch (basePosition_ % 3) {
    default:
    case 0:
        corner.x = 0.0f;
        break;
    case 1:
        corner.x = -size_.width / 2;
        break;
    case 2:
        corner.x = -size_.width;
        break;
    }
    switch (basePosition_ / 3) {
    default:
    case 0:
        corner.y = 0.0f;
        break;
    case 1:
        corner.y = size_.height / 2;
        break;
    case 2:
        corner.y = size_.height;
        break;
    }
    return corner;
}

u8 Pane::GetMaterialNum() const {
    return material_ != NULL ? 1 : 0;
}

Material* Pane::GetMaterial() const {
    return material_;
}

Material* Pane::GetMaterial(u32 index) const {
    if (index == 0) {
        return GetMaterial();
    }
    return NULL;
}

const res::ExtUserData* Pane::GetExtUserData() const {
    if (userDataList_ != NULL) {
        return detail::AtOffset<res::ExtUserData>(userDataList_, sizeof(res::ExtUserDataList));
    }
    return NULL;
}

const res::ExtUserData* Pane::FindExtUserDataByName(const char* name) {
    const res::ExtUserData* data = GetExtUserData();
    if (data == NULL) {
        return NULL;
    }
    u16 count = userDataList_->count;
    for (int i = 0; i < count; i++, data++) {
        if (strcmp(name, data->GetName()) == 0) {
            return data;
        }
    }
    return NULL;
}

void Pane::SetExtUserDataList(const res::ExtUserDataList* list) {
    userDataList_ = list;
}

} // namespace lyt
} // namespace nw4r
