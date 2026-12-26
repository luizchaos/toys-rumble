#include "game/world/CItem.h"

#include "game/core/CFiber.h"
#include "game/core/MainLoop.h"
#include "game/graphics/CModel.h"
#include "game/io/l10n_files.h"
#include "game/script/CPpuEngine.h"

CItem::CItem(u32 type) : BModelObj(type | TYPE), itemFlags_(0) {}

CItem::~CItem() {}

void CItem::Load(bool background) {}

bool CItem::LoadScript(const char* name, int mode, const std::tr1::shared_ptr<CPpuEnv>& environment) {
    engine_.reset(new CPpuEngine);
    return engine_->Load(this, name, mode, environment);
}

void CItem::LoadModel(const char* name, bool background) {
    std::tr1::shared_ptr<CModel> model(new CModel);
    std::string path("item.arc/");
    path.replace(path.size(), 0, name);
    void* paths;
    std::tr1::shared_ptr<FileList> files =
        LoadLocalizedFiles(reinterpret_cast<const char* const**>(&paths), path.c_str(), 0, background, NULL);
    CModel::LoadParams params = {static_cast<const char**>(paths), false, 128, 2, NULL};
    if (!model->Load(params, background)) {
        CFiber::TerminateCurrent(CFiber::TERMINATE_YIELD);
        return;
    }
    ChangeModel(model, 2);
    gIgnoreLateFrame = true;
}

void CItem::Calc() {
    BModelObj::Calc();
    if (engine_) {
        engine_->Calc();
    }
}

void CItem::OnLeaveWorld(BWorld* world) {
    BModelObj::OnLeaveWorld(world);
    if (engine_) {
        engine_->Reset();
    }
}
