#include "game/animation/AnmObjChrGroup.h"

namespace nw4r {
namespace g3d {

NW4R_G3D_TYPE_DEF(AnmObjChrGroup);

AnmObjChrGroup::AnmObjChrGroup(MEMAllocator* allocator, ResMdl model, u16* binding, int bindingCount,
                               AnmObjChr** children, int childCount)
    : AnmObjChr(allocator, binding, bindingCount), model_(model), childCount_(childCount), children_(children) {
    for (int i = 0; i < childCount_; i++) {
        children_[i] = NULL;
    }
    SetRootScale(math::VEC3(1.0f, 1.0f, 1.0f));
}

AnmObjChrGroup::~AnmObjChrGroup() {
    DetachAllChildren();
}

// In a group, the binding of a node only says if some child moves it: 0 or BINDING_UNDEFINED

AnmObjChr* AnmObjChrGroup::AttachChild(int index, AnmObjChr* child) {
    AnmObjChr* old = DetachChild(index);

    bool bound = false;
    for (u32 node = 0; node < bindingCount_; node++) {
        if (child->TestDefined(node)) {
            bound = true;
            binding_[node] = 0;
        }
    }
    if (bound) {
        SetAnmFlag(FLAG_ANM_BOUND, true);
    }

    children_[index] = child;
    child->G3dProc(G3DPROC_ATTACH_PARENT, 0, this);
    return old;
}

AnmObjChr* AnmObjChrGroup::DetachChild(int index) {
    AnmObjChr* old = children_[index];
    if (old != NULL) {
        old->G3dProc(G3DPROC_DETACH_PARENT, 0, this);
        children_[index] = NULL;

        bool bound = false;
        for (u32 node = 0; node < bindingCount_; node++) {
            u16 binding = BINDING_UNDEFINED;
            for (int i = 0; i < childCount_; i++) {
                AnmObjChr* child = children_[i];
                if (child != NULL && child->TestDefined(node)) {
                    bound = true;
                    binding = 0;
                    break;
                }
            }
            binding_[node] = binding;
        }
        if (!bound) {
            SetAnmFlag(FLAG_ANM_BOUND, false);
        }
    }
    return old;
}

void AnmObjChrGroup::DetachAllChildren() {
    for (int i = 0; i < childCount_; i++) {
        DetachChild(i);
    }
}

void AnmObjChrGroup::UpdateFrame() {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->UpdateFrame();
        }
    }
}

void AnmObjChrGroup::SetFrame(float frame) {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->SetFrame(frame);
        }
    }
}

float AnmObjChrGroup::GetFrame() const {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            return children_[i]->GetFrame();
        }
    }
    return 0.0f;
}

void AnmObjChrGroup::SetUpdateRate(float rate) {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->SetUpdateRate(rate);
        }
    }
}

float AnmObjChrGroup::GetUpdateRate() const {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            return children_[i]->GetUpdateRate();
        }
    }
    return 1.0f;
}

bool AnmObjChrGroup::Bind(const ResMdl model) {
    bool bound = false;
    for (int i = 0; i < childCount_; i++) {
        AnmObjChr* child = children_[i];
        if (child != NULL) {
            bool childBound = child->Bind(model);
            bound = bound || childBound;
            for (u32 node = 0; node < bindingCount_; node++) {
                if (child->TestDefined(node)) {
                    binding_[node] = 0;
                }
            }
        }
    }
    SetAnmFlag(FLAG_ANM_BOUND, true);
    return bound;
}

bool AnmObjChrGroup::Bind(const ResMdl model, u32 firstNode, BindOption option) {
    bool bound = false;
    for (int i = 0; i < childCount_; i++) {
        AnmObjChr* child = children_[i];
        if (child != NULL) {
            bool childBound = child->Bind(model, firstNode, option);
            bound = bound || childBound;
            for (u32 node = 0; node < bindingCount_; node++) {
                if (child->TestDefined(node)) {
                    binding_[node] = 0;
                }
            }
        }
    }
    SetAnmFlag(FLAG_ANM_BOUND, true);
    return bound;
}

void AnmObjChrGroup::Release() {
    for (int i = 0; i < childCount_; i++) {
        if (children_[i] != NULL) {
            children_[i]->Release();
        }
    }
    AnmObjChr::Release();
}

void AnmObjChrGroup::Release(const ResMdl model, u32 firstNode, BindOption option) {
    for (int i = 0; i < childCount_; i++) {
        AnmObjChr* child = children_[i];
        if (child != NULL) {
            child->Release(model, firstNode, option);
        }
    }

    // Start again with the nodes that the children still move
    AnmObjChr::Release();
    for (int i = 0; i < childCount_; i++) {
        AnmObjChr* child = children_[i];
        if (child != NULL) {
            for (u32 node = 0; node < bindingCount_; node++) {
                if (child->TestDefined(node)) {
                    binding_[node] = 0;
                }
            }
        }
    }
}

void AnmObjChrGroup::G3dProc(u32 task, u32, void* info) {
    switch (task) {
        case G3DPROC_CHILD_DETACHED:
            for (int i = 0; i < childCount_; i++) {
                if (children_[i] == info) {
                    DetachChild(i);
                    return;
                }
            }
            break;
        case G3DPROC_DETACH_PARENT:
            SetParent(NULL);
            break;
        case G3DPROC_ATTACH_PARENT:
            SetParent(static_cast<G3dObj*>(info));
            break;
    }
}

void AnmObjChrGroup::SetRootScale(const math::VEC3& scale) {
    rootScale_ = scale;
    rootScaleFlags_ = 0;
    if (rootScale_.x == 1.0f && rootScale_.y == 1.0f && rootScale_.z == 1.0f) {
        rootScaleFlags_ |= ChrAnmResult::FLAG_SCALE_ONE;
    }
    if (rootScale_.x == rootScale_.y && rootScale_.y == rootScale_.z) {
        rootScaleFlags_ |= ChrAnmResult::FLAG_SCALE_UNIFORM;
    }
}

const ChrAnmResult* AnmObjChrGroup::ApplyRootScale(ChrAnmResult* result, u32 node) const {
    if (node == 0) {
        if (result->flags & ChrAnmResult::FLAG_ANM_EXISTS) {
            if (rootScaleFlags_ != (ChrAnmResult::FLAG_SCALE_ONE | ChrAnmResult::FLAG_SCALE_UNIFORM)) {
                if (rootScaleFlags_ == ChrAnmResult::FLAG_SCALE_UNIFORM) {
                    result->flags &= ~(ChrAnmResult::FLAG_MTX_IDENT | ChrAnmResult::FLAG_SCALE_ONE);
                } else {
                    result->flags &= ~(ChrAnmResult::FLAG_MTX_IDENT | ChrAnmResult::FLAG_SCALE_ONE |
                                       ChrAnmResult::FLAG_SCALE_UNIFORM);
                }
                result->scale.x *= rootScale_.x;
                result->scale.y *= rootScale_.y;
                result->scale.z *= rootScale_.z;
            }
        } else {
            // Without animation, the root only has the scale. The rest comes from the model.
            result->flags = rootScaleFlags_ | ChrAnmResult::FLAG_ANM_EXISTS | ChrAnmResult::FLAG_PATCH_ROT |
                            ChrAnmResult::FLAG_PATCH_TRANS;
            result->scale = rootScale_;
            model_.GetResNode(0).PatchChrAnmResult(result);
        }
    }
    return result;
}

} // namespace g3d
} // namespace nw4r
