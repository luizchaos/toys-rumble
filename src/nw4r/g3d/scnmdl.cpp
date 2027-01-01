#include <new>

#include "nw4r/g3d_draw.h"
#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

NW4R_G3D_TYPE_DEF(ScnMdl);

ResTexObj ScnMdl::CopiedMatAccess::GetResTexObj(bool isChanged) {
    if (model_ != NULL && textures_.IsValid()) {
        if (isChanged) {
            model_->MatBufferDirty(material_, BUFFER_RESTEXOBJ);
        }
        return textures_;
    }
    return ResTexObj(NULL);
}

ResTlutObj ScnMdl::CopiedMatAccess::GetResTlutObj(bool isChanged) {
    if (model_ != NULL && palettes_.IsValid()) {
        if (isChanged) {
            model_->MatBufferDirty(material_, BUFFER_RESTLUTOBJ);
        }
        return palettes_;
    }
    return ResTlutObj(NULL);
}

ResTexSrt ScnMdl::CopiedMatAccess::GetResTexSrt(bool isChanged) {
    if (model_ != NULL && textureMatrices_.IsValid()) {
        if (isChanged) {
            model_->MatBufferDirty(material_, BUFFER_RESTEXSRT);
        }
        return textureMatrices_;
    }
    return ResTexSrt(NULL);
}

ResGenMode ScnMdl::CopiedMatAccess::GetResGenMode(bool isChanged) {
    if (model_ != NULL && generationMode_.IsValid()) {
        if (isChanged) {
            model_->MatBufferDirty(material_, BUFFER_RESGENMODE);
        }
        return generationMode_;
    }
    return ResGenMode(NULL);
}

ResMatPix ScnMdl::CopiedMatAccess::GetResMatPix(bool isChanged) {
    if (model_ != NULL && pixel_.IsValid()) {
        if (isChanged) {
            model_->MatBufferDirty(material_, BUFFER_RESMATPIX);
        }
        return pixel_;
    }
    return ResMatPix(NULL);
}

ResMatTevColor ScnMdl::CopiedMatAccess::GetResMatTevColor(bool isChanged) {
    if (model_ != NULL && colors_.IsValid()) {
        if (isChanged) {
            model_->MatBufferDirty(material_, BUFFER_RESMATTEVCOLOR);
        }
        return colors_;
    }
    return ResMatTevColor(NULL);
}

ResMatTexCoordGen ScnMdl::CopiedMatAccess::GetResMatTexCoordGen(bool isChanged) {
    if (model_ != NULL && coordinates_.IsValid()) {
        if (isChanged) {
            model_->MatBufferDirty(material_, BUFFER_RESMATTEXCOORDGEN);
        }
        return coordinates_;
    }
    return ResMatTexCoordGen(NULL);
}

ResTev ScnMdl::CopiedMatAccess::GetResTev(bool isChanged) {
    if (model_ != NULL && tev_.IsValid()) {
        if (isChanged) {
            model_->MatBufferDirty(material_, BUFFER_RESTEV);
        }
        return tev_;
    }
    return ResTev(NULL);
}

ScnMdl::CopiedMatAccess::CopiedMatAccess(ScnMdl* model, u32 material)
    : textures_(NULL),
      palettes_(NULL),
      textureMatrices_(NULL),
      channels_(NULL),
      generationMode_(NULL),
      misc_(NULL),
      pixel_(NULL),
      colors_(NULL),
      indirectMatrices_(NULL),
      coordinates_(NULL),
      tev_(NULL) {
    if (model != NULL && model->GetResMdl().GetResMat(material).IsValid()) {
        model_ = model;
        material_ = material;

        DrawResMdlReplacement& copies = model->replacement_;
        if (copies.textures != NULL) {
            textures_ = ResTexObj(&copies.textures[material]);
        } else {
            textures_ = ResTexObj(NULL);
        }
        if (copies.palettes != NULL) {
            palettes_ = ResTlutObj(&copies.palettes[material]);
        } else {
            palettes_ = ResTlutObj(NULL);
        }
        if (copies.textureMatrices != NULL) {
            textureMatrices_ = ResTexSrt(&copies.textureMatrices[material]);
        } else {
            textureMatrices_ = ResTexSrt(NULL);
        }
        if (copies.channels != NULL) {
            channels_ = ResMatChan(&copies.channels[material]);
        } else {
            channels_ = ResMatChan(NULL);
        }
        if (copies.generationModes != NULL) {
            generationMode_ = ResGenMode(&copies.generationModes[material]);
        } else {
            generationMode_ = ResGenMode(NULL);
        }
        if (copies.misc != NULL) {
            misc_ = ResMatMisc(&copies.misc[material]);
        } else {
            misc_ = ResMatMisc(NULL);
        }
        if (copies.pixels != NULL) {
            pixel_ = ResMatPix(&copies.pixels[material]);
        } else {
            pixel_ = ResMatPix(NULL);
        }
        if (copies.colors != NULL) {
            colors_ = ResMatTevColor(&copies.colors[material]);
        } else {
            colors_ = ResMatTevColor(NULL);
        }
        if (copies.indirectMatrices != NULL) {
            indirectMatrices_ = ResMatIndMtxAndScale(&copies.indirectMatrices[material]);
        } else {
            indirectMatrices_ = ResMatIndMtxAndScale(NULL);
        }
        if (copies.coordinates != NULL) {
            coordinates_ = ResMatTexCoordGen(&copies.coordinates[material]);
        } else {
            coordinates_ = ResMatTexCoordGen(NULL);
        }
        if (copies.tevs != NULL) {
            tev_ = ResTev(&copies.tevs[material]);
        } else {
            tev_ = ResTev(NULL);
        }
    } else {
        model_ = NULL;
        material_ = material;
        textures_ = ResTexObj(NULL);
        palettes_ = ResTlutObj(NULL);
        textureMatrices_ = ResTexSrt(NULL);
        channels_ = ResMatChan(NULL);
        generationMode_ = ResGenMode(NULL);
        misc_ = ResMatMisc(NULL);
        pixel_ = ResMatPix(NULL);
        colors_ = ResMatTevColor(NULL);
        indirectMatrices_ = ResMatIndMtxAndScale(NULL);
        coordinates_ = ResMatTexCoordGen(NULL);
        tev_ = ResTev(NULL);
    }
}

