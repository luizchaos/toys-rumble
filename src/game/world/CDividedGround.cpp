#include "game/world/CDividedGround.h"

#include <map>
#include <stdio.h>
#include <string.h>
#include <string>

#include "game/core/CFiber.h"
#include "game/core/MainLoop.h"
#include "game/core/Memory.h"
#include "game/core/Random.h"
#include "game/graphics/CModel.h"
#include "game/graphics/ScnMdlSimpleData.h"
#include "game/io/CFileData.h"
#include "game/io/l10n_files.h"
#include "game/script/CPpuEngine.h"
#include "game/text/Format.h"
#include "game/world/BWorld.h"
#include "game/world/CBSPTree.h"
#include "game/world/StageDesc.h"
#include "nw4r/g3d.h"

using nw4r::g3d::ResFile;
using nw4r::g3d::ScnGroupEx;
using nw4r::math::MTX34;

static inline const void* FromOffset(const nw4r::g3d::ResAnmChrNodeData* node, s32 offset) {
    return reinterpret_cast<const void*>(offset + reinterpret_cast<s32>(node));
}

CDividedGround::CDividedGround(u32 type) : BModelObj(type | TYPE) {}

CDividedGround::~CDividedGround() {}

// Tries the script of the map, then the one of the area, and then the one of all the ranks
bool CDividedGround::LoadScript(int mode, const std::tr1::shared_ptr<CPpuEnv>& environment, const char* prefix) {
    engine_.reset(new CPpuEngine);
    prefix = prefix ? prefix : "";
    int map = map_;
    std::string name;
    name = FormatString("%s%s_%s%02d.pkc", prefix, gStageAreas[stage_->index.stage].name,
                        gStageRanks[stage_->index.area].name, map);
    std::tr1::shared_ptr<CFileData> file = CPpuEngine::LoadScriptFile(name.c_str(), mode);
    if (file) {
        return engine_->Load(this, name.c_str(), mode, environment);
    }
    name = FormatString("%s%s.pkc", prefix, gStageAreas[stage_->index.stage].name);
    file = CPpuEngine::LoadScriptFile(name.c_str(), mode);
    if (file) {
        return engine_->Load(this, name.c_str(), mode, environment);
    }
    name = FormatString("%s%s_%02d.pkc", prefix, gStageAreas[stage_->index.stage].name, map);
    return engine_->Load(this, name.c_str(), mode, environment);
}

bool CDividedGround::Load(const StageDesc* stage, int map, bool background) {
    LoadFiles(stage, map, background);
    LoadAttributes(stage, map, NULL, background);

    std::string rank(gStageRanks[stage->index.area].name);
    std::string number = FormatString("%02d", map);
    std::tr1::shared_ptr<CModel> model(new CModel);
    std::string name = "ground_" + rank + number;
    FileList::iterator it = files_.begin();
    for (; it != files_.end(); ++it) {
        ResFile file((*it)->GetData());
        nw4r::g3d::ResMdl resource = file.GetResMdl(name.c_str());
        if (resource.IsValid()) {
            goto found;
        }
    }
    name = "ground_" + number;

found:
    CModel::LoadParams params = {NULL, false, 0xD15, 1, NULL};
    params.paths = &fileNames_[0];
    params.modelName = name.c_str();
    if (!model->Load(params, background)) {
        CFiber::TerminateCurrent(CFiber::TERMINATE_YIELD);
        return false;
    }
    model->GetSceneObject()->SetPriorityDrawXlu(1); // After the other objects
    CreateCopies(stage, map, background);
    ChangeModel(model, 1);
    stage_ = stage;
    map_ = map;
    GetModel()->Play(0, 0.0f, 1.0f);
    AddToScene();
    gIgnoreLateFrame = true;
    return true;
}

// The ones of the map, and the ones that all the maps of the area use
void CDividedGround::LoadFiles(const StageDesc* stage, int map, bool background) {
    std::string area(gStageAreas[stage->index.stage].name);
    std::string number = FormatString("%02d", map);
    std::tr1::shared_ptr<FileList> files[2];
    const char* const* paths[2];
    files[0] = LoadOptionalLocalizedFiles(&paths[0], ("stage/" + area + "/" + number + ".arc/stage.brres").c_str(), 0,
                                          background, NULL);
    files[1] = LoadOptionalLocalizedFiles(&paths[1], ("stage/" + area + "/common.arc/stage.brres").c_str(), 0,
                                          background, NULL);

    int count = 0;
    for (int i = 0; i < 2; ++i) {
        if (files[i]) {
            const char* const* path = paths[i];
            while (*path != NULL) {
                ++count;
                ++path;
            }
        }
    }
    fileNames_.reserve(count + 1);
    for (int i = 0; i < 2; ++i) {
        if (files[i]) {
            for (int j = 0; paths[i][j] != NULL; ++j) {
                fileNames_.push_back(paths[i][j]);
            }
            files_.insert(files_.end(), files[i]->begin(), files[i]->end());
        }
    }
    fileNames_.push_back(NULL);
}

