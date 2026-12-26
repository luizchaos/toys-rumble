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
struct ScnMdlSimpleData;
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

    virtual ~CDividedGround();

    bool LoadAttributes(const char* name, bool background); // What each place of the ground does
    bool IsOutside(const nw4r::math::VEC3& position);
    CBSPTree* GetTree(int type) { return trees_[type].get(); }

private:
    std::tr1::shared_ptr<CPpuEngine> engine_;
    const StageDesc* stage_;
    int stageIndex_;
    std::list<std::tr1::shared_ptr<CFileData> > files_;
    std::vector<const char*> fileNames_;
    std::tr1::shared_ptr<CFileData> treeFiles_[TREE_COUNT];
    std::tr1::shared_ptr<CBSPTree> trees_[TREE_COUNT];
    std::tr1::shared_ptr<nw4r::g3d::ScnGroup> group_;
    std::list<std::tr1::shared_ptr<nw4r::g3d::ScnGroup> > groups_;
    std::list<std::tr1::shared_ptr<CModel> > models_;
    std::list<std::tr1::shared_ptr<ScnMdlSimpleData> > simpleModels_;
};

#endif