bool ScnMdl::CopiedVisAccess::IsVisible() const {
    if (model_ != NULL) {
        if (visibility_ != NULL) {
            return *visibility_ != 0;
        }
        return model_->GetResMdl().GetResNode(node_).IsVisible();
    }
    return false;
}

ScnMdl::CopiedVisAccess::CopiedVisAccess(ScnMdl* model, u32 node) {
    if (model != NULL && model->GetResMdl().GetResNode(node).IsValid()) {
        model_ = model;
        node_ = node;
        if (model->replacement_.visibilities != NULL) {
            visibility_ = &model->replacement_.visibilities[node];
        } else {
            visibility_ = NULL;
        }
    } else {
        model_ = NULL;
        node_ = node;
        visibility_ = NULL;
    }
}

ScnMdl* ScnMdl::Construct(MEMAllocator* allocator, u32* size, ResMdl model, u32 bufferOption, int viewCount) {
    if (!model.IsValid()) {
        return NULL;
    }
    if (viewCount == 0) {
        viewCount = 1;
    } else if (viewCount > VIEW_MAX) {
        viewCount = VIEW_MAX;
    }

    ScnMdl* object = NULL;
    u32 worldMatrixCount = model.GetResMdlInfo().GetNumPosNrmMtx();
    u32 viewMatrixCount = model.GetResMdlInfo().GetNumViewMtx();
    u32 materialCount = model.GetResMatNumEntries();
    u32 nodeCount = model.GetResNodeNumEntries();

    u32 objectSize = sizeof(ScnMdl);
    u32 worldSize = worldMatrixCount * sizeof(math::MTX34);
    u32 attributeSize = worldMatrixCount * sizeof(u32);
    u32 viewUnit = viewMatrixCount * sizeof(math::MTX34);
    u32 viewSize = viewCount * detail::Align32(viewUnit);
    u32 viewNormalUnit = viewMatrixCount * sizeof(math::MTX33);
    u32 viewNormalSize =
        model.GetResMdlInfo().ref().needsNormalMatrices ? viewCount * detail::Align32(viewNormalUnit) : 0;
    u32 viewTextureUnit = viewUnit;
    u32 viewTextureSize = model.ref().info.needsTextureMatrices ? viewCount * detail::Align32(viewTextureUnit) : 0;
    u32 dirtySize = materialCount * sizeof(u32);
    u32 textureSize = (bufferOption & BUFFER_RESTEXOBJ) ? materialCount * sizeof(ResTexObjData) : 0;
    u32 paletteSize = (bufferOption & BUFFER_RESTLUTOBJ) ? materialCount * sizeof(ResTlutObjData) : 0;
    u32 textureMatrixSize = (bufferOption & BUFFER_RESTEXSRT) ? materialCount * sizeof(ResTexSrtData) : 0;
    u32 channelSize = (bufferOption & BUFFER_RESMATCHAN) ? materialCount * sizeof(ResChanData) : 0;
    u32 generationModeSize = (bufferOption & BUFFER_RESGENMODE) ? materialCount * sizeof(ResGenModeData) : 0;
    u32 miscSize = (bufferOption & BUFFER_RESMATMISC) ? materialCount * sizeof(ResMatMiscData) : 0;
    u32 visibilitySize = (bufferOption & BUFFER_RESANMVIS) ? nodeCount * sizeof(u8) : 0;
    u32 pixelSize = (bufferOption & BUFFER_RESMATPIX) ? materialCount * sizeof(ResPixDL) : 0;
    u32 colorSize = (bufferOption & BUFFER_RESMATTEVCOLOR) ? materialCount * sizeof(ResTevColorDL) : 0;
    u32 indirectMatrixSize =
        (bufferOption & BUFFER_RESMATINDMTXSCALE) ? materialCount * sizeof(ResIndMtxAndScaleDL) : 0;
    u32 coordinateSize = (bufferOption & BUFFER_RESMATTEXCOORDGEN) ? materialCount * sizeof(ResTexCoordGenDL) : 0;
    u32 tevSize = (bufferOption & BUFFER_RESTEV) ? materialCount * sizeof(ResTevData) : 0;

    u32 positionTableSize = 0;
    u32 positionBufferSize = 0;
    if (bufferOption & BUFFER_RESVTXPOS) {
        u32 count = model.GetResVtxPosNumEntries();
        u32 shapeCount = model.GetResShpNumEntries();
        positionTableSize = count * sizeof(ResVtxPosData*);
        for (u32 i = 0; i < count; i++) {
            u32 j;
            ResVtxPos position = model.GetResVtxPos(i);
            for (j = 0; j < shapeCount; j++) {
                ResShp shape = model.GetResShp(j);
                if (position.ptr() == shape.GetResVtxPos().ptr()) {
                    break;
                }
            }
            if (j != shapeCount) {
                positionBufferSize += detail::Align32(position.GetSize());
            }
        }
    }

    u32 normalTableSize = 0;
    u32 normalBufferSize = 0;
    if (bufferOption & BUFFER_RESVTXNRM) {
        u32 count = model.GetResVtxNrmNumEntries();
        u32 shapeCount = model.GetResShpNumEntries();
        normalTableSize = count * sizeof(ResVtxNrmData*);
        for (u32 i = 0; i < count; i++) {
            u32 j;
            ResVtxNrm normal = model.GetResVtxNrm(i);
            for (j = 0; j < shapeCount; j++) {
                ResShp shape = model.GetResShp(j);
                if (normal.ptr() == shape.GetResVtxNrm().ptr()) {
                    break;
                }
            }
            if (j != shapeCount) {
                normalBufferSize += detail::Align32(normal.GetSize());
            }
        }
    }

    u32 vertexColorTableSize = 0;
    u32 vertexColorBufferSize = 0;
    if (bufferOption & BUFFER_RESVTXCLR) {
        u32 count = model.GetResVtxClrNumEntries();
        u32 shapeCount = model.GetResShpNumEntries();
        vertexColorTableSize = count * sizeof(ResVtxClrData*);
        for (u32 i = 0; i < count; i++) {
            u32 j;
            ResVtxClr vertexColor = model.GetResVtxClr(i);
            for (j = 0; j < shapeCount; j++) {
                ResShp shape = model.GetResShp(j);
                if (vertexColor.ptr() == shape.GetResVtxClr(0).ptr() ||
                    vertexColor.ptr() == shape.GetResVtxClr(1).ptr()) {
                    break;
                }
            }
            if (j != shapeCount) {
                vertexColorBufferSize += detail::Align32(vertexColor.GetSize());
            }
        }
    }

    u32 worldOffset = detail::Align32(objectSize);
    u32 attributeOffset = detail::Align32(worldOffset + worldSize);
    u32 viewOffset = detail::Align32(attributeOffset + attributeSize);
    u32 viewNormalOffset = detail::Align32(viewOffset + viewSize);
    u32 viewTextureOffset = detail::Align32(viewNormalOffset + viewNormalSize);
    u32 dirtyOffset = detail::GetAligned4(viewTextureOffset + viewTextureSize);
    u32 textureOffset = detail::Align32(dirtyOffset + dirtySize);
    u32 paletteOffset = detail::GetAligned4(textureOffset + textureSize);
    u32 textureMatrixOffset = detail::GetAligned4(paletteOffset + paletteSize);
    u32 channelOffset = detail::GetAligned4(textureMatrixOffset + textureMatrixSize);
    u32 generationModeOffset = detail::GetAligned4(channelOffset + channelSize);
    u32 miscOffset = detail::GetAligned4(generationModeOffset + generationModeSize);
    u32 visibilityOffset = detail::GetAligned4(miscOffset + miscSize);
    u32 pixelOffset = detail::Align32(visibilityOffset + visibilitySize);
    u32 colorOffset = detail::Align32(pixelOffset + pixelSize);
    u32 indirectMatrixOffset = detail::Align32(colorOffset + colorSize);
    u32 coordinateOffset = detail::Align32(indirectMatrixOffset + indirectMatrixSize);
    u32 tevOffset = detail::Align32(coordinateOffset + coordinateSize);
    u32 positionTableOffset = detail::Align32(tevOffset + tevSize);
    u32 normalTableOffset = positionTableOffset + positionTableSize;
    u32 vertexColorTableOffset = normalTableOffset + normalTableSize;
    u32 positionBufferOffset = detail::Align32(vertexColorTableOffset + vertexColorTableSize);
    u32 normalBufferOffset = detail::Align32(positionBufferOffset + positionBufferSize);
    u32 vertexColorBufferOffset = detail::Align32(normalBufferOffset + normalBufferSize);
    u32 total = detail::Align32(vertexColorBufferOffset + vertexColorBufferSize);
    if (size != NULL) {
        *size = total;
    }

    if (allocator != NULL) {
        u8* memory = reinterpret_cast<u8*>(Alloc(allocator, total));
        if (memory == NULL) {
            return NULL;
        }

        DrawResMdlReplacement copies;
        copies.flags = 0;
        if (!(bufferOption & BUFFER_RESTORE_VERTICES)) {
            copies.flags |= DrawResMdlReplacement::FLAG_NO_VERTICES;
        }
        copies.visibilities = visibilitySize != 0 ? reinterpret_cast<u8*>(memory + visibilityOffset) : NULL;
        copies.textures = textureSize != 0 ? reinterpret_cast<ResTexObjData*>(memory + textureOffset) : NULL;
        copies.palettes = paletteSize != 0 ? reinterpret_cast<ResTlutObjData*>(memory + paletteOffset) : NULL;
        copies.textureMatrices =
            textureMatrixSize != 0 ? reinterpret_cast<ResTexSrtData*>(memory + textureMatrixOffset) : NULL;
        copies.channels = channelSize != 0 ? reinterpret_cast<ResChanData*>(memory + channelOffset) : NULL;
        copies.generationModes =
            generationModeSize != 0 ? reinterpret_cast<ResGenModeData*>(memory + generationModeOffset) : NULL;
        copies.misc = miscSize != 0 ? reinterpret_cast<ResMatMiscData*>(memory + miscOffset) : NULL;
        copies.pixels = pixelSize != 0 ? reinterpret_cast<ResPixDL*>(memory + pixelOffset) : NULL;
        copies.colors = colorSize != 0 ? reinterpret_cast<ResTevColorDL*>(memory + colorOffset) : NULL;
        copies.indirectMatrices =
            indirectMatrixSize != 0 ? reinterpret_cast<ResIndMtxAndScaleDL*>(memory + indirectMatrixOffset) : NULL;
        copies.coordinates =
            coordinateSize != 0 ? reinterpret_cast<ResTexCoordGenDL*>(memory + coordinateOffset) : NULL;
        copies.tevs = tevSize != 0 ? reinterpret_cast<ResTevData*>(memory + tevOffset) : NULL;
        copies.positions =
            positionTableSize != 0 ? reinterpret_cast<ResVtxPosData**>(memory + positionTableOffset) : NULL;
        copies.normals = normalTableSize != 0 ? reinterpret_cast<ResVtxNrmData**>(memory + normalTableOffset) : NULL;
        copies.vertexColors =
            vertexColorTableSize != 0 ? reinterpret_cast<ResVtxClrData**>(memory + vertexColorTableOffset) : NULL;

        if (copies.positions != NULL) {
            u32 count = model.GetResVtxPosNumEntries();
            u32 shapeCount = model.GetResShpNumEntries();
            u32 offset = positionBufferOffset;
            for (u32 i = 0; i < count; i++) {
                u32 j;
                ResVtxPos position = model.GetResVtxPos(i);
                for (j = 0; j < shapeCount; j++) {
                    ResShp shape = model.GetResShp(j);
                    if (position.ptr() == shape.GetResVtxPos().ptr()) {
                        break;
                    }
                }
                if (j != shapeCount) {
                    copies.positions[i] = reinterpret_cast<ResVtxPosData*>(memory + offset);
                    offset += detail::Align32(position.GetSize());
                    position.CopyTo(copies.positions[i]);
                } else {
                    copies.positions[i] = position.ptr();
                }
            }
        }

        if (copies.normals != NULL) {
            u32 count = model.GetResVtxNrmNumEntries();
            u32 shapeCount = model.GetResShpNumEntries();
            u32 offset = normalBufferOffset;
            for (u32 i = 0; i < count; i++) {
                u32 j;
                ResVtxNrm normal = model.GetResVtxNrm(i);
                for (j = 0; j < shapeCount; j++) {
                    ResShp shape = model.GetResShp(j);
                    if (normal.ptr() == shape.GetResVtxNrm().ptr()) {
                        break;
                    }
                }
                if (j != shapeCount) {
                    copies.normals[i] = reinterpret_cast<ResVtxNrmData*>(memory + offset);
                    offset += detail::Align32(normal.GetSize());
                    normal.CopyTo(copies.normals[i]);
                } else {
                    copies.normals[i] = normal.ptr();
                }
            }
        }

        if (copies.vertexColors != NULL) {
            u32 count = model.GetResVtxClrNumEntries();
            u32 shapeCount = model.GetResShpNumEntries();
            u32 offset = vertexColorBufferOffset;
            for (u32 i = 0; i < count; i++) {
                u32 j;
                ResVtxClr vertexColor = model.GetResVtxClr(i);
                for (j = 0; j < shapeCount; j++) {
                    ResShp shape = model.GetResShp(j);
                    if (vertexColor.ptr() == shape.GetResVtxClr(0).ptr() ||
                        vertexColor.ptr() == shape.GetResVtxClr(1).ptr()) {
                        break;
                    }
                }
                if (j != shapeCount) {
                    copies.vertexColors[i] = reinterpret_cast<ResVtxClrData*>(memory + offset);
                    offset += detail::Align32(vertexColor.GetSize());
                    vertexColor.CopyTo(copies.vertexColors[i]);
                } else {
                    copies.vertexColors[i] = vertexColor.ptr();
                }
            }
        }

        u32 flags = 0;
        if (bufferOption & BUFFER_RESTORE_VERTICES) {
            flags |= FLAG_RESTORE_VERTICES;
        }
        object = new (memory)
            ScnMdl(allocator, model, reinterpret_cast<math::MTX34*>(memory + worldOffset),
                   reinterpret_cast<u32*>(memory + attributeOffset),
                   reinterpret_cast<math::MTX34*>(memory + viewOffset),
                   viewNormalSize != 0 ? reinterpret_cast<math::MTX33*>(memory + viewNormalOffset) : NULL,
                   viewTextureSize != 0 ? reinterpret_cast<math::MTX34*>(memory + viewTextureOffset) : NULL, viewCount,
                   viewMatrixCount, &copies, reinterpret_cast<u32*>(memory + dirtyOffset), flags);
        object->InitBuffer();
    }
    return object;
}

