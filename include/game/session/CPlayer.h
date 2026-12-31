#ifndef GAME_SESSION_CPLAYER_H
#define GAME_SESSION_CPLAYER_H

#include <memory>

#include "game/core/ICalcDraw.h"
#include "game/toys/CPiiBox.h"
#include "types.h"

class CPiiPersonalData;
class CPlayerPii;
class IController;

// Someone with a controller, and the toys of this person
class CPlayer : public ICalc {
public:
    enum Flags {
        FLAG_COLLECTS_BUTTONS = 1 << 0,
        FLAG_WANTS_TOY_CHANGE = 1 << 1,
    };

    explicit CPlayer(int player);
    virtual ~CPlayer();
    virtual void Calc();

    bool Join();
    void Leave(); // Keeps the box
    void SaveState();
    void RestoreState();
    void SetController(IController* controller);

    std::tr1::shared_ptr<CPiiPersonalData> GetToyData() const;
    // While the player changes the toy
    std::tr1::shared_ptr<CPiiPersonalData> GetNextToyData() const;
    void SetNextToyData(const std::tr1::shared_ptr<CPiiPersonalData>& data);
    void ClearNextToyData();
    void SetToy(CPlayerPii* toy);
    CPlayerPii* GetToy(); // NULL when it is not in the world
    void FinishToyChange();
    int GetIndex() const { return player_; }

    IController* GetController() { return controller_; }
    CPiiBox& GetBox() { return state_.box; }
    bool HasJoined() const { return state_.hasJoined; }
    bool WantsToyChange() const { return TestFlags(FLAG_WANTS_TOY_CHANGE); }
    void AddDefeat() { defeatCount_++; }
    int GetDefeatCount() const { return defeatCount_; }
    void ResetDefeatCount() { defeatCount_ = 0; }

    // While the player collects, the scripts see a button until the end of the collection
    void StartCollectingButtons();
    void StopCollectingButtons();
    bool CollectsButtons() const { return TestFlags(FLAG_COLLECTS_BUTTONS); }
    u32 GetCollectedButtons() const { return collectedButtons_; }
    u32 GetLastButtons() const { return lastButtons_; }

private:
    struct State {
        State();

        bool hasJoined;
        CPiiBox box;
        std::tr1::shared_ptr<CPiiPersonalData> toy;
        std::tr1::shared_ptr<CPiiPersonalData> nextToy;
    };

    void OnStateChange();
    void AddFlags(u32 flags) { flags_ |= flags; }
    void RemoveFlags(u32 flags) { flags_ &= ~flags; }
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

#pragma scheduling off
inline std::tr1::shared_ptr<CPiiPersonalData> CPlayer::GetToyData() const {
    return state_.toy;
}

inline std::tr1::shared_ptr<CPiiPersonalData> CPlayer::GetNextToyData() const {
    return state_.nextToy;
}
#pragma scheduling reset

#endif
