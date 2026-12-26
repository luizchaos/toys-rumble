#ifndef GAME_UI_CUIPLAYERID_H
#define GAME_UI_CUIPLAYERID_H

#include "game/ui/BUILayout.h"

// The number of a player with the picture of the controller, or how to join the game
class CUIPlayerID : public BUILayout {
public:
    enum Mode {
        MODE_NUMBER,
        MODE_CANCEL, // The button to go back
        MODE_READY,  // The button to go on
    };

    CUIPlayerID();
    virtual ~CUIPlayerID();

    void Setup(int player, int mode, const char* const* paths, const char* name,
               const std::tr1::shared_ptr<FontMap>& fonts, bool background);
    void SetMode(int mode) { mode_ = mode; }
    void Update();

private:
    int mode_;
    int player_; // -1 before Setup
};

#endif
