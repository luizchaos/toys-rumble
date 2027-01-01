#include "nw4r/g3d_draw.h"

namespace nw4r {
namespace g3d {

void CalcMaterialDirectly(ResMdl model, AnmObjTexPat* patterns, AnmObjTexSrt* transforms, AnmObjMatClr* colors) {
    u32 i;
    u32 materialCount = model.GetResMatNumEntries();
    for (i = 0; i < materialCount; i++) {
        ResMat material = model.GetResMat(i);
        if (patterns != NULL && patterns->TestExistence(i)) {
            TexPatAnmResult buffer;
            const TexPatAnmResult* result;
            result = patterns->GetResult(&buffer, i);
            ApplyTexPatAnmResult(material.GetResTexObj(), material.GetResTlutObj(), result);
            material.GetResTexObj().EndEdit();
            material.GetResTlutObj().EndEdit();
        }
        if (transforms != NULL && transforms->TestExistence(i)) {
            TexSrtAnmResult buffer;
            const TexSrtAnmResult* result;
            ResTexSrt matrices = material.GetResTexSrt();
            ResMatIndMtxAndScale indirectMatrices = material.GetResMatIndMtxAndScale();
            result = transforms->GetResult(&buffer, i);
            ApplyTexSrtAnmResult(matrices, indirectMatrices, result);
            indirectMatrices.EndEdit();
            matrices.EndEdit();
        }
        if (colors != NULL && colors->TestExistence(i)) {
            ClrAnmResult buffer;
            const ClrAnmResult* result;
            ResMatTevColor stages = material.GetResMatTevColor();
            ResMatChan channels = material.GetResMatChan();
            result = colors->GetResult(&buffer, i);
            ApplyClrAnmResult(channels, stages, result);
            channels.EndEdit();
            stages.EndEdit();
        }
    }
}

} // namespace g3d
} // namespace nw4r
