#ifndef GAME_WORLD_CSIMPLEGROUND_H
#define GAME_WORLD_CSIMPLEGROUND_H

#include <memory>

#include "game/world/BModelObj.h"

class CPpuEngine;
class CPpuEnv;

// Incomplete. A ground that is only one model.
class CSimpleGround : public BModelObj {
public:
    enum { TYPE = TYPE_SIMPLE_GROUND };

    explicit CSimpleGround(u32 type);
    virtual ~CSimpleGround();
    virtual void Calc();
    virtual CPpuEngine* GetEngine() const { return engine_.get(); }
    virtual void OnLeaveWorld(BWorld* world);
    virtual void Load(bool background);

    void LoadScript(const char* name, int mode, const std::tr1::shared_ptr<CPpuEnv>& environment);
    void LoadModel(const char* name, bool background);

private:
    u32 unkF8;
    std::tr1::shared_ptr<CPpuEngine> engine_;
};

#endif
