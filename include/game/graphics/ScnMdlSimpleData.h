#ifndef GAME_GRAPHICS_SCNMDLSIMPLEDATA_H
#define GAME_GRAPHICS_SCNMDLSIMPLEDATA_H

#include "game/io/CFileData.h"
#include "nw4r/g3d.h"
#include <memory>
#include <vector>

// A model and the files that it uses. The files must exist while the model does.
class ScnMdlSimpleData {
public:
    typedef std::vector<std::tr1::shared_ptr<CFileData> > FileVector;

    struct LoadParams {
        // Ends with NULL. The model comes from the first file that has it. The other files can have its textures.
        const char** paths;
        bool isSimple;         // The model never changes
        bool hasExactOptions;  // Uses only `bufferOptions`, without looking for animations in the files
        u32 bufferOptions;     // nw4r::g3d::ScnMdl::BufferOption
        int viewCount;         // How many cameras draw the model
        const char* modelName; // NULL for the first model
    };

    // `extraPath` can be NULL. When `bufferOptions` is NULL, the model never changes. Otherwise it has the parts of the
    // model to copy, and receives the ones that were copied. Returns false when a file or the model is missing.
    bool Load(const char* path, const char* extraPath, u32* bufferOptions, bool background);
    bool Load(const LoadParams& params, u32* bufferOptions, bool background);
    void Unload(); // CModel.cpp has it

    nw4r::g3d::ScnMdlSimple* GetModel() { return model_.get(); }
    nw4r::g3d::ScnMdlSimple* GetModel() const { return model_.get(); }
    bool IsLoaded() const { return model_; }
    FileVector& GetFiles() { return files_; }
    const FileVector& GetFiles() const { return files_; }

private:
    void Release();

    std::tr1::shared_ptr<nw4r::g3d::ScnMdlSimple> model_;
    FileVector files_;
};

// To delete objects of the library with a shared_ptr
void DestroyG3dObj(nw4r::g3d::G3dObj* object);

// Turns on or off everything that the library does with an object
void SetScnObjEnabled(nw4r::g3d::ScnObj* object, bool enabled);

#endif