void ScnMdl::CalcWorldTask(u32 param, const math::MTX34* parent) {
    CalcPosture(param, parent);
    if (IsVisBufferRefreshNeeded() && IsVisBufferDirty()) {
        CleanVisBuffer();
    }
    if (GetAnmObjVis() != NULL) {
        if (replacement_.visibilities != NULL) {
            ApplyVisAnmResult(replacement_.visibilities, GetResMdl(), GetAnmObjVis());
            VisBufferDirty();
        } else {
            ApplyVisAnmResult(GetResMdl(), GetAnmObjVis());
        }
    }
    CheckCallback_CALC_WORLD(CALLBACK_TIMING_C, param, const_cast<math::MTX34*>(parent));
}

void ScnMdl::CalcMatTask(u32 param, void* info) {
    CheckCallback_CALC_MAT(CALLBACK_TIMING_A, param, info);

    ResMdl model = GetResMdl();
    u32 count = model.GetResMatNumEntries();
    for (u32 i = 0; i < count; i++) {
        ResMat material = model.GetResMat(i);
        if (IsMatBufferDirty(i, BUFFER_RESTEXOBJ)) {
            CleanMatBuffer(i, BUFFER_RESTEXOBJ);
        }
        if (IsMatBufferDirty(i, BUFFER_RESTLUTOBJ)) {
            CleanMatBuffer(i, BUFFER_RESTLUTOBJ);
        }
        if (IsMatBufferDirty(i, BUFFER_RESMATINDMTXSCALE)) {
            CleanMatBuffer(i, BUFFER_RESMATINDMTXSCALE);
        }
        if (IsMatBufferDirty(i, BUFFER_RESTEXSRT)) {
            CleanMatBuffer(i, BUFFER_RESTEXSRT);
        }
        if (IsMatBufferDirty(i, BUFFER_RESMATCHAN)) {
            CleanMatBuffer(i, BUFFER_RESMATCHAN);
        }
        if (IsMatBufferDirty(i, BUFFER_RESMATTEVCOLOR)) {
            CleanMatBuffer(i, BUFFER_RESMATTEVCOLOR);
        }
        if (IsMatBufferDirty(i, BUFFER_RESGENMODE)) {
            CleanMatBuffer(i, BUFFER_RESGENMODE);
        }
        if (IsMatBufferDirty(i, BUFFER_RESMATMISC)) {
            CleanMatBuffer(i, BUFFER_RESMATMISC);
        }
        if (IsMatBufferDirty(i, BUFFER_RESMATPIX)) {
            CleanMatBuffer(i, BUFFER_RESMATPIX);
        }
        if (IsMatBufferDirty(i, BUFFER_RESMATTEXCOORDGEN)) {
            CleanMatBuffer(i, BUFFER_RESMATTEXCOORDGEN);
        }
        if (IsMatBufferDirty(i, BUFFER_RESTEV)) {
            CleanMatBuffer(i, BUFFER_RESTEV);
        }

        if (GetAnmObjTexPat() != NULL && GetAnmObjTexPat()->TestExistence(i)) {
            TexPatAnmResult buffer;
            const TexPatAnmResult* result = GetAnmObjTexPat()->GetResult(&buffer, i);
            ResTexObj textures =
                replacement_.textures != NULL ? ResTexObj(&replacement_.textures[i]) : material.GetResTexObj();
            ResTlutObj palettes =
                replacement_.palettes != NULL ? ResTlutObj(&replacement_.palettes[i]) : material.GetResTlutObj();
            ApplyTexPatAnmResult(textures, palettes, result);
            textures.EndEdit();
            palettes.EndEdit();
            MatBufferDirty(i, BUFFER_RESTEXOBJ | BUFFER_RESTLUTOBJ);
        }
        if (GetAnmObjTexSrt() != NULL && GetAnmObjTexSrt()->TestExistence(i)) {
            TexSrtAnmResult buffer;
            const TexSrtAnmResult* result = GetAnmObjTexSrt()->GetResult(&buffer, i);
            ResTexSrt matrices =
                replacement_.textureMatrices != NULL
                    ? ResTexSrt(&replacement_.textureMatrices[i])
                    : material.GetResTexSrt();
            ResMatIndMtxAndScale indirectMatrices =
                replacement_.indirectMatrices != NULL
                    ? ResMatIndMtxAndScale(&replacement_.indirectMatrices[i])
                    : material.GetResMatIndMtxAndScale();
            ApplyTexSrtAnmResult(matrices, indirectMatrices, result);
            indirectMatrices.EndEdit();
            matrices.EndEdit();
            MatBufferDirty(i, BUFFER_RESTEXSRT | BUFFER_RESMATINDMTXSCALE);
        }
        if (GetAnmObjMatClr() != NULL && GetAnmObjMatClr()->TestExistence(i)) {
            ClrAnmResult buffer;
            ResMatTevColor colors =
                replacement_.colors != NULL ? ResMatTevColor(&replacement_.colors[i]) : material.GetResMatTevColor();
            ResMatChan channels =
                replacement_.channels != NULL ? ResMatChan(&replacement_.channels[i]) : material.GetResMatChan();
            const ClrAnmResult* result = GetAnmObjMatClr()->GetResult(&buffer, i);
            ApplyClrAnmResult(channels, colors, result);
            channels.EndEdit();
            colors.EndEdit();
            MatBufferDirty(i, BUFFER_RESMATTEVCOLOR | BUFFER_RESMATCHAN);
        }
    }

    CheckCallback_CALC_MAT(CALLBACK_TIMING_C, param, info);
}