bool CDividedGround::LoadAttributes(const char* name, bool background) {
    return LoadAttributes(stage_, map_, name, background);
}

// The files with the rank in the name come first. False without the tree of the floor.
bool CDividedGround::LoadAttributes(const StageDesc* stage, int map, const char* name, bool background) {
    std::string area(gStageAreas[stage->index.stage].name);
    std::string rank(gStageRanks[stage->index.area].name);
    std::string number = FormatString("%02d", map);
    std::string archive = "5:/stage/" + area + "/" + number + ".arc";
    for (int i = 0; i < TREE_COUNT; ++i) {
        std::tr1::shared_ptr<CBSPTree> tree(new CBSPTree);
        std::string prefix;
        if (i != TREE_WALLS) {
            prefix = "attr_";
        } else {
            prefix = "attrk_";
        }
        if (name != NULL && *name) {
            prefix += name;
            prefix += "_";
        }
        std::string fileName = prefix + rank + number;
        std::tr1::shared_ptr<CFileData> file =
            LoadResourceFile((archive + "/" + fileName + ".bsp").c_str(), 0, background);
        if (!(file && file->IsLoaded())) {
            fileName = prefix + number;
            file = LoadResourceFile((archive + "/" + fileName + ".bsp").c_str(), 0, background);
        }
        if (!(file && file->IsLoaded())) {
            if (i == TREE_FLOOR) {
                return false;
            }
            continue;
        }
        tree->SetFile(file->GetData());
        treeFiles_[i] = file;
        trees_[i] = tree;
    }
    return true;
}

// The "_12" at the end of the name, or the end when there is no number
const char* CDividedGround::FindNumber(const char* name) {
    size_t length = strlen(name);
    if (length == 0) {
        return name;
    }
    const char* end = name + length;
    const char* it = end - 1;
    while ('0' <= *it && *it <= '9' && name < it) {
        --it;
    }
    if (*it == '_') {
        return it;
    }
    return end;
}

// The game draws these ones after the others
bool IsFogName(const std::string& name) {
    size_t length = name.size();
    if (length < 8) {
        return false;
    }
    if (strcmp(name.c_str() + length - 4, "_fog") != 0) {
        return false;
    }
    if (strncmp("layer_", name.c_str(), 6) != 0 && strncmp("pale_", name.c_str(), 5) != 0) {
        return false;
    }
    return true;
}

