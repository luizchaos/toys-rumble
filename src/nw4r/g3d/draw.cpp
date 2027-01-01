#include "nw4r/g3d_draw.h"
#include "revolution/base/PPCArch.h"

#include <algorithm>

namespace nw4r {
namespace g3d {
namespace detail {

// The matrices to light the normal maps of a material. NULL when it has none.
G3DState::IndMtxOp* GetIndMtxOp(ResMat material, ResNode node, ResShp shape) {
    if (!material.IsValid() || !shape.IsValid()) {
        return NULL;
    }
    ResMatMisc misc = material.GetResMatMisc();
    ResMatMiscData::IndirectMethod methods[G3DState::INDIRECT_MATRIX_COUNT];
    s8 lights[G3DState::INDIRECT_MATRIX_COUNT];
    misc.GetIndirectTexMtxCalcMethod(GX_ITM_0, &methods[0], &lights[0]);
    misc.GetIndirectTexMtxCalcMethod(GX_ITM_1, &methods[1], &lights[1]);
    misc.GetIndirectTexMtxCalcMethod(GX_ITM_2, &methods[2], &lights[2]);
    if (methods[0] == ResMatMiscData::INDIRECT_WARP && methods[1] == ResMatMiscData::INDIRECT_WARP &&
        methods[2] == ResMatMiscData::INDIRECT_WARP) {
        return NULL;
    }

    bool hasNormals = false;
    math::MTX34 normals;
    u32 i;
    G3DState::IndMtxOp& operation = *G3DState::GetIndMtxOp();
    operation.Reset();
    for (i = 0; i < G3DState::INDIRECT_MATRIX_COUNT; i++) {
        GXIndTexMtxID id = static_cast<GXIndTexMtxID>(i + 1);
        if (methods[i] == ResMatMiscData::INDIRECT_WARP) {
            continue;
        }
        if (!hasNormals) {
            hasNormals = true;
            if (shape.ptr()->matrixIndex >= 0) {
                if (shape.ptr()->matrixIndex == node.GetMtxID()) {
                    const math::MTX33* view = G3DState::GetViewNrmMtxPtr(shape.ptr()->matrixIndex);
                    normals.m[0][0] = view->m[0][0];
                    normals.m[0][1] = view->m[0][1];
                    normals.m[0][2] = view->m[0][2];
                    normals.m[1][0] = view->m[1][0];
                    normals.m[1][1] = view->m[1][1];
                    normals.m[1][2] = view->m[1][2];
                    normals.m[2][0] = view->m[2][0];
                    normals.m[2][1] = view->m[2][1];
                    normals.m[2][2] = view->m[2][2];
                } else {
                    // The vertices are relative to another node
                    ResMdl model = material.GetParent();
                    int shapeNodeId = model.GetResMdlInfo().GetNodeIDFromMtxID(shape.ptr()->matrixIndex);
                    ResNode shapeNode = model.GetResNode(shapeNodeId);
                    math::MTX34Mult(&normals, static_cast<const math::MTX34*>(&shapeNode.ref().inverseMatrix),
                                    static_cast<const math::MTX34*>(&node.ref().matrix));
                    const math::MTX33* view = G3DState::GetViewNrmMtxPtr(shape.ptr()->matrixIndex);
                    math::MTX34 view34(view->m[0][0], view->m[0][1], view->m[0][2], 0.0f, view->m[1][0],
                                       view->m[1][1], view->m[1][2], 0.0f, view->m[2][0], view->m[2][1],
                                       view->m[2][2], 0.0f);
                    math::MTX34Mult(&normals, &view34, &normals);
                }
                normals.m[0][3] = normals.m[1][3] = normals.m[2][3] = 0.0f;
                math::VEC3 column0(normals.m[0][0], normals.m[1][0], normals.m[2][0]);
                math::VEC3Normalize(&column0, &column0);
                normals.m[0][0] = column0.x;
                normals.m[1][0] = column0.y;
                normals.m[2][0] = column0.z;
                math::VEC3 column1(normals.m[0][1], normals.m[1][1], normals.m[2][1]);
                math::VEC3Normalize(&column1, &column1);
                normals.m[0][1] = column1.x;
                normals.m[1][1] = column1.y;
                normals.m[2][1] = column1.z;
                math::VEC3 column2(normals.m[0][2], normals.m[1][2], normals.m[2][2]);
                math::VEC3Normalize(&column2, &column2);
                normals.m[0][2] = column2.x;
                normals.m[1][2] = column2.y;
                normals.m[2][2] = column2.z;
            } else {
                math::MTX34Copy(&normals, G3DState::GetCameraMtxPtr());
            }
        }

        const LightObj* light = G3DState::GetLightObj(lights[i]);
        if (light != NULL && light->IsEnable()) {
            math::VEC3 direction;
            if (light->IsSpotLight()) {
                light->GetLightDir(&direction);
                if (direction.x == 0.0f && direction.y == 0.0f && direction.z == 0.0f) {
                    light->GetLightPos(&direction);
                    direction = -direction;
                    math::VEC3Normalize(&direction, &direction);
                }
            } else if (light->IsDiffuseLight()) {
                light->GetLightPos(&direction);
                direction = -direction;
                math::VEC3Normalize(&direction, &direction);
            } else {
                // A specular light has the vector between the light and the camera
                math::VEC3 half;
                light->GetLightDir(&half);
                direction.x = -2.0f * half.z * half.x;
                direction.y = -2.0f * half.z * half.y;
                direction.z = -2.0f * half.z * half.z + 1.0f;
                math::VEC3Normalize(&direction, &direction);
            }
            operation.SetNrmMapMtx(id, &direction, &normals, methods[i]);
        } else {
            operation.SetNrmMapMtx(id, NULL, &normals, methods[i]);
        }
    }
    return &operation;
}

} // namespace detail

namespace {

using detail::workmem::MdlZ;

void SetupDraw1Mat1ShpSwap(Draw1Mat1ShpSwap* swap, DrawResMdlReplacement* replacement, u32 id) {
    if (replacement->textures != NULL) {
        swap->textures = ResTexObj(&replacement->textures[id]);
    } else {
        swap->textures = ResTexObj(NULL);
    }
    if (replacement->palettes != NULL) {
        swap->palettes = ResTlutObj(&replacement->palettes[id]);
    } else {
        swap->palettes = ResTlutObj(NULL);
    }
    if (replacement->textureMatrices != NULL) {
        swap->textureMatrices = ResTexSrt(&replacement->textureMatrices[id]);
    } else {
        swap->textureMatrices = ResTexSrt(NULL);
    }
    if (replacement->channels != NULL) {
        swap->channels = ResMatChan(&replacement->channels[id]);
    } else {
        swap->channels = ResMatChan(NULL);
    }
    if (replacement->generationModes != NULL) {
        swap->generationMode = ResGenMode(&replacement->generationModes[id]);
    } else {
        swap->generationMode = ResGenMode(NULL);
    }
    if (replacement->misc != NULL) {
        swap->misc = ResMatMisc(&replacement->misc[id]);
    } else {
        swap->misc = ResMatMisc(NULL);
    }
    if (replacement->pixels != NULL) {
        swap->pixels = ResMatPix(&replacement->pixels[id]);
    } else {
        swap->pixels = ResMatPix(NULL);
    }
    if (replacement->colors != NULL) {
        swap->colors = ResMatTevColor(&replacement->colors[id]);
    } else {
        swap->colors = ResMatTevColor(NULL);
    }
    if (replacement->indirectMatrices != NULL) {
        swap->indirectMatrices = ResMatIndMtxAndScale(&replacement->indirectMatrices[id]);
    } else {
        swap->indirectMatrices = ResMatIndMtxAndScale(NULL);
    }
    if (replacement->coordinates != NULL) {
        swap->coordinates = ResMatTexCoordGen(&replacement->coordinates[id]);
    } else {
        swap->coordinates = ResMatTexCoordGen(NULL);
    }
    if (replacement->tevs != NULL) {
        swap->tev = ResTev(&replacement->tevs[id]);
    } else {
        swap->tev = ResTev(NULL);
    }
    if (replacement->flags & DrawResMdlReplacement::FLAG_NO_VERTICES) {
        swap->positions = NULL;
        swap->normals = NULL;
        swap->vertexColors = NULL;
    } else {
        swap->positions = replacement->positions;
        swap->normals = replacement->normals;
        swap->vertexColors = replacement->vertexColors;
    }
}

// The processor does not draw the pixels that are behind others, so it is faster to draw those in front first
inline bool FrontToBack(const MdlZ& a, const MdlZ& b) {
    if (a.priority < b.priority) {
        return true;
    }
    if (a.priority > b.priority) {
        return false;
    }
    if (a.z > b.z) {
        return true;
    }
    return false;
}

inline bool BackToFront(const MdlZ& a, const MdlZ& b) {
    if (a.priority < b.priority) {
        return true;
    }
    if (a.priority > b.priority) {
        return false;
    }
    if (a.z < b.z) {
        return true;
    }
    if (a.z == b.z && a.material < b.material) {
        return true;
    }
    return false;
}

#define DRAW_PARAMS(code) reinterpret_cast<const ResByteCodeData::DrawParams*>(code)

// Consecutive shapes with the same material load it only once
void DrawResMdlLoop(const ResMdl model, const u8* code, u32 mode) {
    u8 operation;
    ResMat material;
    ResMat previous;
    ResShp shape;
    ResNode node;
    u32 control = DRAW1MAT1SHP_CTRL_NOPPCSYNC;
    if (mode & RESMDL_DRAWMODE_FORCE_LIGHTOFF) {
        control |= DRAW1MAT1SHP_CTRL_FORCE_LIGHTOFF;
    }
    if (mode & RESMDL_DRAWMODE_IGNORE_MATERIAL) {
        control |= DRAW1MAT1SHP_CTRL_IGNORE_MATERIAL;
    }
    for (; (operation = *code) != ResByteCodeData::END; code += sizeof(ResByteCodeData::DrawParams)) {
        node = model.GetResNode(DRAW_PARAMS(code)->nodeHigh << 8 | DRAW_PARAMS(code)->nodeLow);
        shape = model.GetResShp(DRAW_PARAMS(code)->shapeHigh << 8 | DRAW_PARAMS(code)->shapeLow);
        if (node.IsVisible() && shape.IsVisible()) {
            material = model.GetResMat(DRAW_PARAMS(code)->materialHigh << 8 | DRAW_PARAMS(code)->materialLow);
            Draw1Mat1ShpDirectly(material, shape, NULL, NULL,
                                 material == previous ? control | DRAW1MAT1SHP_CTRL_IGNORE_MATERIAL : control, NULL,
                                 detail::GetIndMtxOp(material, node, shape));
            previous = material;
        }
    }
}

void DrawResMdlLoop(const ResMdl model, const u8* code, DrawResMdlReplacement* replacement, u32 mode) {
    u8 operation;
    ResMat material;
    ResMat previous;
    ResShp shape;
    ResNode node;
    Draw1Mat1ShpSwap swap;
    u32 control = DRAW1MAT1SHP_CTRL_NOPPCSYNC;
    if (mode & RESMDL_DRAWMODE_FORCE_LIGHTOFF) {
        control |= DRAW1MAT1SHP_CTRL_FORCE_LIGHTOFF;
    }
    if (mode & RESMDL_DRAWMODE_IGNORE_MATERIAL) {
        control |= DRAW1MAT1SHP_CTRL_IGNORE_MATERIAL;
    }
    for (; (operation = *code) != ResByteCodeData::END; code += sizeof(ResByteCodeData::DrawParams)) {
        node = model.GetResNode(DRAW_PARAMS(code)->nodeHigh << 8 | DRAW_PARAMS(code)->nodeLow);
        shape = model.GetResShp(DRAW_PARAMS(code)->shapeHigh << 8 | DRAW_PARAMS(code)->shapeLow);
        bool isVisible;
        if (replacement->visibilities != NULL) {
            isVisible = replacement->visibilities[node.GetID()] != 0;
        } else {
            isVisible = node.IsVisible();
        }
        if (isVisible && shape.IsVisible()) {
            material = model.GetResMat(DRAW_PARAMS(code)->materialHigh << 8 | DRAW_PARAMS(code)->materialLow);
            SetupDraw1Mat1ShpSwap(&swap, replacement, material.GetID());
            Draw1Mat1ShpDirectly(material, shape, NULL, NULL,
                                 material == previous ? control | DRAW1MAT1SHP_CTRL_IGNORE_MATERIAL : control, &swap,
                                 detail::GetIndMtxOp(material, node, shape));
            previous = material;
        }
    }
}

void DrawResMdlLoop(const ResMdl model, const MdlZ* parts, u32 partCount, u32 mode) {
    u32 i;
    ResMat material;
    ResMat previous;
    ResShp shape;
    ResNode node;
    u32 control = DRAW1MAT1SHP_CTRL_NOPPCSYNC;
    if (mode & RESMDL_DRAWMODE_FORCE_LIGHTOFF) {
        control |= DRAW1MAT1SHP_CTRL_FORCE_LIGHTOFF;
    }
    if (mode & RESMDL_DRAWMODE_IGNORE_MATERIAL) {
        control |= DRAW1MAT1SHP_CTRL_IGNORE_MATERIAL;
    }
    for (i = 0; i < partCount; i++) {
        const MdlZ& part = parts[i];
        shape = model.GetResShp(part.shape);
        if (shape.IsVisible()) {
            material = model.GetResMat(part.material);
            node = model.GetResNode(part.node);
            Draw1Mat1ShpDirectly(material, shape, NULL, NULL,
                                 material == previous ? control | DRAW1MAT1SHP_CTRL_IGNORE_MATERIAL : control, NULL,
                                 detail::GetIndMtxOp(material, node, shape));
            previous = material;
        }
    }
}

void DrawResMdlLoop(const ResMdl model, const MdlZ* parts, u32 partCount, DrawResMdlReplacement* replacement,
                    u32 mode) {
    u32 i;
    ResMat material;
    ResMat previous;
    ResShp shape;
    ResNode node;
    Draw1Mat1ShpSwap swap;
    u32 control = DRAW1MAT1SHP_CTRL_NOPPCSYNC;
    if (mode & RESMDL_DRAWMODE_FORCE_LIGHTOFF) {
        control |= DRAW1MAT1SHP_CTRL_FORCE_LIGHTOFF;
    }
    if (mode & RESMDL_DRAWMODE_IGNORE_MATERIAL) {
        control |= DRAW1MAT1SHP_CTRL_IGNORE_MATERIAL;
    }
    for (i = 0; i < partCount; i++) {
        const MdlZ& part = parts[i];
        shape = model.GetResShp(part.shape);
        if (shape.IsVisible()) {
            material = model.GetResMat(part.material);
            node = model.GetResNode(part.node);
            SetupDraw1Mat1ShpSwap(&swap, replacement, material.GetID());
            Draw1Mat1ShpDirectly(material, shape, NULL, NULL,
                                 material == previous ? control | DRAW1MAT1SHP_CTRL_IGNORE_MATERIAL : control, &swap,
                                 detail::GetIndMtxOp(material, node, shape));
            previous = material;
        }
    }
}

// The distance from the camera to each shape that is visible
MdlZ* SetUpMdlZ(u32* partCount, const ResMdl model, const math::MTX34* positions, const u8* code,
                DrawResMdlReplacement* replacement) {
    u16 nodeId;
    u8 operation;
    u32 count = 0;
    ResNode node;
    u32 matrixId;
    u32 viewCount = model.GetResMdlInfo().GetNumViewMtx();
    MdlZ* parts = detail::workmem::GetMdlZTemporary();
    for (; (operation = *code) != ResByteCodeData::END; code += sizeof(ResByteCodeData::DrawParams)) {
        nodeId = DRAW_PARAMS(code)->nodeHigh << 8 | DRAW_PARAMS(code)->nodeLow;
        node = model.GetResNode(nodeId);
        bool isVisible;
        if (replacement == NULL || replacement->visibilities == NULL) {
            isVisible = node.IsVisible();
        } else {
            isVisible = replacement->visibilities[node.GetID()] != 0;
        }
        if (!isVisible) {
            continue;
        }
        MdlZ& part = parts[count];
        part.node = nodeId;
        part.material = DRAW_PARAMS(code)->materialHigh << 8 | DRAW_PARAMS(code)->materialLow;
        part.shape = DRAW_PARAMS(code)->shapeHigh << 8 | DRAW_PARAMS(code)->shapeLow;
        matrixId = node.GetMtxID();
        if (matrixId < viewCount) {
            part.z = positions[matrixId].m[2][3];
        } else {
            part.z = 0.0f;
        }
        part.priority = DRAW_PARAMS(code)->priority;
        count++;
    }
    *partCount = count;
    return parts;
}

} // namespace

void DrawResMdlDirectly(const ResMdl model, const math::MTX34* positions, const math::MTX33* normals,
                        const math::MTX34* textures, const u8* opaqueCode, const u8* translucentCode,
                        DrawResMdlReplacement* replacement, u32 mode) {
    G3DState::SetViewPosNrmMtxArray(positions, normals, textures);
    if (!(mode & RESMDL_DRAWMODE_NOPPCSYNC)) {
        ut::LC::QueueWait(0);
        PPCSync();
    }
    if (opaqueCode != NULL) {
        if (mode & RESMDL_DRAWMODE_SORT_OPA_Z) {
            u32 partCount;
            MdlZ* parts = SetUpMdlZ(&partCount, model, positions, opaqueCode, replacement);
            std::sort(parts, parts + partCount, FrontToBack);
            if (replacement != NULL) {
                DrawResMdlLoop(model, parts, partCount, replacement, mode);
            } else {
                DrawResMdlLoop(model, parts, partCount, mode);
            }
        } else if (replacement != NULL) {
            DrawResMdlLoop(model, opaqueCode, replacement, mode);
        } else {
            DrawResMdlLoop(model, opaqueCode, mode);
        }
    }
    if (translucentCode != NULL) {
        if (mode & RESMDL_DRAWMODE_SORT_XLU_Z) {
            u32 partCount;
            MdlZ* parts = SetUpMdlZ(&partCount, model, positions, translucentCode, replacement);
            std::sort(parts, parts + partCount, BackToFront);
            if (replacement != NULL) {
                DrawResMdlLoop(model, parts, partCount, replacement, mode);
            } else {
                DrawResMdlLoop(model, parts, partCount, mode);
            }
        } else if (replacement != NULL) {
            DrawResMdlLoop(model, translucentCode, replacement, mode);
        } else {
            DrawResMdlLoop(model, translucentCode, mode);
        }
    }
    G3DState::SetViewPosNrmMtxArray(NULL, NULL, NULL);
}

} // namespace g3d
} // namespace nw4r