void ScnMdl::DrawOpaTask(u32 param, void* info) {
    CheckCallback_DRAW_OPA(CALLBACK_TIMING_A, param, info);
    u32 mode = info != NULL ? *static_cast<u32*>(info) : GetDrawMode();
    DrawResMdlDirectly(GetResMdl(), GetViewPosMtxArray(), GetViewNrmMtxArray(), GetViewTexMtxArray(),
                       GetByteCodeDrawOpa(), NULL, &replacement_, mode);
    CheckCallback_DRAW_OPA(CALLBACK_TIMING_C, param, info);
}

void ScnMdl::DrawXluTask(u32 param, void* info) {
    CheckCallback_DRAW_XLU(CALLBACK_TIMING_A, param, info);
    u32 mode = info != NULL ? *static_cast<u32*>(info) : GetDrawMode();
    DrawResMdlDirectly(GetResMdl(), GetViewPosMtxArray(), GetViewNrmMtxArray(), GetViewTexMtxArray(),
                       NULL, GetByteCodeDrawXlu(), &replacement_, mode);
    CheckCallback_DRAW_XLU(CALLBACK_TIMING_C, param, info);
}

void ScnMdl::CalcVtxTask(u32 param, void* info) {
    if (GetAnmObjShp() == NULL) {
        return;
    }
    CalcVtx(GetResMdl(), GetAnmObjShp(), replacement_.positions, replacement_.normals, replacement_.vertexColors);
}