// An animation has the place of each copy: its nodes have names like "rep_tree_12"
void CDividedGround::CreateCopies(const StageDesc* stage, int map, bool background) {
    typedef std::list<MTX34> PlaceList;
    typedef std::map<std::string, PlaceList> PlaceMap;

    PlaceMap places;
    std::string animationName;
    if (stage->index.mode == 2) {
        animationName = FormatString("rep_EX%02d", map);
    } else {
        animationName = FormatString("rep_%s%02d", gStageRanks[stage->index.area].name, map);
    }

    nw4r::g3d::ResAnmChr animation(NULL);
    FileList::iterator it = files_.begin();
    for (; it != files_.end(); ++it) {
        ResFile file((*it)->GetData());
        animation = file.GetResAnmChr(animationName.c_str());
        if (animation.IsValid()) {
            goto found;
        }
    }
    return;

found:
    u32 nodeCount = animation.GetNodeCount();
    for (u32 i = 0; i < nodeCount; ++i) {
        const nw4r::g3d::ResAnmChrNodeData* node = animation.GetNodeAnm(i);
        nw4r::g3d::ResName nodeName(FromOffset(node, node->nameOffset - 4));
        if (strncmp(nodeName.GetName(), "REP_", 4) == 0 || strncmp(nodeName.GetName(), "rep_", 4) == 0) {
            const char* start = nodeName.GetName() + 4;
            std::string name(start, FindNumber(start));
            nw4r::g3d::ChrAnmResult result;
            animation.GetAnmResult(&result, i, 0.0f);
            MTX34 place;
            result.GetMtx(&place);
            places[name].push_back(place);
        }
    }

    group_.reset(nw4r::g3d::ScnGroup::Construct(GetGameAllocator(), NULL, places.size() + 1), DestroyG3dObj);
    for (PlaceMap::iterator entry = places.begin(); entry != places.end(); ++entry) {
        bool isFog = IsFogName(entry->first);
        int priority = 101;
        if (isFog) {
            priority = 102;
        }
        char name[100];
        snprintf(name, sizeof(name), "rep_%s", entry->first.c_str());

        std::tr1::shared_ptr<CModel> model(new CModel);
        CModel::LoadParams params = {NULL, false, 0, 1, NULL};
        params.paths = &fileNames_[0];
        params.modelName = name;
        if (!model->Load(params, background)) {
            continue;
        }

        // Only copies the parts of the model that the animations change
        int length = model->GetMotionLength(name);
        if (length > 0) {
            ResFile file = model->GetResFile();
            if (file.GetResAnmVis(name).IsValid()) {
                params.bufferOptions |= 0x40;
            }
            if (file.GetResAnmClr(name).IsValid()) {
                params.bufferOptions |= 0x108;
            }
            if (file.GetResAnmTexPat(name).IsValid()) {
                params.bufferOptions |= 0x3;
            }
            if (file.GetResAnmTexSrt(name).IsValid()) {
                params.bufferOptions |= 0x204;
            }
            if (file.GetResAnmShp(name).IsValid()) {
                params.bufferOptions |= 0x7000;
            }
            params.hasExactOptions = true;
        }

        PlaceList& list = entry->second;
        std::tr1::shared_ptr<ScnGroupEx> group(
            ScnGroupEx::Construct(GetGameAllocator(), NULL, list.size(), list.size(), model->GetResMdl()),
            DestroyG3dObj);
        groups_.push_back(group);
        group_->PushBack(group.get());
        group->SetPriorityDrawXlu(priority);

        if (length > 0) {
            for (PlaceList::iterator place = list.begin(); place != list.end(); ++place) {
                std::tr1::shared_ptr<CModel> copy(new CModel);
                copy->Load(params, background);
                copy->GetSceneObject()->SetPriorityDrawXlu(priority);
                copy->Play(name, static_cast<float>(Random::GetInt(0, length)), 1.0f);
                models_.push_back(copy);
                group->PushBack(copy->GetSceneObject());
                copy->GetSceneObject()->SetMtx(nw4r::g3d::ScnObj::MTX_LOCAL, *place);
            }
        } else {
            ScnMdlSimpleData::LoadParams simpleParams = {NULL, true, false, 0, 1, NULL};
            simpleParams.paths = &fileNames_[0];
            simpleParams.modelName = name;
            for (PlaceList::iterator place = list.begin(); place != list.end(); ++place) {
                std::tr1::shared_ptr<ScnMdlSimpleData> copy(new ScnMdlSimpleData);
                copy->Load(simpleParams, NULL, background);
                copy->GetModel()->SetPriorityDrawXlu(priority);
                simpleModels_.push_back(copy);
                group->PushBack(copy->GetModel());
                copy->GetModel()->SetMtx(nw4r::g3d::ScnObj::MTX_LOCAL, *place);
            }
        }
    }
}

// Without a floor under the position
bool CDividedGround::IsOutside(const nw4r::math::VEC3& position) {
    if (!trees_[TREE_FLOOR]) {
        return false;
    }
    CBSPTree::Trace trace;
    trace.start.x = position.x;
    trace.start.y = 1.0f;
    trace.start.z = position.z;
    trace.direction.x = 0.0f;
    trace.direction.y = -1.0f;
    trace.direction.z = 0.0f;
    return !trees_[TREE_FLOOR]->FindHit(trace, 0.0f, 2.0f);
}

void CDividedGround::OnEnterWorld() {
    BModelObj::OnEnterWorld();
    AddToScene();
}

void CDividedGround::OnLeaveWorld(BWorld* world) {
    if (group_) {
        group_->DetachFromParent();
    }
    BModelObj::OnLeaveWorld(world);
    if (engine_) {
        engine_->Reset();
    }
}

void CDividedGround::Calc() {
    BModelObj::Calc();
    std::list<std::tr1::shared_ptr<CModel> >::iterator it = models_.begin();
    for (; it != models_.end(); ++it) {
        (*it)->UpdateFrame(1.0f);
    }
    if (engine_) {
        engine_->Calc();
    }
}

inline void CDividedGround::AddToScene() {
    BWorld* world = GetWorld();
    if (world != NULL && group_) {
        GetModel()->GetSceneObject()->DetachFromParent();
        group_->PushBack(GetModel()->GetSceneObject());
        world->GetModelGroup()->PushBack(group_.get());
    }
}
