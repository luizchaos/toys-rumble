#ifndef GAME_WORLD_IGAMESTAGE_H
#define GAME_WORLD_IGAMESTAGE_H

#include "game/core/ICalcDraw.h"
#include "game/world/MapIndex.h"
#include <memory>

class CPpuEnv;
class IGameMap;

// The group of maps that the player crosses with the same lives
class IGameStage : public ICalcDraw, public std::tr1::enable_shared_from_this<IGameStage> {
public:
    struct Param {
        ~Param() {}

        MapIndex mapIndex; // The first map
        std::tr1::shared_ptr<CPpuEnv> environment;
    };

    // For RequestState
    enum ExitType {
        EXIT_NORMAL,
        EXIT_RESULT,  // Shows the results of the players
        EXIT_RANKING, // Shows only who was the best
        EXIT_ENDING,  // The end of the game
        EXIT_QUIT,
    };

    virtual ~IGameStage() {}

    virtual void Run() = 0;
    virtual IGameMap* GetGameMap() = 0;
    virtual int GetLives() = 0;
    virtual void SetLives(int count) = 0;
    virtual void ChangeMap(MapIndex index) = 0;
    virtual void RequestState(int state) = 0;
    virtual void PlayBackgroundSound(int id) = 0;
    virtual void StopBackgroundSound() = 0;

    static std::tr1::shared_ptr<IGameStage> Create(const Param& param);
};

IGameStage* GetGameStage();
IGameStage* GetActiveGameStage(); // The same

#endif