void ScnMdl::G3dProc(u32 task, u32 param, void* info) {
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
        if (shapeAnimation_ != NULL) {
            shapeAnimation_->UpdateFrame();
        }
        break;
    case G3DPROC_CHILD_DETACHED:
        RemoveAnmObj(static_cast<AnmObj*>(info));
        break;
    case G3DPROC_CALC_VTX:
        CalcVtxTask(param, info);
        break;
    default:
        DefG3dProcScnLeaf(task, param, info);
        break;
    }
}

bool ScnMdl::SetScnObjOption(u32 option, u32 value) {
    switch (option) {
    case OPTION_REFRESH_VISIBILITY:
        if (value) {
            visibilityFlags_ &= ~VISIBILITY_NO_REFRESH;
        } else {
            visibilityFlags_ |= VISIBILITY_NO_REFRESH;
        }
        break;
    default:
        return ScnMdlSimple::SetScnObjOption(option, value);
    }
    return true;
}

bool ScnMdl::GetScnObjOption(u32 option, u32* value) const {
    if (value == NULL) {
        return false;
    }
    switch (option) {
    case OPTION_REFRESH_VISIBILITY:
        *value = !(visibilityFlags_ & VISIBILITY_NO_REFRESH);
        break;
    default:
        return ScnMdlSimple::GetScnObjOption(option, value);
    }
    return true;
}

