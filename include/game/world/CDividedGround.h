#ifndef GAME_WORLD_CDIVIDEDGROUND_H
#define GAME_WORLD_CDIVIDEDGROUND_H

#include <list>
#include <memory>
#include <vector>

#include "game/world/BModelObj.h"

class CBSPTree;
class CFileData;
class CPpuEngine;
class CPpuEnv;
class ScnMdlSimpleData;
struct StageDesc;

// A ground in many parts, so that the game draws only the visible ones
class CDividedGround : public BModelObj {
public:
    enum { TYPE = TYPE_DIVIDED_GROUND };
    enum TreeType {
        TREE_FLOOR,
        TREE_WALLS,
        TREE_COUNT,
    };

    static std::tr1::shared_ptr<CDividedGround> Create(u32 type); // Not in the game, but the order needs it

    explicit CDividedGround(u32 type);
    virtual ~CDividedGround();
    virtual void Calc();
    virtual CPpuEngine* GetEngine() const { return engine_.get(); }
    virtual void OnEnterWorld();
    virtual void OnLeaveWorld(BWorld* world);
    virtual void UpdateVisibility() {}

    // `map` is the number of the map in the stage
    bool Load(const StageDesc* stage, int map, bool background);
    bool LoadScript(int mode, const std::tr1::shared_ptr<CPpuEnv>& environment, const char* prefix);
    bool LoadAttributes(const char* name, bool background); // What each place of the ground does. The name can be NULL.
    bool IsOutside(const nw4r::math::VEC3& position);
    CBSPTree* GetTree(int type) { return trees_[type].get(); }

private:
    void LoadFiles(const StageDesc* stage, int map, bool background);
    bool LoadAttributes(const StageDesc* stage, int map, const char* name, bool background);
    void CreateCopies(const StageDesc* stage, int map, bool background);
    void AddToScene();
    static const char* FindNumber(const char* name);

    std::tr1::shared_ptr<CPpuEngine> engine_;
    const StageDesc* stage_;
    int map_;
    std::list<std::tr1::shared_ptr<CFileData> > files_;
    std::vector<const char*> fileNames_;
    std::tr1::shared_ptr<CFileData> treeFiles_[TREE_COUNT];
    std::tr1::shared_ptr<CBSPTree> trees_[TREE_COUNT];
    // The models that the ground has many times, like the trees. Each group has the copies of one model.
    std::tr1::shared_ptr<nw4r::g3d::ScnGroup> group_;
    std::list<std::tr1::shared_ptr<nw4r::g3d::ScnGroupEx> > groups_;
    std::list<std::tr1::shared_ptr<CModel> > models_; // The ones with animations
    std::list<std::tr1::shared_ptr<ScnMdlSimpleData> > simpleModels_;
};

#endif
