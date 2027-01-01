#include <new>

#include "nw4r/g3d_draw.h"

namespace nw4r {
namespace g3d {

NW4R_G3D_TYPE_DEF(ScnGroupEx);

namespace detail {

// Divides the objects between the list of a group and the one of the scene
class GatherProxy : public IScnObjGather {
public:
    GatherProxy(IScnObjGather* scene, ModelDrawGather* group) : scene_(scene), group_(group) {}
    virtual ~GatherProxy();

    virtual CullingStatus Add(ScnObj* object, bool isOpaque, bool isTranslucent);
    virtual void Clear() {}
    virtual void ZSort() {}
    virtual void Sort() {}
    virtual void Sort(LessThanFunc opaque, LessThanFunc translucent) {}
    virtual void DrawOpa(ResMdlDrawMode* mode) {}
    virtual void DrawXlu(ResMdlDrawMode* mode) {}
    virtual CheckStatus CheckScnObj(ScnObj* object);

private:
    IScnObjGather* scene_;
    ModelDrawGather* group_;
};

// The objects of a group that have its model
class ModelDrawGather : public ScnObjGather {
public:
    ModelDrawGather(ScnObj** opaque, ScnObj** translucent, u32 capacity, ResMdl model);
    virtual ~ModelDrawGather() {}

    virtual void DrawOpa(ResMdlDrawMode* mode);
    virtual void DrawXlu(ResMdlDrawMode* mode);
    virtual CheckStatus CheckScnObj(ScnObj* object);
    virtual void SetResMdl(ResMdl model) {
        if (model != model_) {
            drawOpa_ = model.IsValid() ? model.GetResByteCode("DrawOpa") : NULL;
            drawXlu_ = model.IsValid() ? model.GetResByteCode("DrawXlu") : NULL;
            model_ = model;
            Clear();
        }
    }
    virtual ResMdl GetResMdl() const;
    virtual u32 GetSignature() const;
    virtual bool IsSameResource(const ModelDrawGather* other) const;

    bool MatchesGroup(ScnObj* object) const {
        ScnGroupEx* group = G3dObj::DynamicCast<ScnGroupEx>(object);
        return group != NULL && IsSameResource(group->GetGather());
    }

private:
    void Draw(const u8* code, u32 count, ScnObj** objects, ResMdlDrawMode* mode, bool isOpaque);

