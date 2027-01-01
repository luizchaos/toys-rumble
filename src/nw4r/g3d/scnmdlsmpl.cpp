#include <new>

#include "nw4r/g3d_draw.h"
#include "nw4r/g3d_resanm.h"
#include "nw4r/ut.h"

namespace nw4r {
namespace g3d {

NW4R_G3D_TYPE_DEF(ScnMdlSimple);

ScnMdlSimple* ScnMdlSimple::Construct(MEMAllocator* allocator, u32* size, ResMdl model, int viewCount) {
    if (!model.IsValid()) {
        return NULL;
    }
    if (viewCount == 0) {
        viewCount = 1;
    } else if (viewCount > VIEW_MAX) {
        viewCount = VIEW_MAX;
    }

    ScnMdlSimple* object = NULL;
    u32 objectSize = sizeof(ScnMdlSimple);
    u32 nodeCount = model.GetResMdlInfo().GetNumPosNrmMtx();
    u32 viewMatrixCount = model.GetResMdlInfo().GetNumViewMtx();
    u32 worldSize = nodeCount * sizeof(math::MTX34);
    u32 attributeSize = nodeCount * sizeof(u32);
    u32 viewUnit = viewMatrixCount * sizeof(math::MTX34);
    u32 normalUnit = viewMatrixCount * sizeof(math::MTX33);
    u32 viewSize = viewCount * detail::Align32(viewUnit);
    u32 normalSize =
        model.GetResMdlInfo().ref().needsNormalMatrices ? viewCount * detail::Align32(normalUnit) : 0;
    u32 textureSize = model.ref().info.needsTextureMatrices ? viewCount * detail::Align32(viewUnit) : 0;

    u32 worldOffset = detail::Align32(objectSize);
    u32 attributeOffset = detail::Align32(worldOffset + worldSize);
    u32 viewOffset = detail::Align32(attributeOffset + attributeSize);
    u32 normalOffset = detail::Align32(viewOffset + viewSize);
    u32 textureOffset = detail::Align32(normalOffset + normalSize);
    u32 total = detail::Align32(textureOffset + textureSize);
    if (size != NULL) {
        *size = total;
    }
    if (allocator != NULL) {
        u8* memory = reinterpret_cast<u8*>(Alloc(allocator, total));
        if (memory == NULL) {
            return NULL;
        }
        object = new (memory) ScnMdlSimple(
            allocator, model, reinterpret_cast<math::MTX34*>(memory + worldOffset),
            reinterpret_cast<u32*>(memory + attributeOffset), reinterpret_cast<math::MTX34*>(memory + viewOffset),
            normalSize != 0 ? reinterpret_cast<math::MTX33*>(memory + normalOffset) : NULL,
            textureSize != 0 ? reinterpret_cast<math::MTX34*>(memory + textureOffset) : NULL, viewCount,
            viewMatrixCount);
    }
    return object;
}

void ScnMdlSimple::CalcPosture(u32 param, const math::MTX34* parent) {
    CheckCallback_CALC_WORLD(CALLBACK_TIMING_A, param, const_cast<math::MTX34*>(parent));
    CalcWorldMtx(parent, &param);
    CheckCallback_CALC_WORLD(CALLBACK_TIMING_B, param, const_cast<math::MTX34*>(parent));

    u32 count = GetResMdl().GetResMdlInfo().GetNumPosNrmMtx();
    math::MTX34* matrices;
    bool isLocked = false;
    if (count >= CACHE_MATRIX_MIN && count <= CACHE_MATRIX_MAX && (isLocked = ut::LC::Lock()) == true) {
        modelFlags_ |= FLAG_WORLD_IN_CACHE;
        DC::InvalidateRange(GetWldMtxArray(), count * sizeof(math::MTX34));
        matrices = static_cast<math::MTX34*>(ut::LC::GetBase());
    } else {
        modelFlags_ &= ~FLAG_WORLD_IN_CACHE;
        matrices = GetWldMtxArray();
    }

    ScaleProperty scale = GetScaleProperty();
    u32 attributes = detail::WorldMtxAttr::GetRootMtxAttr();
    u32 ignoresTranslation;
    GetScnObjOption(OPTION_IGNORE_TRANSLATION, &ignoresTranslation);
    if (scale == UNIFORM_SCALED) {
        attributes = detail::WorldMtxAttr::AnmNotScaleOne(attributes);
    } else if (scale == NONUNIFORM_SCALED) {
        attributes = detail::WorldMtxAttr::AnmNotScaleUniform(attributes);
    }
    if (ignoresTranslation) {
        attributes = detail::WorldMtxAttr::AnmIgnoreTrans(attributes);
    }

    if (GetScnMdlCallback() != NULL) {
        FuncObjCalcWorld function(GetScnMdlCallback(), GetScnMdlCallbackTiming(), GetScnMdlCallbackNodeID());
        CalcWorld(matrices, GetWldMtxAttribArray(), GetByteCodeCalc(), GetMtxPtr(MTX_WORLD), GetResMdl(),
                  GetAnmObjChr(), &function, attributes);
    } else {
        CalcWorld(matrices, GetWldMtxAttribArray(), GetByteCodeCalc(), GetMtxPtr(MTX_WORLD), GetResMdl(),
                  GetAnmObjChr(), NULL, attributes);
    }
    if (GetByteCodeMix() != NULL) {
        CalcSkinning(matrices, GetWldMtxAttribArray(), GetResMdl(), GetByteCodeMix());
    }
    if (isLocked) {
        ut::LC::StoreData(GetWldMtxArray(), ut::LC::GetBase(), count * sizeof(math::MTX34));
        ut::LC::Unlock();
    }
}

void ScnMdlSimple::GatherScnObj(u32 param, IScnObjGather* list) {
    list->Add(this, !TestScnObjFlag(SCNOBJFLAG_NOT_GATHER_DRAW_OPA), !TestScnObjFlag(SCNOBJFLAG_NOT_GATHER_DRAW_XLU));
}

void ScnMdlSimple::CalcWorldTask(u32 param, const math::MTX34* parent) {
    CalcPosture(param, parent);
    if (GetAnmObjVis() != NULL) {
        ApplyVisAnmResult(GetResMdl(), GetAnmObjVis());
    }
    CheckCallback_CALC_WORLD(CALLBACK_TIMING_C, param, const_cast<math::MTX34*>(parent));
}

void ScnMdlSimple::CalcMatTask(u32 param, void* info) {
    CheckCallback_CALC_MAT(CALLBACK_TIMING_A, param, info);
    if (GetAnmObjTexPat() != NULL || GetAnmObjTexSrt() != NULL || GetAnmObjMatClr() != NULL) {
        CalcMaterialDirectly(GetResMdl(), GetAnmObjTexPat(), GetAnmObjTexSrt(), GetAnmObjMatClr());
    }
    CheckCallback_CALC_MAT(CALLBACK_TIMING_C, param, info);
}

void ScnMdlSimple::CalcViewTask(u32 param, const math::MTX34* camera) {
    view_ = (view_ + 1) % viewCount_;
    CheckCallback_CALC_VIEW(CALLBACK_TIMING_A, param, const_cast<math::MTX34*>(camera));
    CalcViewMtx(camera);
    CheckCallback_CALC_VIEW(CALLBACK_TIMING_B, param, const_cast<math::MTX34*>(camera));
    if (ut::LC::Lock()) {
        if (modelFlags_ & FLAG_WORLD_IN_CACHE) {
            DC::StoreRange(GetWldMtxArray(), GetNumViewMtx() * sizeof(math::MTX34));
            CalcView_LC_DMA_ModelMtx(GetViewPosMtxArray(), GetViewNrmMtxArray(), GetWldMtxArray(),
                                     GetWldMtxAttribArray(), GetNumViewMtx(), camera, GetResMdl(),
                                     GetViewTexMtxArray());
        } else {
            CalcView_LC(GetViewPosMtxArray(), GetViewNrmMtxArray(), GetWldMtxArray(), GetWldMtxAttribArray(),
                        GetNumViewMtx(), camera, GetResMdl(), GetViewTexMtxArray());
        }
        ut::LC::Unlock();
    } else {
        CalcView(GetViewPosMtxArray(), GetViewNrmMtxArray(), GetWldMtxArray(), GetWldMtxAttribArray(),
                 GetNumViewMtx(), camera, GetResMdl(), GetViewTexMtxArray());
    }
    CheckCallback_CALC_VIEW(CALLBACK_TIMING_C, param, const_cast<math::MTX34*>(camera));
}

void ScnMdlSimple::DrawOpaTask(u32 param, void* info) {
    CheckCallback_DRAW_OPA(CALLBACK_TIMING_A, param, info);
    u32 mode = info != NULL ? *static_cast<u32*>(info) : GetDrawMode();
    DrawResMdlDirectly(GetResMdl(), GetViewPosMtxArray(), GetViewNrmMtxArray(), GetViewTexMtxArray(),
                       GetByteCodeDrawOpa(), NULL, NULL, mode);
    CheckCallback_DRAW_OPA(CALLBACK_TIMING_C, param, info);
}

void ScnMdlSimple::DrawXluTask(u32 param, void* info) {
    CheckCallback_DRAW_XLU(CALLBACK_TIMING_A, param, info);
    u32 mode = info != NULL ? *static_cast<u32*>(info) : GetDrawMode();
    DrawResMdlDirectly(GetResMdl(), GetViewPosMtxArray(), GetViewNrmMtxArray(), GetViewTexMtxArray(), NULL,
                       GetByteCodeDrawXlu(), NULL, mode);
    CheckCallback_DRAW_XLU(CALLBACK_TIMING_C, param, info);
}

void ScnMdlSimple::G3dProc(u32 task, u32 param, void* info) {
    if (IsG3dProcDisabled(task)) {
        return;
    }
    switch (task) {
    case G3DPROC_GATHER_SCNOBJ:
        GatherScnObj(param, static_cast<IScnObjGather*>(info));
        break;
    case G3DPROC_CALC_WORLD:
        CalcWorldTask(param, static_cast<math::MTX34*>(info));
        break;
    case G3DPROC_CALC_MAT:
        CalcMatTask(param, info);
        break;
    case G3DPROC_CALC_VIEW:
        CalcViewTask(param, static_cast<math::MTX34*>(info));
        break;
    case G3DPROC_DRAW_OPA:
        DrawOpaTask(param, info);
        break;
    case G3DPROC_DRAW_XLU:
        DrawXluTask(param, info);
        break;
    case G3DPROC_UPDATEFRAME:
        UpdateFrameTask(param, info);
        break;
    case G3DPROC_CHILD_DETACHED:
        RemoveAnmObj(static_cast<AnmObj*>(info));
        break;
    default:
        DefG3dProcScnLeaf(task, param, info);
        break;
    }
}

bool ScnMdlSimple::SetScnObjOption(u32 option, u32 value) {
    switch (option) {
    case OPTION_IGNORE_TRANSLATION:
        SetScnObjFlag(SCNOBJFLAG_IGNORE_TRANSLATION, value);
        break;
    default:
        return ScnLeaf::SetScnObjOption(option, value);
    }
    return true;
}

bool ScnMdlSimple::GetScnObjOption(u32 option, u32* value) const {
    if (value == NULL) {
        return false;
    }
    switch (option) {
    case OPTION_IGNORE_TRANSLATION:
        *value = TestScnObjFlag(SCNOBJFLAG_IGNORE_TRANSLATION);
        break;
    default:
        return ScnLeaf::GetScnObjOption(option, value);
    }
    return true;
}

bool ScnMdlSimple::GetScnMtxPos(math::MTX34* transform, ScnObjMtxType type, u32 node) const {
    if (transform != NULL) {
        ResNode resource = GetResMdl().GetResNode(node);
        if (resource.IsValid()) {
            s32 matrix = resource.GetMtxID();
            switch (type) {
            case MTX_WORLD:
                math::MTX34Copy(transform, &worldMatrices_[matrix]);
                return true;
            case MTX_VIEW:
                math::MTX34Copy(transform, &GetViewPosMtxArray()[matrix]);
                return true;
            default:
                break;
            }
        }
    }
    return false;
}

bool ScnMdlSimple::SetAnmObj(AnmObj* animation, AnmObjType type) {
    if (animation == NULL || animation->GetParent() != NULL) {
        return false;
    }

    AnmObjChr* node = NULL;
    AnmObjVis* visibility = NULL;
    AnmObjMatClr* color = NULL;
    AnmObjTexPat* texture = NULL;
    AnmObjTexSrt* textureMatrix = NULL;
    switch (type) {
    case ANMOBJTYPE_CHR:
        if ((node = DynamicCast<AnmObjChr>(animation)) != NULL) {
            goto setChr;
        }
        goto wrongType;
    case ANMOBJTYPE_VIS:
        if ((visibility = DynamicCast<AnmObjVis>(animation)) != NULL) {
            goto setVis;
        }
        goto wrongType;
    case ANMOBJTYPE_MATCLR:
        if ((color = DynamicCast<AnmObjMatClr>(animation)) != NULL) {
            goto setMatClr;
        }
        goto wrongType;
    case ANMOBJTYPE_TEXPAT:
        if ((texture = DynamicCast<AnmObjTexPat>(animation)) != NULL) {
            goto setTexPat;
        }
        goto wrongType;
    case ANMOBJTYPE_TEXSRT:
        if ((textureMatrix = DynamicCast<AnmObjTexSrt>(animation)) != NULL) {
            goto setTexSrt;
        }
        goto wrongType;
    case ANMOBJTYPE_NOT_SPECIFIED:
        if ((node = DynamicCast<AnmObjChr>(animation)) != NULL) {
            goto setChr;
        }
        if ((visibility = DynamicCast<AnmObjVis>(animation)) != NULL) {
            goto setVis;
        }
        if ((color = DynamicCast<AnmObjMatClr>(animation)) != NULL) {
            goto setMatClr;
        }
        if ((texture = DynamicCast<AnmObjTexPat>(animation)) != NULL) {
            goto setTexPat;
        }
        if ((textureMatrix = DynamicCast<AnmObjTexSrt>(animation)) != NULL) {
            goto setTexSrt;
        }
    wrongType:
    case ANMOBJTYPE_SHP:
    default:
        return false;
    }

setChr:
    if (!node->IsBound()) {
        return false;
    }
    if (nodeAnimation_ != NULL) {
        RemoveAnmObj(nodeAnimation_);
    }
    nodeAnimation_ = node;
    node->G3dProc(G3DPROC_ATTACH_PARENT, 0, this);
    return true;

setVis:
    if (!visibility->IsBound()) {
        return false;
    }
    if (visibilityAnimation_ != NULL) {
        RemoveAnmObj(visibilityAnimation_);
    }
    visibilityAnimation_ = visibility;
    visibility->G3dProc(G3DPROC_ATTACH_PARENT, 0, this);
    return true;

setMatClr:
    if (!color->IsBound()) {
        return false;
    }
    if (colorAnimation_ != NULL) {
        RemoveAnmObj(colorAnimation_);
    }
    colorAnimation_ = color;
    color->G3dProc(G3DPROC_ATTACH_PARENT, 0, this);
    return true;

setTexPat:
    if (!texture->IsBound()) {
        return false;
    }
    if (textureAnimation_ != NULL) {
        RemoveAnmObj(textureAnimation_);
    }
    textureAnimation_ = texture;
    texture->G3dProc(G3DPROC_ATTACH_PARENT, 0, this);
    return true;

setTexSrt:
    if (!textureMatrix->IsBound()) {
        return false;
    }
    if (textureMatrixAnimation_ != NULL) {
        RemoveAnmObj(textureMatrixAnimation_);
    }
    textureMatrixAnimation_ = textureMatrix;
    textureMatrix->G3dProc(G3DPROC_ATTACH_PARENT, 0, this);
    return true;
}

bool ScnMdlSimple::RemoveAnmObj(AnmObj* animation) {
    if (animation == NULL) {
        return false;
    }
    if (animation == nodeAnimation_) {
        nodeAnimation_->G3dProc(G3DPROC_DETACH_PARENT, 0, this);
        nodeAnimation_ = NULL;
        return true;
    }
    if (animation == visibilityAnimation_) {
        visibilityAnimation_->G3dProc(G3DPROC_DETACH_PARENT, 0, this);
        visibilityAnimation_ = NULL;
        return true;
    }
    if (animation == colorAnimation_) {
        colorAnimation_->G3dProc(G3DPROC_DETACH_PARENT, 0, this);
        colorAnimation_ = NULL;
        return true;
    }
    if (animation == textureAnimation_) {
        textureAnimation_->G3dProc(G3DPROC_DETACH_PARENT, 0, this);
        textureAnimation_ = NULL;
        return true;
    }
    if (animation == textureMatrixAnimation_) {
        textureMatrixAnimation_->G3dProc(G3DPROC_DETACH_PARENT, 0, this);
        textureMatrixAnimation_ = NULL;
        return true;
    }
    return false;
}

AnmObj* ScnMdlSimple::RemoveAnmObj(AnmObjType type) {
    AnmObj* animation = NULL;
    switch (type) {
    case ANMOBJTYPE_CHR:
        animation = nodeAnimation_;
        RemoveAnmObj(nodeAnimation_);
        break;
    case ANMOBJTYPE_VIS:
        animation = visibilityAnimation_;
        RemoveAnmObj(visibilityAnimation_);
        break;
    case ANMOBJTYPE_MATCLR:
        animation = colorAnimation_;
        RemoveAnmObj(colorAnimation_);
        break;
    case ANMOBJTYPE_TEXPAT:
        animation = textureAnimation_;
        RemoveAnmObj(textureAnimation_);
        break;
    case ANMOBJTYPE_TEXSRT:
        animation = textureMatrixAnimation_;
        RemoveAnmObj(textureMatrixAnimation_);
        break;
    case ANMOBJTYPE_SHP:
    case ANMOBJTYPE_NOT_SPECIFIED:
    default:
        break;
    }
    return animation;
}

AnmObj* ScnMdlSimple::GetAnmObj(AnmObjType type) {
    switch (type) {
    case ANMOBJTYPE_CHR:
        return nodeAnimation_;
    case ANMOBJTYPE_VIS:
        return visibilityAnimation_;
    case ANMOBJTYPE_MATCLR:
        return colorAnimation_;
    case ANMOBJTYPE_TEXPAT:
        return textureAnimation_;
    case ANMOBJTYPE_TEXSRT:
        return textureMatrixAnimation_;
    case ANMOBJTYPE_SHP:
    case ANMOBJTYPE_NOT_SPECIFIED:
    default:
        return NULL;
    }
}

const AnmObj* ScnMdlSimple::GetAnmObj(AnmObjType type) const {
    switch (type) {
    case ANMOBJTYPE_CHR:
        return nodeAnimation_;
    case ANMOBJTYPE_VIS:
        return visibilityAnimation_;
    case ANMOBJTYPE_MATCLR:
        return colorAnimation_;
    case ANMOBJTYPE_TEXPAT:
        return textureAnimation_;
    case ANMOBJTYPE_TEXSRT:
        return textureMatrixAnimation_;
    case ANMOBJTYPE_SHP:
    case ANMOBJTYPE_NOT_SPECIFIED:
    default:
        return NULL;
    }
}

void ScnMdlSimple::UpdateFrame() {
    if (nodeAnimation_ != NULL) {
        nodeAnimation_->UpdateFrame();
    }
    if (visibilityAnimation_ != NULL) {
        visibilityAnimation_->UpdateFrame();
    }
    if (colorAnimation_ != NULL) {
        colorAnimation_->UpdateFrame();
    }
    if (textureAnimation_ != NULL) {
        textureAnimation_->UpdateFrame();
    }
    if (textureMatrixAnimation_ != NULL) {
        textureMatrixAnimation_->UpdateFrame();
    }
}

void ScnMdlSimple::EnableScnMdlCallbackTiming(Timing timing) {
    if (timing & CALLBACK_TIMING_A) {
        nodeCallbackTiming_ |= CALLBACK_TIMING_A;
    }
    if (timing & CALLBACK_TIMING_B) {
        nodeCallbackTiming_ |= CALLBACK_TIMING_B;
    }
    if (timing & CALLBACK_TIMING_C) {
        nodeCallbackTiming_ |= CALLBACK_TIMING_C;
    }
}

void ScnMdlSimple::DisableScnMdlCallbackTiming(Timing timing) {
    if (timing & CALLBACK_TIMING_A) {
        nodeCallbackTiming_ &= ~CALLBACK_TIMING_A;
    }
    if (timing & CALLBACK_TIMING_B) {
        nodeCallbackTiming_ &= ~CALLBACK_TIMING_B;
    }
    if (timing & CALLBACK_TIMING_C) {
        nodeCallbackTiming_ &= ~CALLBACK_TIMING_C;
    }
}

math::MTX34* ScnMdlSimple::GetViewPosMtxArray() {
    u8* base = reinterpret_cast<u8*>(viewMatrices_);
    return reinterpret_cast<math::MTX34*>(base + view_ * detail::Align32(viewMatrixCount_ * sizeof(math::MTX34)));
}

const math::MTX34* ScnMdlSimple::GetViewPosMtxArray() const {
    u8* base = reinterpret_cast<u8*>(viewMatrices_);
    return reinterpret_cast<math::MTX34*>(base + view_ * detail::Align32(viewMatrixCount_ * sizeof(math::MTX34)));
}

math::MTX33* ScnMdlSimple::GetViewNrmMtxArray() {
    if (viewNormalMatrices_ != NULL) {
        u8* base = reinterpret_cast<u8*>(viewNormalMatrices_);
        return reinterpret_cast<math::MTX33*>(base + view_ * detail::Align32(viewMatrixCount_ * sizeof(math::MTX33)));
    }
    return NULL;
}

const math::MTX33* ScnMdlSimple::GetViewNrmMtxArray() const {
    if (viewNormalMatrices_ != NULL) {
        u8* base = reinterpret_cast<u8*>(viewNormalMatrices_);
        return reinterpret_cast<math::MTX33*>(base + view_ * detail::Align32(viewMatrixCount_ * sizeof(math::MTX33)));
    }
    return NULL;
}

math::MTX34* ScnMdlSimple::GetViewTexMtxArray() {
    if (viewTextureMatrices_ != NULL) {
        u8* base = reinterpret_cast<u8*>(viewTextureMatrices_);
        return reinterpret_cast<math::MTX34*>(base + view_ * detail::Align32(viewMatrixCount_ * sizeof(math::MTX34)));
    }
    return NULL;
}

const math::MTX34* ScnMdlSimple::GetViewTexMtxArray() const {
    if (viewTextureMatrices_ != NULL) {
        u8* base = reinterpret_cast<u8*>(viewTextureMatrices_);
        return reinterpret_cast<math::MTX34*>(base + view_ * detail::Align32(viewMatrixCount_ * sizeof(math::MTX34)));
    }
    return NULL;
}

const u8* ScnMdlSimple::GetByteCode(ByteCodeType type) const {
    switch (type) {
    case BYTE_CODE_CALC:
        return calcCode_;
    case BYTE_CODE_MIX:
        return mixCode_;
    case BYTE_CODE_DRAW_OPA:
        return opaqueCode_;
    case BYTE_CODE_DRAW_XLU:
        return translucentCode_;
    default:
        return NULL;
    }
}

ScnMdlSimple::ScnMdlSimple(MEMAllocator* allocator, ResMdl model, math::MTX34* worldMatrices,
                           u32* worldMatrixAttributes, math::MTX34* viewMatrices, math::MTX33* viewNormalMatrices,
                           math::MTX34* viewTextureMatrices, int viewCount, int viewMatrixCount)
    : ScnLeaf(allocator), model_(model), worldMatrices_(worldMatrices),
      worldMatrixAttributes_(worldMatrixAttributes), viewMatrices_(viewMatrices),
      viewNormalMatrices_(viewNormalMatrices), viewTextureMatrices_(viewTextureMatrices), viewCount_(viewCount),
      view_(0), viewMatrixCount_(viewMatrixCount), modelFlags_(0), calcCode_(model.GetResByteCode("NodeTree")),
      mixCode_(model.GetResByteCode("NodeMix")), opaqueCode_(model.GetResByteCode("DrawOpa")),
      translucentCode_(model.GetResByteCode("DrawXlu")), drawMode_(RESMDL_DRAWMODE_DEFAULT), nodeCallback_(NULL),
      nodeCallbackTiming_(0), nodeCallbackDeleteOption_(0), callbackNode_(0), nodeAnimation_(NULL),
      visibilityAnimation_(NULL), colorAnimation_(NULL), textureAnimation_(NULL), textureMatrixAnimation_(NULL) {
    if (opaqueCode_ != NULL) {
        SetScnObjFlag(SCNOBJFLAG_NOT_GATHER_DRAW_OPA, false);
    } else {
        SetScnObjFlag(SCNOBJFLAG_NOT_GATHER_DRAW_OPA, true);
    }
    if (translucentCode_ != NULL) {
        SetScnObjFlag(SCNOBJFLAG_NOT_GATHER_DRAW_XLU, false);
    } else {
        SetScnObjFlag(SCNOBJFLAG_NOT_GATHER_DRAW_XLU, true);
    }
    if (viewMatrices_ != NULL) {
        DC::InvalidateRange(viewMatrices_, viewCount * detail::Align32(viewMatrixCount * sizeof(math::MTX34)));
    }
    if (viewNormalMatrices_ != NULL) {
        DC::InvalidateRange(viewNormalMatrices_, viewCount * detail::Align32(viewMatrixCount * sizeof(math::MTX33)));
    }
    if (viewTextureMatrices_ != NULL) {
        DC::InvalidateRange(viewTextureMatrices_, viewCount * detail::Align32(viewMatrixCount * sizeof(math::MTX34)));
    }
    if (model.GetResMdlInfo().ref().hasVolume) {
        const math::_VEC3& low = model.GetResMdlInfo().ref().volumeMin;
        const math::_VEC3& high = model.GetResMdlInfo().ref().volumeMax;
        math::AABB box;
        box.min = static_cast<const math::VEC3&>(low);
        box.max = static_cast<const math::VEC3&>(high);
        SetBoundingVolume(BOUNDINGVOLUME_AABB_LOCAL, &box);
    }
}

ScnMdlSimple::~ScnMdlSimple() {
    switch (nodeCallbackDeleteOption_) {
    case 1:
        delete nodeCallback_;
        break;
    }
    if (nodeAnimation_ != NULL) {
        RemoveAnmObj(nodeAnimation_);
    }
    if (visibilityAnimation_ != NULL) {
        RemoveAnmObj(visibilityAnimation_);
    }
    if (colorAnimation_ != NULL) {
        RemoveAnmObj(colorAnimation_);
    }
    if (textureAnimation_ != NULL) {
        RemoveAnmObj(textureAnimation_);
    }
    if (textureMatrixAnimation_ != NULL) {
        RemoveAnmObj(textureMatrixAnimation_);
    }
}

} // namespace g3d
} // namespace nw4r
