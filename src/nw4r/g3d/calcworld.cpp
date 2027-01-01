#include "nw4r/g3d_draw.h"

namespace nw4r {
namespace g3d {

using detail::WorldMtxAttr;

void WorldMtxManip::SetScale(float x, float y, float z) {
    scale_->x = x;
    scale_->y = y;
    scale_->z = z;
    if (x == y && x == z) {
        if (1.0f == x) {
            *attributes_ |= WorldMtxAttr::SCALE_ONE;
        } else {
            *attributes_ |= WorldMtxAttr::SCALE_UNIFORM;
            *attributes_ &= ~(WorldMtxAttr::SCALE_ONE | WorldMtxAttr::ALL_SCALE_ONE);
        }
    } else {
        *attributes_ &= ~(WorldMtxAttr::SCALE_UNIFORM | WorldMtxAttr::ALL_SCALE_UNIFORM | WorldMtxAttr::SCALE_ONE |
                          WorldMtxAttr::ALL_SCALE_ONE);
    }
}

void CalcWorld(math::MTX34* matrices, u32* attributes, const u8* code, const math::MTX34* base, ResMdl model,
               AnmObjChr* animation, FuncObjCalcWorld* function, u32 rootAttributes) {
    u8 operation;
    ChrAnmResult buffer;
    const ChrAnmResult* result = NULL;
    if (code == NULL) {
        code = model.GetResByteCode("NodeTree");
        if (code == NULL) {
            return;
        }
    }

    bool isXsi = model.GetResMdlInfo().GetScalingRule() == SCALINGRULE_SOFTIMAGE;
    bool isTranslationIgnored = WorldMtxAttr::IsIgnoreTrans(rootAttributes);
    math::VEC3* scales = detail::workmem::GetScaleTemporary();
    scales[0].x = scales[0].y = scales[0].z = 1.0f;
    math::MTX34Copy(matrices, base);
    u32* ids = detail::workmem::GetMtxIDTemporary();
    u32 idCount = 0;
    attributes[0] = rootAttributes;

    while ((operation = *code) != ResByteCodeData::END) {
        if (operation == ResByteCodeData::CALC) {
            const ResByteCodeData::CalcParams* command = reinterpret_cast<const ResByteCodeData::CalcParams*>(code);
            u32 nodeId = (command->nodeHigh << 8) + command->nodeLow;
            u32 parentId = (command->parentHigh << 8) + command->parentLow;
            ResNode node = model.GetResNode(nodeId);
            u32 matrixId = node.GetMtxID();
            ids[idCount++] = matrixId;
            math::MTX34* matrix = &matrices[matrixId];
            math::VEC3* scale = &scales[matrixId];
            math::MTX34* parentMatrix = &matrices[parentId];
            math::VEC3* parentScale = &scales[parentId];
            u32 parentAttributes = attributes[parentId];

            if (animation != NULL) {
                result = animation->GetResult(&buffer, node.GetID());
            }
            if (animation == NULL || result->flags == 0) {
                node.CalcChrAnmResult(&buffer);
                result = &buffer;
            }
            if (nodeId != 0 && isTranslationIgnored) {
                if (result != &buffer) {
                    buffer = *result;
                    result = &buffer;
                }
                buffer.flags |= ChrAnmResult::FLAG_PATCH_TRANS;
                node.PatchChrAnmResult(&buffer);
            }
            if (function != NULL) {
                if (result != &buffer) {
                    buffer = *result;
                    result = &buffer;
                }
                function->CheckCallbackA(nodeId, &buffer, model);
            }

            if (isXsi) {
                attributes[matrixId] =
                    detail::dcc::CalcWorldMtx_Xsi(matrix, scale, parentMatrix, parentScale, parentAttributes, result);
            } else if (result->flags & ChrAnmResult::FLAG_SSC_APPLY) {
                attributes[matrixId] =
                    detail::dcc::CalcWorldMtx_Maya_SSC_Apply(matrix, scale, parentMatrix, parentScale,
                                                             parentAttributes, result);
            } else {
                attributes[matrixId] =
                    detail::dcc::CalcWorldMtx_Basic(matrix, scale, parentMatrix, parentScale, parentAttributes, result);
            }
            attributes[matrixId] = WorldMtxAttr::SetBillboard(attributes[matrixId], node.GetBillboardMode());
            if (function != NULL) {
                function->CheckCallbackB(nodeId, matrix, scale, &attributes[matrixId], model);
            }
            code += sizeof(ResByteCodeData::CalcParams);
        } else {
            const ResByteCodeData::MtxDupParams* command =
                reinterpret_cast<const ResByteCodeData::MtxDupParams*>(code);
            u32 targetId = (command->targetHigh << 8) + command->targetLow;
            u32 sourceId = (command->sourceHigh << 8) + command->sourceLow;
            ids[idCount++] = targetId;
            attributes[targetId] = attributes[sourceId];
            math::MTX34Copy(&matrices[targetId], &matrices[sourceId]);
            scales[targetId] = scales[sourceId];
            code += sizeof(ResByteCodeData::MtxDupParams);
        }
    }

    for (u32 i = 0; i < idCount; i++) {
        u32 id = ids[i];
        if (scales[id].x == 1.0f && scales[id].y == 1.0f && scales[id].z == 1.0f) {
            continue;
        }
        math::MTX34Scale(&matrices[id], &matrices[id], &scales[id]);
    }
    if (function != NULL) {
        function->CheckCallbackC(matrices, model);
    }
}

void CalcWorld(math::MTX34* matrices, u32* attributes, const u8* code, const math::MTX34* base, ResMdl model,
               AnmObjChr* animation, FuncObjCalcWorld* function) {
    CalcWorld(matrices, attributes, code, base, model, animation, function, WorldMtxAttr::GetRootMtxAttr());
}

void CalcSkinning(math::MTX34* matrices, u32* attributes, const ResMdl model, const u8* code) {
    u8 operation;
    if (code == NULL) {
        code = model.GetResByteCode("NodeMix");
        if (code == NULL) {
            return;
        }
    }

    math::MTX34* skinningMatrices = detail::workmem::GetSkinningMtxTemporary();
    while ((operation = *code) != ResByteCodeData::END) {
        if (operation == ResByteCodeData::WEIGHT) {
            const ResByteCodeData::WeightParams* command =
                reinterpret_cast<const ResByteCodeData::WeightParams*>(code);
            u32 targetId = (command->targetHigh << 8) + command->targetLow;
            u32 count = command->count;
            attributes[targetId] = WorldMtxAttr::GetRootMtxAttr();
            code += sizeof(ResByteCodeData::WeightParams);

            // Each register has two numbers of the sum
            register float sum00, sum02;
            register float sum10, sum12;
            register float sum20, sum22;
            sum00 = 0.0f;
            asm {
                ps_merge00 sum00, sum00, sum00
                ps_merge00 sum02, sum00, sum00
                ps_merge00 sum10, sum00, sum00
                ps_merge00 sum12, sum00, sum00
                ps_merge00 sum20, sum00, sum00
                ps_merge00 sum22, sum00, sum00
            }
            for (u32 i = 0; i < count; i++) {
                const ResByteCodeData::WeightEntry* entry =
                    reinterpret_cast<const ResByteCodeData::WeightEntry*>(code);
                u32 id = (entry->matrixHigh << 8) + entry->matrixLow;
                u32 bits = entry->weight[0] << 24 | entry->weight[1] << 16 | entry->weight[2] << 8 | entry->weight[3];
                register float weight = *reinterpret_cast<float*>(&bits);
                register float part00, part02;
                register float part10, part12;
                register float part20, part22;
                register math::MTX34* part = &skinningMatrices[id];
                asm {
                    psq_l part00, 0(part), 0, 0
                    psq_l part02, 8(part), 0, 0
                    psq_l part10, 16(part), 0, 0
                    psq_l part12, 24(part), 0, 0
                    psq_l part20, 32(part), 0, 0
                    psq_l part22, 40(part), 0, 0
                    ps_madds0 sum00, part00, weight, sum00
                    ps_madds0 sum02, part02, weight, sum02
                    ps_madds0 sum10, part10, weight, sum10
                    ps_madds0 sum12, part12, weight, sum12
                    ps_madds0 sum20, part20, weight, sum20
                    ps_madds0 sum22, part22, weight, sum22
                }
                attributes[targetId] &= attributes[id];
                code += sizeof(ResByteCodeData::WeightEntry);
            }
            register math::MTX34* target = &matrices[targetId];
            asm {
                psq_st sum00, 0(target), 0, 0
                psq_st sum02, 8(target), 0, 0
                psq_st sum10, 16(target), 0, 0
                psq_st sum12, 24(target), 0, 0
                psq_st sum20, 32(target), 0, 0
                psq_st sum22, 40(target), 0, 0
            }
        } else {
            const ResByteCodeData::EvpMtxParams* command =
                reinterpret_cast<const ResByteCodeData::EvpMtxParams*>(code);
            u32 matrixId = (command->matrixHigh << 8) + command->matrixLow;
            u32 nodeId = (command->nodeHigh << 8) + command->nodeLow;
            math::MTX34Mult(&skinningMatrices[matrixId], &matrices[matrixId],
                            static_cast<const math::MTX34*>(&model.GetResNode(nodeId).ref().inverseMatrix));
            code += sizeof(ResByteCodeData::EvpMtxParams);
        }
    }

    ResMdlInfo info = model.GetResMdlInfo();
    switch (info.GetEnvelopeMatrixMode()) {
    case ResMdlInfo::ENVELOPE_NORMAL: {
        return;
    }
    case ResMdlInfo::ENVELOPE_APPROXIMATE: {
        u32 weighted = info.GetNumPosNrmMtx() - model.GetResNodeNumEntries();
        u32 end = info.GetNumViewMtx();
        u32 begin = end - weighted;
        for (u32 i = begin; i < end; i++) {
            attributes[i] |= WorldMtxAttr::SCALE_UNIFORM;
            attributes[i] |= WorldMtxAttr::ALL_SCALE_UNIFORM;
        }
        break;
    }
    case ResMdlInfo::ENVELOPE_EXACT: {
        u32 weighted = info.GetNumPosNrmMtx() - model.GetResNodeNumEntries();
        u32 end = info.GetNumViewMtx();
        u32 begin = end - weighted;
        for (u32 i = begin; i < end; i++) {
            attributes[i] &= ~WorldMtxAttr::ALL_SCALE_UNIFORM;
        }
        break;
    }
    }
}

} // namespace g3d
} // namespace nw4r