void ScnMdl::InitBuffer() {
    ResMdl model = GetResMdl();
    u32 materialCount = model.GetResMatNumEntries();
    u32 nodeCount = model.GetResNodeNumEntries();
    u32 i;
    if (replacement_.visibilities != NULL) {
        for (i = 0; i < nodeCount; i++) {
            if (model.GetResNode(i).IsVisible()) {
                replacement_.visibilities[i] = true;
            } else {
                replacement_.visibilities[i] = false;
            }
        }
    }
    for (i = 0; i < materialCount; i++) {
        ResMat material = model.GetResMat(i);
        dirtyMaterials_[i] = 0;
        if (replacement_.textures != NULL) {
            material.GetResTexObj().CopyTo(&replacement_.textures[i]).EndEdit();
        }
        if (replacement_.palettes != NULL) {
            material.GetResTlutObj().CopyTo(&replacement_.palettes[i]).EndEdit();
        }
        if (replacement_.textureMatrices != NULL) {
            material.GetResTexSrt().CopyTo(&replacement_.textureMatrices[i]).EndEdit();
        }
        if (replacement_.channels != NULL) {
            material.GetResMatChan().CopyTo(&replacement_.channels[i]).EndEdit();
        }
        if (replacement_.generationModes != NULL) {
            material.GetResGenMode().CopyTo(&replacement_.generationModes[i]).EndEdit();
        }
        if (replacement_.misc != NULL) {
            material.GetResMatMisc().CopyTo(&replacement_.misc[i]).EndEdit();
        }
        if (replacement_.pixels != NULL) {
            material.GetResMatPix().CopyTo(&replacement_.pixels[i]).EndEdit();
        }
        if (replacement_.colors != NULL) {
            material.GetResMatTevColor().CopyTo(&replacement_.colors[i]).EndEdit();
        }
        if (replacement_.indirectMatrices != NULL) {
            material.GetResMatIndMtxAndScale().CopyTo(&replacement_.indirectMatrices[i]).EndEdit();
        }
        if (replacement_.coordinates != NULL) {
            material.GetResMatTexCoordGen().CopyTo(&replacement_.coordinates[i]).EndEdit();
        }
        if (replacement_.tevs != NULL) {
            material.GetResTev().CopyTo(&replacement_.tevs[i]).EndEdit();
        }
    }
}

