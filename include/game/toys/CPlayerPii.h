#ifndef GAME_TOYS_CPLAYERPII_H
#define GAME_TOYS_CPLAYERPII_H

#include "game/toys/CPii.h"

class CPlayer;

// Incomplete. The toy that a player moves.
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
    CPlayer* GetPlayer() { return player_; }

private:
    CPlayer* player_;
    u8 lastPositions_[0x18]; // The other toys follow this path
};

#endif
