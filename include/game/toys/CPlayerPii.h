#ifndef GAME_TOYS_CPLAYERPII_H
#define GAME_TOYS_CPLAYERPII_H

#include <deque>

#include "game/toys/CPii.h"

class CPlayer;

// The toy that a player moves
class CPlayerPii : public CPii {
public:
    enum { TYPE = TYPE_PLAYER_TOY };

    CPlayerPii(CPlayer* player, std::tr1::shared_ptr<CPiiPersonalData> data, u32 type);
    virtual ~CPlayerPii();
    virtual void Calc();
    virtual void Load(bool background);
    virtual const char* GetShadowModelPath() const;
    virtual bool IsVisible() const;

    void Load() { Load(false); }
    bool LoadScript(int mode, const std::tr1::shared_ptr<CPpuEnv>& environment);
    bool LoadScript(const std::tr1::shared_ptr<CPpuEnv>& environment) { return LoadScript(0, environment); }
    std::tr1::shared_ptr<CPlayerPii> GetShared() {
        return std::tr1::static_pointer_cast<CPlayerPii>(shared_from_this());
    }
    CPlayer* GetPlayer() { return player_; }
    const std::deque<nw4r::math::VEC3>& GetLastPositions() { return lastPositions_; } // The last one is the newest

private:
    void SetupEnvironment(CPpuEnv* environment) {}

    CPlayer* player_;
    std::deque<nw4r::math::VEC3> lastPositions_; // Of the last two seconds
};

#endif
