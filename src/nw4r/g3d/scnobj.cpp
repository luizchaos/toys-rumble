#include <algorithm>

#include "nw4r/g3d.h"

namespace nw4r {
namespace g3d {

NW4R_G3D_TYPE_DEF(ScnObj);
NW4R_G3D_TYPE_DEF(ScnLeaf);
NW4R_G3D_TYPE_DEF(ScnGroup);

const math::FRUSTUM* gpCullingFrustum = NULL;

void ScnObj::CalcWorldMtx(const math::MTX34* parent, u32* param) {
    if (param != NULL && (*param & SCNOBJFLAG_DISABLE_CALC_WORLD)) {
        *param &= ~SCNOBJFLAG_DISABLE_CALC_WORLD;
        return;
    }
    if (parent != NULL) {
        if (TestScnObjFlag(SCNOBJFLAG_MTX_LOCAL_IDENTITY)) {
            math::MTX34Copy(&transforms_[MTX_WORLD], parent);
        } else {
            math::MTX34Mult(&transforms_[MTX_WORLD], parent, &transforms_[MTX_LOCAL]);
        }
    } else {
        math::MTX34Copy(&transforms_[MTX_WORLD], &transforms_[MTX_LOCAL]);
    }
    if (TestScnObjFlag(SCNOBJFLAG_ENABLE_CULLING)) {
        volumes_[BOUNDINGVOLUME_AABB_WORLD].Set(&volumes_[BOUNDINGVOLUME_AABB_LOCAL], &transforms_[MTX_WORLD]);
    }
}

void ScnObj::CalcViewMtx(const math::MTX34* camera) {
    math::MTX34Mult(&transforms_[MTX_VIEW], camera, &transforms_[MTX_WORLD]);
}

ScnObj::ScnObj(MEMAllocator* allocator)
    : G3dObj(allocator, NULL),
      flags_(0),
      priorityOpaque_(128),
      priorityTranslucent_(128),
      unused_(0),
      unusedToo_(0),
      callback_(NULL),
      callbackTiming_(0),
      callbackDeleteOption_(FALSE),
      callbackOperations_(0) {
    SetScnObjFlag(SCNOBJFLAG_MTX_LOCAL_IDENTITY, TRUE);
    math::MTX34Identity(&transforms_[MTX_LOCAL]);
    math::MTX34Identity(&transforms_[MTX_WORLD]);
    math::MTX34Identity(&transforms_[MTX_VIEW]);
    volumes_[BOUNDINGVOLUME_AABB_LOCAL].min = math::VEC3(0.0f, 0.0f, 0.0f);
    volumes_[BOUNDINGVOLUME_AABB_LOCAL].max = math::VEC3(0.0f, 0.0f, 0.0f);
    volumes_[BOUNDINGVOLUME_AABB_WORLD].min = math::VEC3(0.0f, 0.0f, 0.0f);
    volumes_[BOUNDINGVOLUME_AABB_WORLD].max = math::VEC3(0.0f, 0.0f, 0.0f);
}

ScnObj::~ScnObj() {
    if (callback_ == NULL) {
        return;
    }
    switch (callbackDeleteOption_) {
    case TRUE: {
        delete callback_;
        break;
    }
    }
}

bool ScnObj::SetScnObjOption(u32 option, u32 value) {
    switch (option) {
    case OPTION_DISABLE_GATHER_SCNOBJ: {
        SetScnObjFlag(SCNOBJFLAG_DISABLE_GATHER_SCNOBJ, value);
        break;
    }
    case OPTION_DISABLE_CALC_WORLD: {
        SetScnObjFlag(SCNOBJFLAG_DISABLE_CALC_WORLD, value);
        break;
    }
    case OPTION_DISABLE_CALC_MAT: {
        SetScnObjFlag(SCNOBJFLAG_DISABLE_CALC_MAT, value);
        break;
    }
    case OPTION_DISABLE_CALC_VTX: {
        SetScnObjFlag(SCNOBJFLAG_DISABLE_CALC_VTX, value);
        break;
    }
    case OPTION_DISABLE_CALC_VIEW: {
        SetScnObjFlag(SCNOBJFLAG_DISABLE_CALC_VIEW, value);
        break;
    }
    case OPTION_DISABLE_DRAW_OPA: {
        SetScnObjFlag(SCNOBJFLAG_DISABLE_DRAW_OPA, value);
        break;
    }
    case OPTION_DISABLE_DRAW_XLU: {
        SetScnObjFlag(SCNOBJFLAG_DISABLE_DRAW_XLU, value);
        break;
    }
    case OPTION_DISABLE_UPDATEFRAME: {
        SetScnObjFlag(SCNOBJFLAG_DISABLE_UPDATEFRAME, value);
        break;
    }
    case OPTION_ENABLE_CULLING: {
        SetScnObjFlag(SCNOBJFLAG_ENABLE_CULLING, value);
        break;
    }
    default: {
        return false;
    }
    }
    return true;
}

bool ScnObj::GetScnObjOption(u32 option, u32* value) const {
    if (value == NULL) {
        return false;
    }
    switch (option) {
    case OPTION_DISABLE_GATHER_SCNOBJ: {
        *value = TestScnObjFlag(SCNOBJFLAG_DISABLE_GATHER_SCNOBJ);
        break;
    }
    case OPTION_DISABLE_CALC_WORLD: {
        *value = TestScnObjFlag(SCNOBJFLAG_DISABLE_CALC_WORLD);
        break;
    }
    case OPTION_DISABLE_CALC_MAT: {
        *value = TestScnObjFlag(SCNOBJFLAG_DISABLE_CALC_MAT);
        break;
    }
    case OPTION_DISABLE_CALC_VTX: {
        *value = TestScnObjFlag(SCNOBJFLAG_DISABLE_CALC_VTX);
        break;
    }
    case OPTION_DISABLE_CALC_VIEW: {
        *value = TestScnObjFlag(SCNOBJFLAG_DISABLE_CALC_VIEW);
        break;
    }
    case OPTION_DISABLE_DRAW_OPA: {
        *value = TestScnObjFlag(SCNOBJFLAG_DISABLE_DRAW_OPA);
        break;
    }
    case OPTION_DISABLE_DRAW_XLU: {
        *value = TestScnObjFlag(SCNOBJFLAG_DISABLE_DRAW_XLU);
        break;
    }
    case OPTION_DISABLE_UPDATEFRAME: {
        *value = TestScnObjFlag(SCNOBJFLAG_DISABLE_UPDATEFRAME);
        break;
    }
    case OPTION_ENABLE_CULLING: {
        *value = TestScnObjFlag(SCNOBJFLAG_ENABLE_CULLING);
        break;
    }
    default: {
        return false;
    }
    }
    return true;
}

bool ScnObj::SetMtx(ScnObjMtxType type, const math::MTX34* mtx) {
    if (static_cast<u32>(type) < MTX_TYPE_MAX) {
        if (mtx != NULL) {
            if (type == MTX_LOCAL) {
                SetScnObjFlag(SCNOBJFLAG_MTX_LOCAL_IDENTITY, FALSE);
            }
            math::MTX34Copy(&transforms_[type], mtx);
        } else {
            if (type == MTX_LOCAL) {
                SetScnObjFlag(SCNOBJFLAG_MTX_LOCAL_IDENTITY, TRUE);
            }
            math::MTX34Identity(&transforms_[type]);
        }
        return true;
    }
    return false;
}

bool ScnObj::SetMtx(ScnObjMtxType type, const math::MTX34& mtx) {
    if (static_cast<u32>(type) < MTX_TYPE_MAX) {
        if (type == MTX_LOCAL) {
            SetScnObjFlag(SCNOBJFLAG_MTX_LOCAL_IDENTITY, FALSE);
        }
        math::MTX34Copy(&transforms_[type], &mtx);
        return true;
    }
    return false;
}

bool ScnObj::GetMtx(ScnObjMtxType type, math::MTX34* mtx) const {
    if (mtx != NULL && static_cast<u32>(type) < MTX_TYPE_MAX) {
        math::MTX34Copy(mtx, &transforms_[type]);
        return true;
    }
    return false;
}

// The opaque objects go from front to back, and the translucent ones from back to front
float ScnObj::GetValueForSortOpa() const {
    return -transforms_[MTX_VIEW].m[2][3];
}

float ScnObj::GetValueForSortXlu() const {
    return transforms_[MTX_VIEW].m[2][3];
}

void ScnObj::SetPriorityDrawOpa(int priority) {
    if (priority < 0) {
        priority = 0;
    } else if (priority > 255) {
        priority = 255;
    }
    priorityOpaque_ = priority;
}

void ScnObj::SetPriorityDrawXlu(int priority) {
    if (priority < 0) {
        priority = 0;
    } else if (priority > 255) {
        priority = 255;
    }
    priorityTranslucent_ = priority;
}

void ScnObj::EnableScnObjCallbackTiming(Timing timing) {
    if (timing & CALLBACK_TIMING_A) {
        callbackTiming_ |= CALLBACK_TIMING_A;
    }
    if (timing & CALLBACK_TIMING_B) {
        callbackTiming_ |= CALLBACK_TIMING_B;
    }
    if (timing & CALLBACK_TIMING_C) {
        callbackTiming_ |= CALLBACK_TIMING_C;
    }
}

void ScnObj::DisableScnObjCallbackTiming(Timing timing) {
    if (timing & CALLBACK_TIMING_A) {
        callbackTiming_ &= ~CALLBACK_TIMING_A;
    }
    if (timing & CALLBACK_TIMING_B) {
        callbackTiming_ &= ~CALLBACK_TIMING_B;
    }
    if (timing & CALLBACK_TIMING_C) {
        callbackTiming_ &= ~CALLBACK_TIMING_C;
    }
}

void ScnObj::EnableScnObjCallbackExecOp(ExecOp operation) {
    callbackOperations_ |= static_cast<u16>(operation);
}

bool ScnObj::SetBoundingVolume(ScnObjBoundingVolumeType type, const math::AABB* volume) {
    if (volume != NULL) {
        if (type < BOUNDINGVOLUME_MAX) {
            volumes_[type] = *volume;
            return SetScnObjOption(OPTION_ENABLE_CULLING, TRUE);
        }
        return false;
    }
    return SetScnObjOption(OPTION_ENABLE_CULLING, FALSE);
}

bool ScnObj::GetBoundingVolume(ScnObjBoundingVolumeType type, math::AABB* volume) const {
    if (volume != NULL) {
        if (type < BOUNDINGVOLUME_MAX) {
            *volume = volumes_[type];
            return true;
        }
        return false;
    }
    return false;
}

ScnObj::ForEachResult ScnLeaf::ForEach(ForEachFunc function, void* info, bool postOrder) {
    return function(this, info) != FOREACHRESULT_CONTINUE ? FOREACHRESULT_OK : FOREACHRESULT_CONTINUE;
}

bool ScnLeaf::SetScnObjOption(u32 option, u32 value) {
    switch (option) {
    case OPTION_DISABLE_DRAW_ALL: {
        SetScnObjFlag(SCNOBJFLAG_DISABLE_DRAW, value);
        break;
    }
    default: {
        return ScnObj::SetScnObjOption(option, value);
    }
    }
    return true;
}

bool ScnLeaf::GetScnObjOption(u32 option, u32* value) const {
    if (value == NULL) {
        return false;
    }
    switch (option) {
    case OPTION_DISABLE_DRAW_ALL: {
        *value = TestScnObjFlag(SCNOBJFLAG_DISABLE_DRAW);
        break;
    }
    default: {
        return ScnObj::GetScnObjOption(option, value);
    }
    }
    return true;
}

void ScnLeaf::CalcWorldMtx(const math::MTX34* parent, u32* param) {
    if (param != NULL && (*param & SCNOBJFLAG_DISABLE_CALC_WORLD)) {
        *param &= ~SCNOBJFLAG_DISABLE_CALC_WORLD;
        return;
    }
    ScnObj::CalcWorldMtx(parent, param);
    math::MTX34Scale(&transforms_[MTX_WORLD], &transforms_[MTX_WORLD], &scale_);
    if (TestScnObjFlag(SCNOBJFLAG_ENABLE_CULLING)) {
        volumes_[BOUNDINGVOLUME_AABB_WORLD].Set(&volumes_[BOUNDINGVOLUME_AABB_LOCAL], &transforms_[MTX_WORLD]);
    }
}

ScnLeaf::ScaleProperty ScnLeaf::GetScaleProperty() const {
    if (scale_.x == scale_.y) {
        if (scale_.y == scale_.z) {
            if (scale_.x == 1.0f) {
                return NOT_SCALED;
            }
            return UNIFORM_SCALED;
        }
    }
    return NONUNIFORM_SCALED;
}

void ScnLeaf::DefG3dProcScnLeaf(u32 task, u32 param, void* info) {
    switch (task) {
    case G3DPROC_CALC_WORLD: {
        CheckCallback_CALC_WORLD(CALLBACK_TIMING_A, param, info);
        CalcWorldMtx(static_cast<math::MTX34*>(info), &param);
        CheckCallback_CALC_WORLD(CALLBACK_TIMING_B, param, info);
        CheckCallback_CALC_WORLD(CALLBACK_TIMING_C, param, info);
        break;
    }
    case G3DPROC_CALC_MAT: {
        CheckCallback_CALC_MAT(CALLBACK_TIMING_A, param, info);
        CheckCallback_CALC_MAT(CALLBACK_TIMING_C, param, info);
        break;
    }
    case G3DPROC_CALC_VIEW: {
        CheckCallback_CALC_VIEW(CALLBACK_TIMING_A, param, info);
        CalcViewMtx(static_cast<math::MTX34*>(info));
        CheckCallback_CALC_VIEW(CALLBACK_TIMING_B, param, info);
        CheckCallback_CALC_VIEW(CALLBACK_TIMING_C, param, info);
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
    case G3DPROC_GATHER_SCNOBJ:
    case G3DPROC_DRAW_OPA:
    case G3DPROC_DRAW_XLU:
    case G3DPROC_UPDATEFRAME:
    case G3DPROC_CHILD_DETACHED:
    case G3DPROC_ZSORT: {
        break;
    }
    }
}

ScnGroup* ScnGroup::Construct(MEMAllocator* allocator, u32* size, u32 childCapacity) {
    ScnGroup* group = NULL;
    u32 groupSize = sizeof(ScnGroup);
    u32 childrenSize = childCapacity * sizeof(ScnObj*);
    u32 total = detail::GetAligned4(groupSize + childrenSize);
    if (size != NULL) {
        *size = total;
    }
    if (allocator != NULL) {
        u8* memory = reinterpret_cast<u8*>(Alloc(allocator, total));
        if (memory == NULL) {
            return NULL;
        }
        group = new (memory) ScnGroup(allocator, reinterpret_cast<ScnObj**>(memory + groupSize), childCapacity);
    }
    return group;
}

ScnObj::ForEachResult ScnGroup::ForEach(ForEachFunc function, void* info, bool postOrder) {
    ForEachResult result;
    if (postOrder) {
        for (u32 i = 0; i < GetChildCount(); i++) {
            result = children_[i]->ForEach(function, info, false);
            if (result == FOREACHRESULT_CONTINUE) {
                return FOREACHRESULT_CONTINUE;
            }
        }
        result = function(this, info);
        return result == FOREACHRESULT_CONTINUE ? FOREACHRESULT_CONTINUE : FOREACHRESULT_OK;
    } else {
        result = function(this, info);
        if (result == FOREACHRESULT_OK) {
            for (u32 i = 0; i < GetChildCount(); i++) {
                result = children_[i]->ForEach(function, info, false);
                if (result == FOREACHRESULT_CONTINUE) {
                    return FOREACHRESULT_CONTINUE;
                }
            }
            return FOREACHRESULT_OK;
        }
        return result == FOREACHRESULT_CONTINUE ? FOREACHRESULT_CONTINUE : FOREACHRESULT_OK;
    }
}

void ScnGroup::ScnGroup_G3DPROC_GATHER_SCNOBJ(u32 param, IScnObjGather* gather) {
    IScnObjGather::CullingStatus status = gather->Add(this, !TestScnObjFlag(SCNOBJFLAG_NOT_GATHER_DRAW_OPA),
                                                      !TestScnObjFlag(SCNOBJFLAG_NOT_GATHER_DRAW_XLU));
    if (status == IScnObjGather::CULLINGSTATUS_INTERSECT) {
        for (u32 i = 0; i < childCount_; i++) {
            children_[i]->G3dProc(G3DPROC_GATHER_SCNOBJ, param, gather);
        }
    } else if (status == IScnObjGather::CULLINGSTATUS_INSIDE) {
        // The camera sees all the group, so it sees every child
        const math::FRUSTUM* frustum = gpCullingFrustum;
        gpCullingFrustum = NULL;
        for (u32 i = 0; i < childCount_; i++) {
            children_[i]->G3dProc(G3DPROC_GATHER_SCNOBJ, param, gather);
        }
        gpCullingFrustum = frustum;
    }
}

void ScnGroup::ScnGroup_G3DPROC_CALC_WORLD(u32 param, const math::MTX34* parent) {
    CheckCallback_CALC_WORLD(CALLBACK_TIMING_A, param, const_cast<math::MTX34*>(parent));
    CalcWorldMtx(parent, &param);
    CheckCallback_CALC_WORLD(CALLBACK_TIMING_B, param, const_cast<math::MTX34*>(parent));
    math::MTX34* world = const_cast<math::MTX34*>(GetMtxPtr(MTX_WORLD));
    for (u32 i = 0; i < childCount_; i++) {
        children_[i]->G3dProc(G3DPROC_CALC_WORLD, param, world);
    }
    CheckCallback_CALC_WORLD(CALLBACK_TIMING_C, param, const_cast<math::MTX34*>(parent));
}

void ScnGroup::ScnGroup_G3DPROC_CALC_MAT(u32 param, void* info) {
    CheckCallback_CALC_MAT(CALLBACK_TIMING_A, param, info);
    for (u32 i = 0; i < childCount_; i++) {
        children_[i]->G3dProc(G3DPROC_CALC_MAT, param, info);
    }
    CheckCallback_CALC_MAT(CALLBACK_TIMING_C, param, info);
}

void ScnGroup::ScnGroup_G3DPROC_CALC_VIEW(u32 param, const math::MTX34* camera) {
    CheckCallback_CALC_VIEW(CALLBACK_TIMING_A, param, const_cast<math::MTX34*>(camera));
    CalcViewMtx(camera);
    CheckCallback_CALC_VIEW(CALLBACK_TIMING_B, param, const_cast<math::MTX34*>(camera));
    for (u32 i = 0; i < childCount_; i++) {
        children_[i]->G3dProc(G3DPROC_CALC_VIEW, param, const_cast<math::MTX34*>(camera));
    }
    CheckCallback_CALC_VIEW(CALLBACK_TIMING_C, param, const_cast<math::MTX34*>(camera));
}

void ScnGroup::G3dProc(u32 task, u32 param, void* info) {
    if (IsG3dProcDisabled(task)) {
        return;
    }
    DefG3dProcScnGroup(task, param, info);
}

void ScnGroup::DefG3dProcScnGroup(u32 task, u32 param, void* info) {
    switch (task) {
    case G3DPROC_GATHER_SCNOBJ: {
        ScnGroup_G3DPROC_GATHER_SCNOBJ(param, static_cast<IScnObjGather*>(info));
        break;
    }
    case G3DPROC_CALC_WORLD: {
        ScnGroup_G3DPROC_CALC_WORLD(param, static_cast<math::MTX34*>(info));
        break;
    }
    case G3DPROC_CALC_MAT: {
        ScnGroup_G3DPROC_CALC_MAT(param, info);
        break;
    }
    case G3DPROC_CALC_VIEW: {
        ScnGroup_G3DPROC_CALC_VIEW(param, static_cast<math::MTX34*>(info));
        break;
    }
    case G3DPROC_DRAW_OPA:
    case G3DPROC_DRAW_XLU: {
        return;
    }
    case G3DPROC_CHILD_DETACHED: {
        Remove(static_cast<ScnObj*>(info));
        break;
    }
    case G3DPROC_DETACH_PARENT: {
        SetParent(NULL);
        break;
    }
    case G3DPROC_ATTACH_PARENT: {
        SetParent(static_cast<ScnObj*>(info));
        break;
    }
    case G3DPROC_UPDATEFRAME:
    case G3DPROC_ZSORT:
    default: {
        for (u32 i = 0; i < childCount_; i++) {
            children_[i]->G3dProc(task, param, info);
        }
        break;
    }
    }
}

bool ScnGroup::Insert(u32 index, ScnObj* object) {
    if (index <= childCount_ && childCount_ < childCapacity_ && object != NULL && object->GetParent() == NULL) {
        for (u32 i = childCount_; i > index; i--) {
            children_[i] = children_[i - 1];
        }
        children_[index] = object;
        object->G3dProc(G3DPROC_ATTACH_PARENT, 0, this);
        childCount_++;
        return true;
    }
    return false;
}

ScnObj* ScnGroup::Remove(u32 index) {
    if (index < childCount_) {
        ScnObj* object = children_[index];
        object->G3dProc(G3DPROC_DETACH_PARENT, 0, this);
        for (u32 i = index; i < childCount_ - 1; i++) {
            children_[i] = children_[i + 1];
        }
        childCount_--;
        return object;
    }
    return NULL;
}

bool ScnGroup::Remove(ScnObj* object) {
    ScnObj** place = std::find(children_, children_ + childCount_, object);
    if (place != children_ + childCount_) {
        return Remove(place - children_) != NULL;
    }
    return false;
}

ScnGroup::ScnGroup(MEMAllocator* allocator, ScnObj** children, u32 childCapacity)
    : ScnObj(allocator), children_(children), childCapacity_(childCapacity), childCount_(0) {
    SetScnObjFlag(SCNOBJFLAG_NOT_GATHER_DRAW_OPA, TRUE);
    SetScnObjFlag(SCNOBJFLAG_NOT_GATHER_DRAW_XLU, TRUE);
}

ScnGroup::~ScnGroup() {
    Clear();
}

} // namespace g3d
} // namespace nw4r