void ScnMdl::CleanMatBuffer(u32 material, u32 options) {
    ResMat resource = GetResMdl().GetResMat(material);
    if ((options & BUFFER_RESTEXOBJ) && replacement_.textures != NULL) {
        resource.GetResTexObj().CopyTo(&replacement_.textures[material]).EndEdit();
    }
    if ((options & BUFFER_RESTLUTOBJ) && replacement_.palettes != NULL) {
        resource.GetResTlutObj().CopyTo(&replacement_.palettes[material]).EndEdit();
    }
    if ((options & BUFFER_RESTEXSRT) && replacement_.textureMatrices != NULL) {
        resource.GetResTexSrt().CopyTo(&replacement_.textureMatrices[material]).EndEdit();
    }
    if ((options & BUFFER_RESMATCHAN) && replacement_.channels != NULL) {
        resource.GetResMatChan().CopyTo(&replacement_.channels[material]).EndEdit();
    }
    if ((options & BUFFER_RESGENMODE) && replacement_.generationModes != NULL) {
        resource.GetResGenMode().CopyTo(&replacement_.generationModes[material]).EndEdit();
    }
    if ((options & BUFFER_RESMATMISC) && replacement_.misc != NULL) {
        resource.GetResMatMisc().CopyTo(&replacement_.misc[material]).EndEdit();
    }
    if ((options & BUFFER_RESMATPIX) && replacement_.pixels != NULL) {
        resource.GetResMatPix().CopyTo(&replacement_.pixels[material]).EndEdit();
    }
    if ((options & BUFFER_RESMATTEVCOLOR) && replacement_.colors != NULL) {
        resource.GetResMatTevColor().CopyTo(&replacement_.colors[material]).EndEdit();
    }
    if ((options & BUFFER_RESMATINDMTXSCALE) && replacement_.indirectMatrices != NULL) {
        resource.GetResMatIndMtxAndScale().CopyTo(&replacement_.indirectMatrices[material]).EndEdit();
    }
    if ((options & BUFFER_RESMATTEXCOORDGEN) && replacement_.coordinates != NULL) {
        resource.GetResMatTexCoordGen().CopyTo(&replacement_.coordinates[material]).EndEdit();
    }
    if ((options & BUFFER_RESTEV) && replacement_.tevs != NULL) {
        resource.GetResTev().CopyTo(&replacement_.tevs[material]).EndEdit();
    }
    dirtyMaterials_[material] = dirtyMaterials_[material] & ~options;
}

