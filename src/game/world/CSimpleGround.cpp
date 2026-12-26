#include "game/world/CSimpleGround.h"

#include "game/core/CFiber.h"
#include "game/core/MainLoop.h"
#include "game/graphics/CModel.h"
#include "game/io/l10n_files.h"
#include "game/script/CPpuEngine.h"

CSimpleGround::CSimpleGround(u32 type) : BModelObj(type | TYPE), unkF8(0) {}

CSimpleGround::~CSimpleGround() {}

void CSimpleGround::Load(bool background) {}

void CSimpleGround::LoadScript(const char* name, int mode, const std::tr1::shared_ptr<CPpuEnv>& environment) {
    engine_.reset(new CPpuEngine);
    engine_->Load(this, name, mode, environment);
}

void CSimpleGround::LoadModel(const char* name, bool background) {
    std::tr1::shared_ptr<CModel> model(new CModel);
    void* paths;
    std::tr1::shared_ptr<FileList> files =
        LoadLocalizedFiles(reinterpret_cast<const char* const**>(&paths), name, 0, background, NULL);

    CModel::LoadParams params = {NULL, false, 0xD15, 1, NULL};
    params.paths = static_cast<const char**>(paths);
    if (!model->Load(params, background)) {
        CFiber::TerminateCurrent(CFiber::TERMINATE_YIELD);
        return;
    }

    model->GetSceneObject()->SetPriorityDrawXlu(1); // After the other objects
    ChangeModel(model, 1);
    gIgnoreLateFrame = true;
}

void CSimpleGround::Calc() {
    BModelObj::Calc();
    if (engine_) {
        engine_->Calc();
    }
}

void CSimpleGround::OnLeaveWorld(BWorld* world) {
    BModelObj::OnLeaveWorld(world);
    if (engine_) {
        engine_->Reset();
    }
}
