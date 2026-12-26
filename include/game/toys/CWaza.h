#ifndef GAME_TOYS_CWAZA_H
#define GAME_TOYS_CWAZA_H

#include <map>
#include <memory>

#include "game/audio/BSoundSource.h"
#include "game/world/BWorldObj.h"

class CPpuEngine;
class CPpuEnv;

// Incomplete. An attack that a toy does. Its script moves it and finds what it hits.
class CWaza : public BWorldObj, public BSoundSource {
public:
    enum { TYPE = TYPE_ATTACK };

    explicit CWaza(u32 type);
    virtual ~CWaza();
    virtual void Calc();
    virtual CPpuEngine* GetEngine() const;
    virtual void OnLeaveWorld(BWorld* world);

    void Init(int attack, std::tr1::shared_ptr<BWorldObj> toy, u32 flags = 0);
    bool LoadScript(int mode, const std::tr1::shared_ptr<CPpuEnv>& environment);
    int GetAttack() const { return attack_; }

    // How many times it threw each enemy
    void ClearThrowCounts();
    u32 GetThrowCount(u32 id);
    void AddThrow(u32 id);

private:
    int attack_;
    std::tr1::shared_ptr<CPpuEngine> engine_;
    std::map<u32, u32> throwCounts_;
};

#endif