    ResMdl model_;
    const u8* drawOpa_;
    const u8* drawXlu_;
};

IScnObjGather::CheckStatus GatherProxy::CheckScnObj(ScnObj* object) {
    return CHECKSTATUS_GATHER_SCNOBJ;
}

IScnObjGather::CullingStatus GatherProxy::Add(ScnObj* object, bool isOpaque, bool isTranslucent) {
    if (group_->CheckScnObj(object) == CHECKSTATUS_GATHER_SCNOBJ) {
        return group_->Add(object, isOpaque, isTranslucent);
    }
    ModelDrawGather* group = group_;
    if (group->MatchesGroup(object)) {
        return CULLINGSTATUS_INTERSECT;
    }
    return scene_->Add(object, isOpaque, isTranslucent);
}

void ModelDrawGather::DrawOpa(ResMdlDrawMode* mode) {
    if (drawOpa_ != NULL) {
        Draw(drawOpa_, opaqueCount_, opaque_, mode, true);
    }
}

void ModelDrawGather::DrawXlu(ResMdlDrawMode* mode) {
    if (drawXlu_ != NULL) {
        Draw(drawXlu_, translucentCount_, translucent_, mode, false);
    }
}

// Animations of the materials or of the shape would need a material for each object
IScnObjGather::CheckStatus ModelDrawGather::CheckScnObj(ScnObj* object) {
    ScnMdlSimple* model = G3dObj::DynamicCast<ScnMdlSimple>(object);
    return model != NULL && model->GetResMdl() == GetResMdl() &&
                   model->GetAnmObj(ScnMdlSimple::ANMOBJTYPE_MATCLR) == NULL &&
                   model->GetAnmObj(ScnMdlSimple::ANMOBJTYPE_TEXPAT) == NULL &&
                   model->GetAnmObj(ScnMdlSimple::ANMOBJTYPE_TEXSRT) == NULL &&
                   model->GetAnmObj(ScnMdlSimple::ANMOBJTYPE_SHP) == NULL
               ? CHECKSTATUS_GATHER_SCNOBJ
               : CHECKSTATUS_IGNORE_SCNOBJ;
}

ResMdl ModelDrawGather::GetResMdl() const {
    return model_;
}

void ModelDrawGather::Draw(const u8* code, u32 count, ScnObj** objects, ResMdlDrawMode* mode, bool isOpaque) {
    const u8 CODE_END = 1;
    const int CODE_SIZE = 8;

    ResMat previous(NULL);
    bool isMaterialIgnored = mode != NULL && (*mode & RESMDL_DRAWMODE_IGNORE_MATERIAL);
    while (*code != CODE_END) {
        ResMat material = GetResMdl().GetResMat((code[1] << 8) | code[2]);
        ResShp shape = GetResMdl().GetResShp((code[3] << 8) | code[4]);
        ResNode node = GetResMdl().GetResNode((code[5] << 8) | code[6]);
        bool isFirst = true;
        for (u32 i = 0; i < count; i++) {
            u32 isDisabled;
            objects[i]->GetScnObjOption(isOpaque ? ScnObj::OPTION_DISABLE_DRAW_OPA : ScnObj::OPTION_DISABLE_DRAW_XLU,
                                        &isDisabled);
            if (isDisabled != 0) {
                continue;
            }

            u32 control = DRAW1MAT1SHP_CTRL_NOPPCSYNC;
            if (mode != NULL && (*mode & RESMDL_DRAWMODE_FORCE_LIGHTOFF)) {
                control |= DRAW1MAT1SHP_CTRL_FORCE_LIGHTOFF;
            }
            ScnMdl* model = G3dObj::DynamicCast<ScnMdl>(objects[i]);
            if (model != NULL) {
                if (ScnMdl::CopiedVisAccess(model, node.GetID()).IsVisible()) {
                    G3DState::SetViewPosNrmMtxArray(model->GetViewPosMtxArray(), model->GetViewNrmMtxArray(),
                                                    model->GetViewTexMtxArray());
                    if (mode == NULL && (model->GetDrawMode() & RESMDL_DRAWMODE_FORCE_LIGHTOFF)) {
                        control |= DRAW1MAT1SHP_CTRL_FORCE_LIGHTOFF;
                    }
                    Draw1Mat1ShpDirectly(isMaterialIgnored || !isFirst || material == previous ? ResMat(NULL) : material,
                                         shape, NULL, NULL, control, NULL,
                                         GetIndMtxOp(material, node, shape));
                }
            } else if (node.IsVisible()) {
                ScnMdlSimple* model = G3dObj::DynamicCast<ScnMdlSimple>(objects[i]);
                G3DState::SetViewPosNrmMtxArray(model->GetViewPosMtxArray(), model->GetViewNrmMtxArray(),
                                                model->GetViewTexMtxArray());
                if (mode == NULL && (model->GetDrawMode() & RESMDL_DRAWMODE_FORCE_LIGHTOFF)) {
                    control |= DRAW1MAT1SHP_CTRL_FORCE_LIGHTOFF;
                }
                Draw1Mat1ShpDirectly(isMaterialIgnored || !isFirst || material == previous ? ResMat(NULL) : material,
                                     shape, NULL, NULL, control, NULL,
                                     GetIndMtxOp(material, node, shape));
            }
            isFirst = false;
        }
        previous = material;
        code += CODE_SIZE;
    }
}

bool ModelDrawGather::IsSameResource(const ModelDrawGather* other) const {
    if (GetSignature() == other->GetSignature() && other->model_.ptr() == model_.ptr()) {
        return true;
    }
    return false;
}

u32 ModelDrawGather::GetSignature() const {
    return 'SGEX';
}

ModelDrawGather::ModelDrawGather(ScnObj** opaque, ScnObj** translucent, u32 capacity, ResMdl model)
    : ScnObjGather(opaque, translucent, capacity),
      model_(model),
      drawOpa_(model.IsValid() ? model.GetResByteCode("DrawOpa") : NULL),
      drawXlu_(model.IsValid() ? model.GetResByteCode("DrawXlu") : NULL) {}

} // namespace detail

ScnGroupEx* ScnGroupEx::Construct(MEMAllocator* allocator, u32* size, u32 childCapacity, u32 modelCapacity,
                                  ResMdl model) {
    u32 groupSize = detail::GetAligned4(sizeof(ScnGroupEx) + childCapacity * sizeof(ScnObj*));
    u32 listSize = modelCapacity * sizeof(ScnObj*);
    ScnGroupEx* group = NULL;
    u32 gathererOffset = detail::GetAligned4(groupSize + listSize * 2);
    u32 total = detail::GetAligned4(gathererOffset + sizeof(detail::ModelDrawGather));
    if (size != NULL) {
        *size = total;
    }
    if (allocator != NULL) {
        u8* memory = static_cast<u8*>(Alloc(allocator, total));
        if (memory == NULL) {
            return NULL;
        }
        ScnObj** opaque = reinterpret_cast<ScnObj**>(memory + groupSize);
        detail::ModelDrawGather* gatherer = new (memory + gathererOffset)
            detail::ModelDrawGather(opaque, opaque + modelCapacity, modelCapacity, model);
        group = new (memory)
            ScnGroupEx(allocator, reinterpret_cast<ScnObj**>(memory + sizeof(ScnGroupEx)), childCapacity, gatherer);
    }
    return group;
}

namespace detail {

GatherProxy::~GatherProxy() {}

} // namespace detail

void ScnGroupEx::G3dProc(u32 task, u32 param, void* info) {
    if (IsG3dProcDisabled(task)) {
        return;
    }
    switch (task) {
    case G3DPROC_GATHER_SCNOBJ: {
        IScnObjGather* scene = static_cast<IScnObjGather*>(info);
        scene->Add(this, !TestScnObjFlag(SCNOBJFLAG_NOT_GATHER_DRAW_OPA),
                   !TestScnObjFlag(SCNOBJFLAG_NOT_GATHER_DRAW_XLU));
        gatherer_->Clear();
        detail::GatherProxy proxy(scene, gatherer_);
        for (u32 i = 0; i < GetChildCount(); i++) {
            (*this)[i]->G3dProc(task, param, &proxy);
        }
        break;
    }
    case G3DPROC_ZSORT: {
        switch (param) {
        case 0: {
            gatherer_->ZSort();
            break;
        }
        case 1: {
            gatherer_->Sort();
            break;
        }
        case 2: {
            // The second pointer has the two functions that compare
            IScnObjGather::LessThanFunc* functions = static_cast<IScnObjGather::LessThanFunc**>(info)[1];
            gatherer_->Sort(functions[0], functions[1]);
            break;
        }
        }
        DefG3dProcScnGroup(task, param, info);
        break;
    }
    case G3DPROC_DRAW_OPA: {
        CheckCallback_DRAW_OPA(CALLBACK_TIMING_A, param, info);
        gatherer_->DrawOpa(static_cast<ResMdlDrawMode*>(info));
        CheckCallback_DRAW_OPA(CALLBACK_TIMING_C, param, info);
        break;
    }
    case G3DPROC_DRAW_XLU: {
        CheckCallback_DRAW_XLU(CALLBACK_TIMING_A, param, info);
        gatherer_->DrawXlu(static_cast<ResMdlDrawMode*>(info));
        CheckCallback_DRAW_XLU(CALLBACK_TIMING_C, param, info);
        break;
    }
    default: {
        DefG3dProcScnGroup(task, param, info);
        break;
    }
    }
}

ScnGroupEx::~ScnGroupEx() {}

} // namespace g3d
} // namespace nw4r
