#include "nw4r/g3d_draw.h"

namespace nw4r {
namespace g3d {

void CalcVtx(ResMdl model, AnmObjShp* animation, ResVtxPosData** positions, ResVtxNrmData** normals,
             ResVtxClrData** colors) {
    using math::VEC3;
    using ut::Color;

    u32 count = model.GetResVtxPosNumEntries();
    for (u32 id = 0; id < count; id++) {
        if (!animation->TestExistence(id)) {
            continue;
        }
        ShpAnmResult buffer;
        const ShpAnmResult* result = animation->GetResult(&buffer, id);
        if (!(result->flags & ShpAnmResult::FLAG_EXISTS)) {
            continue;
        }

        if (result->flags & ShpAnmResult::FLAG_POSITIONS) {
            struct KeyShape {
                const VEC3* vertex;
                float weight;
            };
            ResVtxPos base = result->baseVertices.positions;
            KeyShape shapes[ShpAnmResult::MAX_SHAPES + 1];
            int shapeCount = 0;
            ResVtxPos target(positions[id]);
            VEC3* vertex = static_cast<VEC3*>(target.GetData());
            if (result->baseWeight != 0.0f) {
                const VEC3* vertices;
                u8 stride;
                base.GetArray(reinterpret_cast<const void**>(&vertices), &stride);
                shapes[shapeCount].vertex = vertices;
                shapes[shapeCount].weight = result->baseWeight;
                shapeCount++;
            }
            for (int i = 0; i < static_cast<int>(result->count); i++) {
                if (result->shapes[i].weight == 0.0f) {
                    continue;
                }
                ResVtxPos shape(result->shapes[i].vertices.positions);
                const void* vertices = shape.GetData();
                shapes[shapeCount].vertex = static_cast<const VEC3*>(vertices);
                shapes[shapeCount].weight = result->shapes[i].weight;
                shapeCount++;
            }

            u32 vertexCount = base.GetCount();
            const VEC3* const vertexEnd = reinterpret_cast<const VEC3*>(reinterpret_cast<const u8*>(vertex) +
                                                                        vertexCount * sizeof(VEC3));
            const KeyShape* const shapeEnd = shapes + shapeCount;
            for (; vertex < vertexEnd; vertex++) {
                register float xy, z;
                KeyShape& first = shapes[0];
                register float firstWeight = first.weight;
                register const void* firstVertex = first.vertex;
                // clang-format off
                asm {
                    psq_l xy, VEC3.x(firstVertex), 0, 0
                    psq_l z, VEC3.z(firstVertex), 1, 0
                    ps_mul xy, xy, firstWeight
                    ps_mul z, z, firstWeight
                }
                // clang-format on
                first.vertex =
                    reinterpret_cast<const VEC3*>(reinterpret_cast<const u8*>(first.vertex) + sizeof(VEC3));
                for (KeyShape* shape = &shapes[1]; shape < shapeEnd; shape++) {
                    register float weight = shape->weight;
                    register const void* source = shape->vertex;
                    register float xyPart, zPart;
                    // clang-format off
                    asm {
                        psq_l xyPart, VEC3.x(source), 0, 0
                        psq_l zPart, VEC3.z(source), 1, 0
                        ps_madd xy, xyPart, weight, xy
                        ps_madd z, zPart, weight, z
                    }
                    // clang-format on
                    shape->vertex =
                        reinterpret_cast<const VEC3*>(reinterpret_cast<const u8*>(shape->vertex) + sizeof(VEC3));
                }
                register void* result = vertex;
                // clang-format off
                asm {
                    psq_st xy, VEC3.x(result), 0, 0
                    psq_st z, VEC3.z(result), 1, 0
                }
                // clang-format on
            }
            DC::StoreRange(target.GetData(), vertexCount * sizeof(VEC3));
        }
        if ((result->flags & ShpAnmResult::FLAG_NORMALS) && normals != NULL) {
            struct KeyShape {
                const VEC3* vertex;
                float weight;
            };
            ResVtxNrm base = result->baseVertices.normals;
            KeyShape shapes[ShpAnmResult::MAX_SHAPES + 1];
            int shapeCount = 0;
            ResVtxNrm target(normals[base.GetID()]);
            VEC3* vertex = static_cast<VEC3*>(target.GetData());
            if (result->baseWeight != 0.0f) {
                const VEC3* vertices;
                u8 stride;
                base.GetArray(reinterpret_cast<const void**>(&vertices), &stride);
                shapes[shapeCount].vertex = vertices;
                shapes[shapeCount].weight = result->baseWeight;
                shapeCount++;
            }
            for (int i = 0; i < static_cast<int>(result->count); i++) {
                if (result->shapes[i].weight == 0.0f) {
                    continue;
                }
                ResVtxNrm shape(result->shapes[i].vertices.normals);
                const void* vertices = shape.GetData();
                shapes[shapeCount].vertex = static_cast<const VEC3*>(vertices);
                shapes[shapeCount].weight = result->shapes[i].weight;
                shapeCount++;
            }

            u32 vertexCount = base.GetCount();
            const VEC3* const vertexEnd = reinterpret_cast<const VEC3*>(reinterpret_cast<const u8*>(vertex) +
                                                                        vertexCount * sizeof(VEC3));
            const KeyShape* const shapeEnd = shapes + shapeCount;
            for (; vertex < vertexEnd; vertex++) {
                register float xy, z;
                KeyShape& first = shapes[0];
                register float firstWeight = first.weight;
                register const void* firstVertex = first.vertex;
                // clang-format off
                asm {
                    psq_l xy, VEC3.x(firstVertex), 0, 0
                    psq_l z, VEC3.z(firstVertex), 1, 0
                    ps_mul xy, xy, firstWeight
                    ps_mul z, z, firstWeight
                }
                // clang-format on
                first.vertex =
                    reinterpret_cast<const VEC3*>(reinterpret_cast<const u8*>(first.vertex) + sizeof(VEC3));
                for (KeyShape* shape = &shapes[1]; shape < shapeEnd; shape++) {
                    register float weight = shape->weight;
                    register const void* source = shape->vertex;
                    register float xyPart, zPart;
                    // clang-format off
                    asm {
                        psq_l xyPart, VEC3.x(source), 0, 0
                        psq_l zPart, VEC3.z(source), 1, 0
                        ps_madd xy, xyPart, weight, xy
                        ps_madd z, zPart, weight, z
                    }
                    // clang-format on
                    shape->vertex =
                        reinterpret_cast<const VEC3*>(reinterpret_cast<const u8*>(shape->vertex) + sizeof(VEC3));
                }
                register void* result = vertex;
                // clang-format off
                asm {
                    psq_st xy, VEC3.x(result), 0, 0
                    psq_st z, VEC3.z(result), 1, 0
                }
                // clang-format on
            }
            DC::StoreRange(target.GetData(), vertexCount * sizeof(VEC3));
        }
        if ((result->flags & ShpAnmResult::FLAG_COLORS) && colors != NULL) {
            struct KeyShape {
                const Color* vertex;
                float weight;
            };
            ResVtxClr base = result->baseVertices.colors;
            KeyShape shapes[ShpAnmResult::MAX_SHAPES + 1];
            int shapeCount = 0;
            ResVtxClr target(colors[base.GetID()]);
            Color* vertex = static_cast<Color*>(target.GetData());
            if (result->baseWeight != 0.0f) {
                const Color* vertices;
                u8 stride;
                base.GetArray(reinterpret_cast<const void**>(&vertices), &stride);
                shapes[shapeCount].vertex = vertices;
                shapes[shapeCount].weight = result->baseWeight;
                shapeCount++;
            }
            for (int i = 0; i < static_cast<int>(result->count); i++) {
                if (result->shapes[i].weight == 0.0f) {
                    continue;
                }
                ResVtxClr shape(result->shapes[i].vertices.colors);
                const void* vertices = shape.GetData();
                shapes[shapeCount].vertex = static_cast<const Color*>(vertices);
                shapes[shapeCount].weight = result->shapes[i].weight;
                shapeCount++;
            }

            u32 vertexCount = base.GetCount();
            const Color* const vertexEnd = reinterpret_cast<const Color*>(reinterpret_cast<const u8*>(vertex) +
                                                                        vertexCount * sizeof(Color));
            const KeyShape* const shapeEnd = shapes + shapeCount;
            for (; vertex < vertexEnd; vertex++) {
                register float redGreen, blueAlpha;
                KeyShape& first = shapes[0];
                register float firstWeight = first.weight;
                register const void* firstVertex = first.vertex;
                // clang-format off
                asm {
                    psq_l redGreen, Color.r(firstVertex), 0, 2
                    psq_l blueAlpha, Color.b(firstVertex), 0, 2
                    ps_mul redGreen, redGreen, firstWeight
                    ps_mul blueAlpha, blueAlpha, firstWeight
                }
                // clang-format on
                first.vertex =
                    reinterpret_cast<const Color*>(reinterpret_cast<const u8*>(first.vertex) + sizeof(Color));
                for (KeyShape* shape = &shapes[1]; shape < shapeEnd; shape++) {
                    register float weight = shape->weight;
                    register const void* source = shape->vertex;
                    register float redGreenPart, blueAlphaPart;
                    // clang-format off
                    asm {
                        psq_l redGreenPart, Color.r(source), 0, 2
                        psq_l blueAlphaPart, Color.b(source), 0, 2
                        ps_madd redGreen, redGreenPart, weight, redGreen
                        ps_madd blueAlpha, blueAlphaPart, weight, blueAlpha
                    }
                    // clang-format on
                    shape->vertex =
                        reinterpret_cast<const Color*>(reinterpret_cast<const u8*>(shape->vertex) + sizeof(Color));
                }
                register void* result = vertex;
                // clang-format off
                asm {
                    psq_st redGreen, Color.r(result), 0, 2
                    psq_st blueAlpha, Color.b(result), 0, 2
                }
                // clang-format on
            }
            DC::StoreRange(target.GetData(), vertexCount * sizeof(Color));
        }
    }
}

} // namespace g3d
} // namespace nw4r
