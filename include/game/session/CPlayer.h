#ifndef GAME_SESSION_CPLAYER_H
#define GAME_SESSION_CPLAYER_H

#include <memory>

#include "game/core/ICalcDraw.h"
#include "game/toys/CPiiBox.h"
#include "types.h"

class CPiiPersonalData;
class CPlayerPii;
class IController;

// Incomplete
class CPlayer : public ICalc {
public:
    enum Flags {
        FLAG_COLLECTS_BUTTONS = 1 << 0,
        FLAG_WANTS_TOY_CHANGE = 1 << 1,
    };

    virtual ~CPlayer();
    virtual void Calc();

    std::tr1::shared_ptr<CPiiPersonalData> GetToyData() const __attribute__((nothrow));
    // While the player changes the toy
    std::tr1::shared_ptr<CPiiPersonalData> GetNextToyData() const __attribute__((nothrow));
    CPlayerPii* GetToy(); // NULL when it is not in the world
    void FinishToyChange();
    void ClearNextToyData() { state_.nextToy.reset(); }
    int GetIndex() const { return player_; }

    IController* GetController() { return controller_; }
    CPiiBox& GetBox() { return state_.box; }
    bool HasJoined() const { return state_.hasJoined; }
    bool WantsToyChange() const { return TestFlags(FLAG_WANTS_TOY_CHANGE); }
    void AddDefeat() { defeatCount_++; }
    int GetDefeatCount() const { return defeatCount_; }

    // While the player collects, the scripts see a button until the end of the collection
    bool CollectsButtons() const { return TestFlags(FLAG_COLLECTS_BUTTONS); }
    u32 GetCollectedButtons() const { return collectedButtons_; }
    u32 GetLastButtons() const { return lastButtons_; }

private:
    struct State {
        bool hasJoined;
        CPiiBox box;
        std::tr1::shared_ptr<CPiiPersonalData> toy;
        std::tr1::shared_ptr<CPiiPersonalData> nextToy;
    };

    bool TestFlags(u32 flags) const { return flags_ & flags; }

    u32 flags_;
    int player_;
    IController* controller_;
    State state_;
    State savedState_; // To start a stage again
    std::tr1::weak_ptr<CPlayerPii> toy_;
    int defeatCount_;
    u32 collectedButtons_;
    u32 lastButtons_;
};

#endif
