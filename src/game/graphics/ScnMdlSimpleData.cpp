#include "game/graphics/ScnMdlSimpleData.h"

#include "game/core/Memory.h"
#include <algorithm>

using nw4r::g3d::ResFile;
using nw4r::g3d::ResMdl;
using nw4r::g3d::ScnMdl;
using nw4r::g3d::ScnMdlSimple;
using nw4r::g3d::ScnObj;

static int sMinViewCount = 1;

void DestroyG3dObj(nw4r::g3d::G3dObj* object) {
    object->Destroy();
}

bool ScnMdlSimpleData::Load(const char* path, const char* extraPath, u32* bufferOptions, bool background) {
    u32 options = 0;
    const char* paths[] = {path, extraPath, NULL};
    LoadParams params = {NULL, false, false, 0, 1, NULL};
    params.paths = paths;
    params.isSimple = bufferOptions == NULL;
    if (bufferOptions != NULL) {
        options = *bufferOptions;
    }
    params.bufferOptions = options;
    return Load(params, bufferOptions, background);
}

bool ScnMdlSimpleData::Load(const LoadParams& params, u32* bufferOptions, bool background) {
    u32 count = 0;
    while (params.paths[count] != NULL) {
        count++;
    }

    std::vector<std::tr1::shared_ptr<CFileData> > files;
    files.resize(count);
    u32 modelIndex = count;
    ResMdl model(NULL);
    for (u32 i = 0; i < count; i++) {
        std::tr1::shared_ptr<CFileData> file;
        file = LoadResourceFile(params.paths[i], 0, background);
        if (!file || !file->IsLoaded()) {
            return false;
        }
        files[i] = file;

        if (modelIndex >= count) {
            ResFile resource(file->GetData());
            if (params.modelName != NULL) {
                model = resource.GetResMdl(params.modelName);
                if (model.IsValid()) {
                    modelIndex = i;
                }
            } else if (resource.HasResMdl()) {
                modelIndex = i;
            }
        }
    }
    if (modelIndex >= count) {
        return false;
    }

    ResFile modelFile(files[modelIndex]->GetData());
    if (!modelFile.Bind()) {
        for (u32 i = 0; i < count; i++) {
            if (i != modelIndex) {
                ResFile other(files[i]->GetData());
                if (modelFile.Bind(other)) {
                    goto bound;
                }
            }
        }
        return false;
    }

bound:
    if (!model.IsValid()) {
        model = modelFile.GetResMdl(0);
    }

    // Copy what the animations of the files change
    u32 options = 0;
    if (!params.isSimple) {
        options = params.bufferOptions;
        if (!params.hasExactOptions) {
            for (u32 i = 0; i < count; i++) {
                ResFile resource(files[i]->GetData());
                if (resource.HasResAnmVis()) {
                    options |= ScnMdl::BUFFER_RESANMVIS;
                }
                if (resource.HasResAnmClr()) {
                    options |= ScnMdl::BUFFER_RESMATCHAN | ScnMdl::BUFFER_RESMATTEVCOLOR;
                }
                if (resource.HasResAnmTexPat()) {
                    options |= ScnMdl::BUFFER_RESTEXOBJ | ScnMdl::BUFFER_RESTLUTOBJ;
                }
                if (resource.HasResAnmTexSrt()) {
                    options |= ScnMdl::BUFFER_RESTEXSRT | ScnMdl::BUFFER_RESMATINDMTXSCALE;
                }
                if (resource.HasResAnmShp()) {
                    options |= ScnMdl::BUFFER_RESVTXPOS | ScnMdl::BUFFER_RESVTXNRM | ScnMdl::BUFFER_RESVTXCLR;
                }
            }
        }
    }

    std::tr1::shared_ptr<ScnMdlSimple> object;
    int viewCount = std::max(params.viewCount, sMinViewCount);
    if (options == 0) {
        object.reset(ScnMdlSimple::Construct(GetGameAllocator(), NULL, model, viewCount), DestroyG3dObj);
    } else {
        object.reset(ScnMdl::Construct(GetGameAllocator(), NULL, model, options, viewCount), DestroyG3dObj);
    }
    model_ = object;
    files_.swap(files);
    if (bufferOptions != NULL) {
        *bufferOptions = options;
    }
    return true;
}

void SetScnObjEnabled(ScnObj* object, bool enabled) {
    object->SetScnObjOption(ScnObj::OPTION_DISABLE_GATHER_SCNOBJ, !enabled);
    object->SetScnObjOption(ScnObj::OPTION_DISABLE_CALC_WORLD, !enabled);
    object->SetScnObjOption(ScnObj::OPTION_DISABLE_CALC_MAT, !enabled);
    object->SetScnObjOption(ScnObj::OPTION_DISABLE_CALC_VTX, !enabled);
    object->SetScnObjOption(ScnObj::OPTION_DISABLE_CALC_VIEW, !enabled);
    object->SetScnObjOption(ScnObj::OPTION_DISABLE_DRAW_OPA, !enabled);
    object->SetScnObjOption(ScnObj::OPTION_DISABLE_DRAW_XLU, !enabled);
    object->SetScnObjOption(ScnObj::OPTION_DISABLE_UPDATEFRAME, !enabled);
}
