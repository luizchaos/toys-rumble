#ifndef GAME_WORLD_CITEM_H
#define GAME_WORLD_CITEM_H

#include <memory>

#include "game/world/BModelObj.h"

class CPpuEngine;
class CPpuEnv;

// Incomplete. Something in a stage that has its own script.
class CItem : public BModelObj {
public:
    enum { TYPE = TYPE_ITEM };

    explicit CItem(u32 type);
    virtual ~CItem();
    virtual void Calc();
    virtual CPpuEngine* GetEngine() const { return engine_.get(); }
    virtual void OnLeaveWorld(BWorld* world);

    virtual void Load(bool background);

    bool LoadScript(const char* name, int mode, const std::tr1::shared_ptr<CPpuEnv>& environment);
    void LoadModel(const char* name, bool background);

private:
    u32 itemFlags_;
    std::tr1::shared_ptr<CPpuEngine> engine_;
};

#endif
