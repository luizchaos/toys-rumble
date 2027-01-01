#include "nw4r/g3d_draw.h"

#include <algorithm>

namespace nw4r {
namespace g3d {
namespace {

using detail::WorldMtxAttr;
using math::MTX34;
using math::VEC3;

const float EPSILON = 1e-18f; // A smaller vector has no direction

// clang-format off

// The Y axis of a node as its parent sees it, with the inverse of the matrix of the parent
asm void GetModelLocalAxisY2(register VEC3* axis, register const MTX34* node, register const MTX34* parent) {
    nofralloc
    psq_l f0, 0(parent), 1, 0
    psq_l f1, 4(parent), 0, 0
    psq_l f2, 16(parent), 1, 0
    ps_merge10 f6, f1, f0
    psq_l f3, 20(parent), 0, 0
    psq_l f4, 32(parent), 1, 0
    ps_merge10 f7, f3, f2
    psq_l f5, 36(parent), 0, 0
    ps_mul f11, f3, f6
    ps_mul f13, f5, f7
    ps_merge10 f8, f5, f4
    ps_msub f11, f1, f7, f11
    ps_mul f12, f1, f8
    ps_msub f13, f3, f8, f13
    lis r12, EPSILON@ha
    psq_l f3, 24(node), 1, 0
    ps_msub f12, f5, f6, f12
    addi r12, r12, EPSILON@l
    ps_mul f7, f0, f13
    ps_mul f9, f0, f5
    psq_l f6, 0(r12), 1, 0
    ps_madd f7, f2, f12, f7
    ps_sub f13, f13, f13
    psq_l f2, 8(node), 1, 0
    ps_madd f7, f4, f11, f7
    ps_msub f9, f1, f4, f9
    psq_l f1, 16(node), 0, 0
    ps_abs f8, f7
    psq_st f13, VEC3.z(axis), 1, 0
    ps_cmpo0 cr0, f8, f6
    bge hasInverse
    psq_st f13, VEC3.x(axis), 0, 0
    blr

hasInverse:
    fres f8, f7
    psq_l f0, 0(node), 0, 0
    ps_add f11, f8, f8
    ps_mul f10, f7, f8
    ps_merge00 f4, f0, f1
    ps_nmsub f8, f8, f10, f11
    ps_merge11 f5, f0, f1
    ps_merge00 f6, f2, f3
    ps_muls0 f12, f12, f8
    ps_muls0 f9, f9, f8
    ps_muls0 f0, f4, f12
    ps_madds1 f0, f5, f12, f0
    ps_madds0 f0, f6, f9, f0
    psq_st f0, VEC3.x(axis), 0, 0
    blr
}

asm void GetModelLocalAxisY3(register VEC3* axis, register const MTX34* node, register const MTX34* parent) {
    nofralloc
    psq_l f0, 0(parent), 1, 0
    psq_l f1, 4(parent), 0, 0
    psq_l f2, 16(parent), 1, 0
    ps_merge10 f6, f1, f0
    psq_l f3, 20(parent), 0, 0
    psq_l f4, 32(parent), 1, 0
    ps_merge10 f7, f3, f2
    psq_l f5, 36(parent), 0, 0
    ps_mul f11, f3, f6
    ps_mul f13, f5, f7
    ps_merge10 f8, f5, f4
    ps_msub f11, f1, f7, f11
    ps_mul f12, f1, f8
    ps_msub f13, f3, f8, f13
    lis r12, EPSILON@ha
    psq_l f3, 24(node), 1, 0
    ps_msub f12, f5, f6, f12
    addi r12, r12, EPSILON@l
    ps_mul f7, f0, f13
    ps_mul f9, f0, f5
    psq_l f6, 0(r12), 1, 0
    ps_madd f7, f2, f12, f7
    ps_sub f13, f13, f13
    psq_l f2, 8(node), 1, 0
    ps_madd f7, f4, f11, f7
    ps_msub f9, f1, f4, f9
    psq_l f1, 16(node), 0, 0
    ps_abs f8, f7
    psq_st f13, VEC3.z(axis), 1, 0
    ps_cmpo0 cr0, f8, f6
    bge hasInverse
    psq_st f13, VEC3.x(axis), 0, 0
    blr

hasInverse:
    fres f8, f7
    psq_l f0, 0(node), 0, 0
    ps_add f11, f8, f8
    ps_mul f10, f7, f8
    ps_merge00 f4, f0, f1
    ps_nmsub f8, f8, f10, f11
    ps_merge11 f5, f0, f1
    ps_merge00 f6, f2, f3
    ps_muls0 f12, f12, f8
    psq_l f1, 32(node), 0, 0
    ps_muls0 f9, f9, f8
    psq_l f2, 40(node), 1, 0
    ps_muls0 f0, f4, f12
    ps_mul f1, f1, f9
    ps_madds1 f0, f5, f12, f0
    ps_sum0 f1, f1, f1, f1
    ps_madds0 f0, f6, f9, f0
    fmadds f1, f2, f9, f1
    psq_st f0, VEC3.x(axis), 0, 0
    psq_st f1, VEC3.z(axis), 1, 0
    blr
}

// These change all of the matrix but its translation. The ones with only `up` turn it in the plane of the screen.
inline void SetMdlViewMtxSR(register MTX34* matrix, register const VEC3& up, register float scale) {
    register float first, second;
    register float zero = 0.0f;
    asm {
        psq_l first, VEC3.x(up), 0, 0
        ps_muls0 first, first, scale
        ps_merge10 second, first, first
        psq_st second, 0(matrix), 0, 0
        ps_neg second, first
        ps_merge01 second, second, first
        psq_st second, 16(matrix), 0, 0
        stfs zero, 8(matrix)
        stfs zero, 24(matrix)
        psq_st zero, 32(matrix), 0, 0
        stfs scale, 40(matrix)
    }
}

inline void SetMdlViewMtxSR(register MTX34* matrix, register const VEC3& up, register float scaleX,
                            register float scaleY, register float scaleZ) {
    register float scales, axis, negative, row;
    register float zero = 0.0f;
    asm {
        ps_merge00 scales, scaleX, scaleY
        psq_l axis, VEC3.x(up), 0, 0
        ps_merge10 row, axis, axis
        ps_mul row, row, scales
        psq_st row, 0(matrix), 0, 0
        ps_neg negative, axis
        ps_merge01 row, negative, axis
        ps_mul row, row, scales
        psq_st row, 16(matrix), 0, 0
        stfs zero, 8(matrix)
        stfs zero, 24(matrix)
        psq_st zero, 32(matrix), 0, 0
        stfs scaleZ, 40(matrix)
    }
}

inline void SetMdlViewMtxSR(register MTX34* matrix, register const VEC3& right, register const VEC3& up,
                            register const VEC3& look, register float scaleX, register float scaleY,
                            register float scaleZ) {
    register float value, second, row0, row1;
    asm {
        psq_l value, VEC3.x(right), 0, 0
        psq_l second, VEC3.x(up), 0, 0
        ps_muls0 value, value, scaleX
        ps_muls0 second, second, scaleY
        ps_merge00 row0, value, second
        ps_merge11 row1, value, second
        psq_st row0, 0(matrix), 0, 0
        psq_st row1, 16(matrix), 0, 0
        psq_l value, VEC3.x(look), 0, 0
        ps_muls0 value, value, scaleZ
        stfs value, 8(matrix)
        ps_merge11 value, value, value
        stfs value, 24(matrix)
        lfs value, VEC3.z(right)
        fmuls value, value, scaleX
        stfs value, 32(matrix)
        lfs value, VEC3.z(up)
        fmuls value, value, scaleY
        stfs value, 36(matrix)
        lfs value, VEC3.z(look)
        fmuls value, value, scaleZ
        stfs value, 40(matrix)
    }
}
// clang-format on

inline float GetMtx34Scale(const MTX34& matrix, int column) {
    return math::FSqrt(matrix.m[0][column] * matrix.m[0][column] + matrix.m[1][column] * matrix.m[1][column] +
                       matrix.m[2][column] * matrix.m[2][column]);
}

// One function for each ResNodeData::Billboard. The PERSP ones turn to the position of the camera, and the others to
// its direction. The ROT ones keep the Y axis of the node, and the Y ones turn only around it.
void CalcBillboardStd(MTX34* view, const MTX34* nodes, bool isUniform, const MTX34* camera, const ResMdl model,
                      const u32 id) {
    VEC3 up(view->m[0][1], view->m[1][1], 0.0f);
    if (math::FAbs(up.x) >= EPSILON || math::FAbs(up.y) >= EPSILON) {
        math::VEC3Normalize(&up, &up);
        if (isUniform) {
            float scale = GetMtx34Scale(nodes[id], 0);
            SetMdlViewMtxSR(view, up, scale);
        } else {
            float scaleX = GetMtx34Scale(nodes[id], 0);
            float scaleY = GetMtx34Scale(nodes[id], 1);
            float scaleZ = GetMtx34Scale(nodes[id], 2);
            SetMdlViewMtxSR(view, up, scaleX, scaleY, scaleZ);
        }
    } else {
        math::MTX34Zero(view);
    }
}

void CalcBillboardPerspStd(MTX34* view, const MTX34* nodes, bool isUniform, const MTX34* camera, const ResMdl model,
                           const u32 id) {
    VEC3 right;
    VEC3 up(view->m[0][1], view->m[1][1], view->m[2][1]);
    VEC3 look(-view->m[0][3], -view->m[1][3], -view->m[2][3]);
    if (math::FAbs(look.x) >= EPSILON || math::FAbs(look.y) >= EPSILON || math::FAbs(look.z) >= EPSILON) {
        math::VEC3Normalize(&look, &look);
        math::VEC3Cross(&right, &up, &look);
        if (math::FAbs(right.x) >= EPSILON || math::FAbs(right.y) >= EPSILON || math::FAbs(right.z) >= EPSILON) {
            math::VEC3Normalize(&right, &right);
            math::VEC3Cross(&up, &look, &right);
            if (isUniform) {
                float scale = GetMtx34Scale(nodes[id], 0);
                SetMdlViewMtxSR(view, right, up, look, scale, scale, scale);
            } else {
                float scaleX = GetMtx34Scale(nodes[id], 0);
                float scaleY = GetMtx34Scale(nodes[id], 1);
                float scaleZ = GetMtx34Scale(nodes[id], 2);
                SetMdlViewMtxSR(view, right, up, look, scaleX, scaleY, scaleZ);
            }
            return;
        }
    }
    math::MTX34Zero(view);
}

void CalcBillboardRot(MTX34* view, const MTX34* nodes, bool isUniform, const MTX34* camera, const ResMdl model,
                      const u32 id) {
    VEC3 up;
    int nodeId = model.GetResMdlInfo().GetNodeIDFromMtxID(id);
    if (nodeId >= 0) {
        ResNode node = model.GetResNode(nodeId);
        ResNode parent = node.GetParentNode();
        if (parent.IsValid()) {
            u32 parentId = parent.GetMtxID();
            GetModelLocalAxisY2(&up, &nodes[id], &nodes[parentId]);
        } else {
            up.x = nodes[id].m[0][1];
            up.y = nodes[id].m[1][1];
            up.z = 0.0f;
        }
    } else {
        up.x = nodes[id].m[0][1];
        up.y = nodes[id].m[1][1];
        up.z = 0.0f;
    }
    if (math::FAbs(up.x) >= EPSILON || math::FAbs(up.y) >= EPSILON) {
        math::VEC3Normalize(&up, &up);
        if (isUniform) {
            float scale = GetMtx34Scale(nodes[id], 0);
            SetMdlViewMtxSR(view, up, scale);
        } else {
            float scaleX = GetMtx34Scale(nodes[id], 0);
            float scaleY = GetMtx34Scale(nodes[id], 1);
            float scaleZ = GetMtx34Scale(nodes[id], 2);
            SetMdlViewMtxSR(view, up, scaleX, scaleY, scaleZ);
        }
    } else {
        math::MTX34Zero(view);
    }
}

void CalcBillboardPerspRot(MTX34* view, const MTX34* nodes, bool isUniform, const MTX34* camera, const ResMdl model,
                           const u32 id) {
    VEC3 right;
    VEC3 up;
    VEC3 look(-view->m[0][3], -view->m[1][3], -view->m[2][3]);
    int nodeId = model.GetResMdlInfo().GetNodeIDFromMtxID(id);
    if (nodeId >= 0) {
        ResNode node = model.GetResNode(nodeId);
        ResNode parent = node.GetParentNode();
        if (parent.IsValid()) {
            u32 parentId = parent.GetMtxID();
            GetModelLocalAxisY3(&up, &nodes[id], &nodes[parentId]);
        } else {
            up.x = nodes[id].m[0][1];
            up.y = nodes[id].m[1][1];
            up.z = nodes[id].m[2][1];
        }
    } else {
        up.x = nodes[id].m[0][1];
        up.y = nodes[id].m[1][1];
        up.z = nodes[id].m[2][1];
    }
    if (math::FAbs(look.x) >= EPSILON || math::FAbs(look.y) >= EPSILON || math::FAbs(look.z) >= EPSILON) {
        math::VEC3Normalize(&look, &look);
        math::VEC3Cross(&right, &up, &look);
        if (math::FAbs(right.x) >= EPSILON || math::FAbs(right.y) >= EPSILON || math::FAbs(right.z) >= EPSILON) {
            math::VEC3Normalize(&right, &right);
            math::VEC3Cross(&up, &look, &right);
            if (isUniform) {
                float scale = GetMtx34Scale(nodes[id], 0);
                SetMdlViewMtxSR(view, right, up, look, scale, scale, scale);
            } else {
                float scaleX = GetMtx34Scale(nodes[id], 0);
                float scaleY = GetMtx34Scale(nodes[id], 1);
                float scaleZ = GetMtx34Scale(nodes[id], 2);
                SetMdlViewMtxSR(view, right, up, look, scaleX, scaleY, scaleZ);
            }
            return;
        }
    }
    math::MTX34Zero(view);
}

void CalcBillboardY(MTX34* view, const MTX34* nodes, bool isUniform, const MTX34* camera, const ResMdl model,
                    const u32 id) {
    VEC3 look;
    VEC3 up(view->m[0][1], view->m[1][1], view->m[2][1]);
    VEC3 right(up.y, -up.x, 0.0f);
    if (math::FAbs(up.x) >= EPSILON || math::FAbs(right.x) >= EPSILON || math::FAbs(up.z) >= EPSILON) {
        float scaleY = GetMtx34Scale(nodes[id], 1);
        float inverse = math::FInv(scaleY);
        up *= inverse;
        if (math::FAbs(right.x) >= EPSILON || math::FAbs(right.y) >= EPSILON) {
            math::VEC3Normalize(&right, &right);
            math::VEC3Cross(&look, &right, &up);
            if (isUniform) {
                SetMdlViewMtxSR(view, right, up, look, scaleY, scaleY, scaleY);
            } else {
                float scaleX = GetMtx34Scale(nodes[id], 0);
                float scaleZ = GetMtx34Scale(nodes[id], 2);
                SetMdlViewMtxSR(view, right, up, look, scaleX, scaleY, scaleZ);
            }
            return;
        }
    }
    math::MTX34Zero(view);
}

void CalcBillboardPerspY(MTX34* view, const MTX34* nodes, bool isUniform, const MTX34* camera, const ResMdl model,
                         const u32 id) {
    VEC3 right;
    VEC3 up(view->m[0][1], view->m[1][1], view->m[2][1]);
    VEC3 look(-view->m[0][3], -view->m[1][3], -view->m[2][3]);
    if (math::FAbs(up.x) >= EPSILON || math::FAbs(up.y) >= EPSILON || math::FAbs(up.z) >= EPSILON) {
        float scaleY = GetMtx34Scale(nodes[id], 1);
        float inverse = math::FInv(scaleY);
        up *= inverse;
        math::VEC3Cross(&right, &up, &look);
        if (math::FAbs(right.x) >= EPSILON || math::FAbs(right.y) >= EPSILON || math::FAbs(right.z) >= EPSILON) {
            math::VEC3Normalize(&right, &right);
            math::VEC3Cross(&look, &right, &up);
            if (isUniform) {
                SetMdlViewMtxSR(view, right, up, look, scaleY, scaleY, scaleY);
            } else {
                float scaleX = GetMtx34Scale(nodes[id], 0);
                float scaleZ = GetMtx34Scale(nodes[id], 2);
                SetMdlViewMtxSR(view, right, up, look, scaleX, scaleY, scaleZ);
            }
            return;
        }
    }
    math::MTX34Zero(view);
}

typedef void (*BillboardFunction)(MTX34* view, const MTX34* nodes, bool isUniform, const MTX34* camera,
                                  const ResMdl model, const u32 id);

const BillboardFunction BILLBOARD_FUNCTIONS[ResNodeData::BILLBOARD_COUNT] = {
    NULL,
    CalcBillboardStd,
    CalcBillboardPerspStd,
    CalcBillboardRot,
    CalcBillboardPerspRot,
    CalcBillboardY,
    CalcBillboardPerspY,
};

} // namespace

void CalcView(MTX34* positions, math::MTX33* normals, const MTX34* nodes, const u32* attributes, u32 count,
              const MTX34* camera, const ResMdl model, MTX34* textures) {
    if (count <= 0) {
        return;
    }
    MTX34* views;
    math::MTX33* viewNormals;
    MTX34* viewTextures;
    u32 positionSize = detail::Align32(count * sizeof(MTX34));
    u32 normalSize = detail::Align32(count * sizeof(math::MTX33));
    u32 textureSize = detail::Align32(count * sizeof(MTX34));
    views = positions;
    if (count > 1) {
        math::MTX34MultArray(views, camera, nodes, count);
    } else {
        math::MTX34Mult(views, camera, nodes);
    }

    MTX34* billboards = detail::workmem::GetBillboardMtxTemporary();
    for (u32 i = 0; i < count; i++) {
        u32 attribute = attributes[i];
        ResNodeData::Billboard billboard = WorldMtxAttr::GetBillboard(attribute);
        if (billboard != ResNodeData::BILLBOARD_OFF) {
            MTX34& view = views[i];
            BILLBOARD_FUNCTIONS[billboard](&view, nodes, WorldMtxAttr::IsAllScaleUniform(attribute), camera, model, i);
            s32 nodeId = model.GetResMdlInfo().GetNodeIDFromMtxID(i);
            ResNode node = model.GetResNode(static_cast<u32>(nodeId));
            if (node.IsValid() && node.GetChildNode().IsValid()) {
                MTX34 inverse;
                u32 hasInverse = detail::CalcInvWorldMtx(&inverse, &nodes[i]);
                if (hasInverse == TRUE) {
                    math::MTX34Mult(&billboards[i], &views[i], &inverse);
                } else {
                    math::MTX34Identity(&billboards[i]);
                    billboards[i].m[0][3] = camera->m[0][3];
                    billboards[i].m[1][3] = camera->m[1][3];
                    billboards[i].m[2][3] = camera->m[2][3];
                }
            }
        } else {
            s32 nodeId = model.GetResMdlInfo().GetNodeIDFromMtxID(i);
            if (nodeId < 0) {
                continue;
            }
            ResNode node = model.GetResNode(static_cast<u32>(nodeId));
            if (!node.IsValid()) {
                continue;
            }
            if (!(node.ref().flags & ResNodeData::FLAG_BILLBOARD_PARENT)) {
                continue;
            }
            u32 parentId = model.GetResNode(node.ref().billboardNode).GetMtxID();
            math::MTX34Mult(&views[i], &billboards[parentId], &nodes[i]);
        }
    }

    viewNormals = normals;
    viewTextures = textures;
    if (viewNormals != NULL) {
        for (u32 i = 0; i < count; i++) {
            MTX34& view = views[i];
            math::MTX33& normal = viewNormals[i];
            u32 attribute = attributes[i];
            if (WorldMtxAttr::IsAllScaleUniform(attribute)) {
                if (viewTextures != NULL) {
                    math::MTX34Copy(&viewTextures[i], &view);
                    viewTextures[i].m[0][3] = viewTextures[i].m[1][3] = viewTextures[i].m[2][3] = 0.0f;
                }
                math::MTX34ToMTX33(&normal, &view);
            } else {
                if (viewTextures != NULL) {
                    detail::CalcViewTexMtx(&viewTextures[i], &view);
                    math::MTX34ToMTX33(&normal, &viewTextures[i]);
                } else {
                    detail::CalcViewNrmMtx(&normal, &view);
                }
            }
        }
    }

    DC::FlushRangeNoSync(views, positionSize);
    if (viewNormals != NULL) {
        DC::FlushRangeNoSync(normals, normalSize);
        if (viewTextures != NULL) {
            DC::FlushRangeNoSync(textures, textureSize);
        }
    }
}

void CalcView_LC(MTX34* positions, math::MTX33* normals, const MTX34* nodes, const u32* attributes, u32 count,
                 const MTX34* camera, const ResMdl model, MTX34* textures) {
    if (count <= 0) {
        return;
    }
    detail::MtxCacheMap* cache = static_cast<detail::MtxCacheMap*>(ut::LC::GetBase());
    MTX34* currentViews = reinterpret_cast<MTX34*>(cache->currentViews);
    math::MTX33* currentNormals = reinterpret_cast<math::MTX33*>(cache->currentNormals);
    MTX34* currentTextures = reinterpret_cast<MTX34*>(cache->currentTextures);
    MTX34* previousViews = reinterpret_cast<MTX34*>(cache->previousViews);
    math::MTX33* previousNormals = reinterpret_cast<math::MTX33*>(cache->previousNormals);
    MTX34* previousTextures = reinterpret_cast<MTX34*>(cache->previousTextures);

    u32 positionSize = detail::Align32(count * sizeof(MTX34));
    DC::InvalidateRange(positions, positionSize);
    u32 queueLength = 1;
    u32 normalSize, textureSize;
    if (normals != NULL) {
        queueLength++;
        normalSize = detail::Align32(count * sizeof(math::MTX33));
        DC::InvalidateRange(normals, normalSize);
        if (textures != NULL) {
            queueLength++;
            textureSize = detail::Align32(count * sizeof(MTX34));
            DC::InvalidateRange(textures, textureSize);
        }
    }
    MTX34* billboards = detail::workmem::GetBillboardMtxTemporary();
    ut::LC::QueueWait(0);

    // The cache has space for 40 matrices at a time
    u32 base;
    for (base = 0; base < count; base += 40) {
        u32 remaining = count - base;
        u32 blockCount, normalBlockCount;
        if (remaining > 40) {
            remaining = 40;
            blockCount = 60;
            normalBlockCount = 45;
        } else {
            blockCount = detail::Align32(remaining * sizeof(MTX34)) / 32;
            normalBlockCount = detail::Align32(remaining * sizeof(math::MTX33)) / 32;
        }
        ut::LC::QueueWait(queueLength);
        if (remaining > 1) {
            math::MTX34MultArray(currentViews, camera, &nodes[base], remaining);
        } else {
            math::MTX34Mult(currentViews, camera, &nodes[base]);
        }

        for (u32 i = 0; i < remaining; i++) {
            u32 attribute = attributes[base + i];
            ResNodeData::Billboard billboard = WorldMtxAttr::GetBillboard(attribute);
            if (billboard != ResNodeData::BILLBOARD_OFF) {
                MTX34& view = currentViews[i];
                BILLBOARD_FUNCTIONS[billboard](&view, nodes, WorldMtxAttr::IsAllScaleUniform(attribute), camera,
                                               model, base + i);
                s32 nodeId = model.GetResMdlInfo().GetNodeIDFromMtxID(base + i);
                ResNode node = model.GetResNode(static_cast<u32>(nodeId));
                if (node.IsValid() && node.GetChildNode().IsValid()) {
                    MTX34 inverse;
                    u32 hasInverse = detail::CalcInvWorldMtx(&inverse, &nodes[base + i]);
                    if (hasInverse == TRUE) {
                        math::MTX34Mult(&billboards[base + i], &currentViews[i], &inverse);
                    } else {
                        math::MTX34Identity(&billboards[base + i]);
                        billboards[base + i].m[0][3] = camera->m[0][3];
                        billboards[base + i].m[1][3] = camera->m[1][3];
                        billboards[base + i].m[2][3] = camera->m[2][3];
                    }
                }
            } else {
                s32 nodeId = model.GetResMdlInfo().GetNodeIDFromMtxID(base + i);
                if (nodeId < 0) {
                    continue;
                }
                ResNode node = model.GetResNode(static_cast<u32>(nodeId));
                if (!node.IsValid()) {
                    continue;
                }
                if (!(node.ref().flags & ResNodeData::FLAG_BILLBOARD_PARENT)) {
                    continue;
                }
                u32 parentId = model.GetResNode(node.ref().billboardNode).GetMtxID();
                math::MTX34Mult(&currentViews[i], &billboards[parentId], &nodes[base + i]);
            }
        }
        ut::LC::StoreBlocks(&positions[base], currentViews, blockCount);

        if (normals != NULL) {
            for (u32 i = 0; i < remaining; i++) {
                MTX34& view = currentViews[i];
                math::MTX33& normal = currentNormals[i];
                u32 attribute = attributes[base + i];
                if (WorldMtxAttr::IsAllScaleUniform(attribute)) {
                    if (textures != NULL) {
                        math::MTX34Copy(&currentTextures[i], &view);
                        currentTextures[i].m[0][3] = currentTextures[i].m[1][3] = currentTextures[i].m[2][3] = 0.0f;
                    }
                    math::MTX34ToMTX33(&normal, &view);
                } else {
                    if (textures != NULL) {
                        detail::CalcViewTexMtx(&currentTextures[i], &view);
                        math::MTX34ToMTX33(&normal, &currentTextures[i]);
                    } else {
                        detail::CalcViewNrmMtx(&normal, &view);
                    }
                }
            }
        }
        if (normals != NULL) {
            ut::LC::StoreBlocks(&normals[base], currentNormals, normalBlockCount);
            if (textures != NULL) {
                ut::LC::StoreBlocks(&textures[base], currentTextures, blockCount);
            }
        }
        std::swap(currentViews, previousViews);
        std::swap(currentNormals, previousNormals);
        std::swap(currentTextures, previousTextures);
    }
}

void CalcView_LC_DMA_ModelMtx(MTX34* positions, math::MTX33* normals, const MTX34* nodes, const u32* attributes,
                              u32 count, const MTX34* camera, const ResMdl model, MTX34* textures) {
    if (count <= 0) {
        return;
    }
    detail::MtxCacheMap* cache = static_cast<detail::MtxCacheMap*>(ut::LC::GetBase());
    MTX34* currentNodes = reinterpret_cast<MTX34*>(cache->currentNodes);
    MTX34* currentViews = reinterpret_cast<MTX34*>(cache->currentViews);
    math::MTX33* currentNormals = reinterpret_cast<math::MTX33*>(cache->currentNormals);
    MTX34* currentTextures = reinterpret_cast<MTX34*>(cache->currentTextures);
    MTX34* previousNodes = reinterpret_cast<MTX34*>(cache->previousNodes);
    MTX34* previousViews = reinterpret_cast<MTX34*>(cache->previousViews);
    math::MTX33* previousNormals = reinterpret_cast<math::MTX33*>(cache->previousNormals);
    MTX34* previousTextures = reinterpret_cast<MTX34*>(cache->previousTextures);

    u32 positionSize = detail::Align32(count * sizeof(MTX34));
    DC::InvalidateRange(positions, positionSize);
    u32 queueLength = 1;
    u32 normalSize, textureSize;
    if (normals != NULL) {
        queueLength++;
        normalSize = detail::Align32(count * sizeof(math::MTX33));
        DC::InvalidateRange(normals, normalSize);
        if (textures != NULL) {
            queueLength++;
            textureSize = detail::Align32(count * sizeof(MTX34));
            DC::InvalidateRange(textures, textureSize);
        }
    }
    MTX34* billboards = detail::workmem::GetBillboardMtxTemporary();
    ut::LC::QueueWait(0);

    u32 blockCount;
    if (count > 40) {
        blockCount = 60;
    } else {
        blockCount = detail::Align32(count * sizeof(MTX34)) / 32;
    }
    ut::LC::LoadBlocks(currentNodes, const_cast<MTX34*>(nodes), blockCount);
    if (count > 20) {
        ut::LC::QueueWaitEx(0);
    } else {
        ut::LC::QueueWait(0);
    }

    // The cache has space for 40 matrices at a time
    u32 base;
    for (base = 0; base < count; base += 40) {
        u32 remaining = count - base;
        u32 blockCount, normalBlockCount;
        if (remaining > 40) {
            remaining = 40;
            blockCount = 60;
            normalBlockCount = 45;
        } else {
            blockCount = detail::Align32(remaining * sizeof(MTX34)) / 32;
            normalBlockCount = detail::Align32(remaining * sizeof(math::MTX33)) / 32;
        }
        ut::LC::QueueWait(queueLength);
        if (base + 40 < count) {
            u32 nextCount = count - base - 40;
            u32 nextBlockCount;
            if (nextCount > 40) {
                nextBlockCount = 60;
            } else {
                nextBlockCount = detail::Align32(nextCount * sizeof(MTX34)) / 32;
            }
            ut::LC::LoadBlocks(previousNodes, const_cast<MTX34*>(&nodes[base + 40]), nextBlockCount);
        }
        if (remaining > 1) {
            math::MTX34MultArray(currentViews, camera, currentNodes, remaining);
        } else {
            math::MTX34Mult(currentViews, camera, currentNodes);
        }

        for (u32 i = 0; i < remaining; i++) {
            u32 attribute = attributes[base + i];
            ResNodeData::Billboard billboard = WorldMtxAttr::GetBillboard(attribute);
            if (billboard != ResNodeData::BILLBOARD_OFF) {
                MTX34& view = currentViews[i];
                BILLBOARD_FUNCTIONS[billboard](&view, nodes, WorldMtxAttr::IsAllScaleUniform(attribute), camera,
                                               model, base + i);
                s32 nodeId = model.GetResMdlInfo().GetNodeIDFromMtxID(base + i);
                ResNode node = model.GetResNode(static_cast<u32>(nodeId));
                if (node.IsValid() && node.GetChildNode().IsValid()) {
                    MTX34 inverse;
                    u32 hasInverse = detail::CalcInvWorldMtx(&inverse, &nodes[base + i]);
                    if (hasInverse == TRUE) {
                        math::MTX34Mult(&billboards[base + i], &currentViews[i], &inverse);
                    } else {
                        math::MTX34Identity(&billboards[base + i]);
                        billboards[base + i].m[0][3] = camera->m[0][3];
                        billboards[base + i].m[1][3] = camera->m[1][3];
                        billboards[base + i].m[2][3] = camera->m[2][3];
                    }
                }
            } else {
                s32 nodeId = model.GetResMdlInfo().GetNodeIDFromMtxID(base + i);
                if (nodeId < 0) {
                    continue;
                }
                ResNode node = model.GetResNode(static_cast<u32>(nodeId));
                if (!node.IsValid()) {
                    continue;
                }
                if (!(node.ref().flags & ResNodeData::FLAG_BILLBOARD_PARENT)) {
                    continue;
                }
                u32 parentId = model.GetResNode(node.ref().billboardNode).GetMtxID();
                math::MTX34Mult(&currentViews[i], &billboards[parentId], &nodes[base + i]);
            }
        }
        ut::LC::StoreBlocks(&positions[base], currentViews, blockCount);

        if (normals != NULL) {
            for (u32 i = 0; i < remaining; i++) {
                MTX34& view = currentViews[i];
                math::MTX33& normal = currentNormals[i];
                u32 attribute = attributes[base + i];
                if (WorldMtxAttr::IsAllScaleUniform(attribute)) {
                    if (textures != NULL) {
                        math::MTX34Copy(&currentTextures[i], &view);
                        currentTextures[i].m[0][3] = currentTextures[i].m[1][3] = currentTextures[i].m[2][3] = 0.0f;
                    }
                    math::MTX34ToMTX33(&normal, &view);
                } else {
                    if (textures != NULL) {
                        detail::CalcViewTexMtx(&currentTextures[i], &view);
                        math::MTX34ToMTX33(&normal, &currentTextures[i]);
                    } else {
                        detail::CalcViewNrmMtx(&normal, &view);
                    }
                }
            }
        }
        if (normals != NULL) {
            ut::LC::StoreBlocks(&normals[base], currentNormals, normalBlockCount);
            if (textures != NULL) {
                ut::LC::StoreBlocks(&textures[base], currentTextures, blockCount);
            }
        }
        std::swap(currentNodes, previousNodes);
        std::swap(currentViews, previousViews);
        std::swap(currentNormals, previousNormals);
        std::swap(currentTextures, previousTextures);
    }
}

} // namespace g3d
} // namespace nw4r