void ScnMdl::CleanVisBuffer() {
    ResMdl model = GetResMdl();
    u32 nodeCount = model.GetResNodeNumEntries();
    if (replacement_.visibilities != NULL) {
        for (u32 i = 0; i < nodeCount; i++) {
            if (model.GetResNode(i).IsVisible()) {
                replacement_.visibilities[i] = true;
            } else {
                replacement_.visibilities[i] = false;
            }
        }
    }
    visibilityFlags_ &= ~VISIBILITY_DIRTY;
}

bool ScnMdl::SetAnmObj(AnmObj* animation, AnmObjType type) {
    if (animation != NULL && animation->GetParent() == NULL) {
        if (type == ANMOBJTYPE_SHP || type == ANMOBJTYPE_NOT_SPECIFIED) {
            AnmObjShp* shape = DynamicCast<AnmObjShp>(animation);
            if (shape != NULL) {
                if (!shape->IsBound()) {
                    return false;
                }
                if (shapeAnimation_ != NULL) {
                    RemoveAnmObj(shapeAnimation_);
                }
                shapeAnimation_ = shape;
                shape->G3dProc(G3DPROC_ATTACH_PARENT, 0, this);
                replacement_.flags &= ~DrawResMdlReplacement::FLAG_NO_VERTICES;
                return true;
            } else {
                if (type == ANMOBJTYPE_NOT_SPECIFIED) {
                    return ScnMdlSimple::SetAnmObj(animation, type);
                }
                return false;
            }
        } else {
            return ScnMdlSimple::SetAnmObj(animation, type);
        }
    }
    return false;
}

bool ScnMdl::RemoveAnmObj(AnmObj* animation) {
    if (animation == NULL) {
        return false;
    }
    if (animation == shapeAnimation_) {
        shapeAnimation_->G3dProc(G3DPROC_DETACH_PARENT, 0, this);
        shapeAnimation_ = NULL;
        if (!(bufferFlags_ & FLAG_RESTORE_VERTICES)) {
            replacement_.flags |= DrawResMdlReplacement::FLAG_NO_VERTICES;
            return true;
        }
        if (replacement_.positions != NULL) {
            u32 count = GetResMdl().GetResVtxPosNumEntries();
            for (u32 i = 0; i < count; i++) {
                ResVtxPos position = GetResMdl().GetResVtxPos(i);
                if (position.ptr() != replacement_.positions[i]) {
                    position.CopyTo(replacement_.positions[i]);
                }
            }
        }
        if (replacement_.normals != NULL) {
            u32 count = GetResMdl().GetResVtxNrmNumEntries();
            for (u32 i = 0; i < count; i++) {
                ResVtxNrm normal = GetResMdl().GetResVtxNrm(i);
                if (normal.ptr() != replacement_.normals[i]) {
                    normal.CopyTo(replacement_.normals[i]);
                }
            }
        }
        if (replacement_.vertexColors != NULL) {
            u32 count = GetResMdl().GetResVtxClrNumEntries();
            for (u32 i = 0; i < count; i++) {
                ResVtxClr vertexColor = GetResMdl().GetResVtxClr(i);
                if (vertexColor.ptr() != replacement_.vertexColors[i]) {
                    vertexColor.CopyTo(replacement_.vertexColors[i]);
                }
            }
        }
        return true;
    }
    return ScnMdlSimple::RemoveAnmObj(animation);
}

AnmObj* ScnMdl::RemoveAnmObj(AnmObjType type) {
    if (type == ANMOBJTYPE_SHP) {
        AnmObj* animation = shapeAnimation_;
        RemoveAnmObj(shapeAnimation_);
        return animation;
    }
    return ScnMdlSimple::RemoveAnmObj(type);
}

AnmObj* ScnMdl::GetAnmObj(AnmObjType type) {
    if (type == ANMOBJTYPE_SHP) {
        return shapeAnimation_;
    }
    return ScnMdlSimple::GetAnmObj(type);
}

const AnmObj* ScnMdl::GetAnmObj(AnmObjType type) const {
    if (type == ANMOBJTYPE_SHP) {
        return shapeAnimation_;
    }
    return ScnMdlSimple::GetAnmObj(type);
}

ScnMdl::ScnMdl(MEMAllocator* allocator, ResMdl model, math::MTX34* worldMatrices, u32* worldMatrixAttributes,
               math::MTX34* viewMatrices, math::MTX33* viewNormalMatrices, math::MTX34* viewTextureMatrices,
               int viewCount, int viewMatrixCount, DrawResMdlReplacement* replacement, u32* dirtyMaterials,
               u32 bufferFlags)
    : ScnMdlSimple(allocator, model, worldMatrices, worldMatrixAttributes, viewMatrices, viewNormalMatrices,
                   viewTextureMatrices, viewCount, viewMatrixCount),
      shapeAnimation_(NULL), visibilityFlags_(0), dirtyMaterials_(dirtyMaterials), replacement_(*replacement),
      bufferFlags_(bufferFlags) {}

ScnMdl::~ScnMdl() {
    if (shapeAnimation_ != NULL) {
        RemoveAnmObj(shapeAnimation_);
    }
}

} // namespace g3d
} // namespace nw4r
