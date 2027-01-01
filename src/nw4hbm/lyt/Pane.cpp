#include "nw4hbm/lyt.h"
#include "nw4hbm/lyt_animation.h"

#include "revolution/gx.h"
#include "revolution/mtx.h"
#include <string.h>

namespace nw4hbm {
namespace lyt {

namespace {

// The panes have Y down
void ReverseYAxis(math::MTX34* matrix) {
    matrix->m[0][1] = -matrix->m[0][1];
    matrix->m[1][1] = -matrix->m[1][1];
    matrix->m[2][1] = -matrix->m[2][1];
}

} // namespace

ut::detail::RuntimeTypeInfo Pane::typeInfo(NULL);

static const float DEGREES_TO_RADIANS = 3.1415927f / 180.0f;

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
}

Pane::~Pane() {
    for (PaneList::Iterator it = children_.GetBeginIter(); it != children_.GetEndIter();) {
        PaneList::Iterator current = it++;
        children_.Erase(current);
        if (!current->IsUserAllocated()) {
            current->~Pane();
            Layout::FreeMemory(&*current);
        }
    }
    UnbindAnimationSelf(NULL);
    if (material_ != NULL && !material_->IsUserAllocated()) {
        material_->~Material();
        Layout::FreeMemory(material_);
    }
}

void Pane::SetName(const char* name) {
    strncpy(name_, name, sizeof(name_));
}

void Pane::SetUserData(const char* data) {
    strncpy(userData_, data, sizeof(userData_));
}

void Pane::AppendChild(Pane* child) {
    InsertChild(children_.GetEndIter(), child);
}

void Pane::InsertChild(PaneList::Iterator next, Pane* child) {
    children_.Insert(next, child);
    child->parent_ = this;
}

ut::Rect Pane::GetPaneRect(const DrawInfo& info) const {
    ut::Rect rect;
    math::VEC2 corner = GetVtxPos();
    rect.left = corner.x;
    rect.top = corner.y;
    rect.right = rect.left + size_.width;
    rect.bottom = rect.top + size_.height;
    if (info.IsYAxisUp()) {
        rect.top = -rect.top;
        rect.bottom = -rect.bottom;
    }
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
            Pane* pane = it->FindPaneByName(name, true);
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
            Material* material = it->FindMaterialByName(name, true);
            if (material != NULL) {
                return material;
            }
        }
    }
    return NULL;
}

void Pane::CalculateMtx(const DrawInfo& info) {
    const float inverseAlpha = 1.0f / 255.0f;

    if (!IsVisible() && !info.IsInvisiblePaneCalculateMtx()) {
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
        childInfo.SetGlobalAlpha(globalAlpha * alpha_ * inverseAlpha);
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
    if (IsVisible()) {
        DrawSelf(info);
        for (PaneList::Iterator it = children_.GetBeginIter(); it != children_.GetEndIter(); ++it) {
            it->Draw(info);
        }
    }
}

void Pane::DrawSelf(const DrawInfo& info) {
    if (parent_ != NULL && info.IsDebugDrawMode()) {
        LoadMtx(info);
        detail::DrawLine(GetVtxPos(), size_, 0x00FF00FF);
    }
}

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

void Pane::BindAnimation(AnimTransform* animation, bool recursive) {
    animation->Bind(this, recursive);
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
    for (AnimationLinkList::Iterator it = animations_.GetBeginIter(); it != animations_.GetEndIter();) {
        AnimationLinkList::Iterator current = it++;
        if (animation == NULL || current->GetAnimTransform() == animation) {
            animations_.Erase(current);
            current->Reset();
        }
    }
}

void Pane::AddAnimationLink(AnimationLink* link) {
    animations_.PushBack(link);
}

AnimationLink* Pane::FindAnimationLink(AnimTransform* animation) {
    AnimationLink* link = detail::FindAnimationLink(&animations_, animation);
    if (link != NULL) {
        return link;
    }
    if (material_ != NULL) {
        link = material_->FindAnimationLink(animation);
        if (link != NULL) {
            return link;
        }
    }
    return NULL;
}

void Pane::SetAnimationEnable(AnimTransform* animation, bool enable, bool recursive) {
    AnimationLink* link = detail::FindAnimationLink(&animations_, animation);
    if (link != NULL) {
        link->SetEnable(enable);
    }
    if (material_ != NULL) {
        material_->SetAnimationEnable(animation, enable);
    }
    if (recursive) {
        for (PaneList::Iterator it = children_.GetBeginIter(); it != children_.GetEndIter(); ++it) {
            it->SetAnimationEnable(animation, enable, recursive);
        }
    }
}

void Pane::LoadMtx(const DrawInfo& info) {
    math::MTX34 viewMatrix;
    const float(*matrix)[4] = NULL;
    if (info.IsMultipleViewMtxOnDraw()) {
        math::MTX34Mult(&viewMatrix, &info.GetViewMtx(), &globalMatrix_);
        if (info.IsYAxisUp()) {
            ReverseYAxis(&viewMatrix);
        }
        matrix = viewMatrix;
    } else if (info.IsYAxisUp()) {
        math::MTX34Copy(&viewMatrix, &globalMatrix_);
        ReverseYAxis(&viewMatrix);
        matrix = viewMatrix;
    } else {
        matrix = globalMatrix_;
    }
    GXLoadPosMtxImm(matrix, GX_PNMTX0);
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
        corner.y = -size_.height / 2;
        break;
    case 2:
        corner.y = -size_.height;
        break;
    }
    return corner;
}

Material* Pane::GetMaterial() const {
    return material_;
}

} // namespace lyt
} // namespace nw4hbm
