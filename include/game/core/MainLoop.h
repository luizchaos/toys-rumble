#ifndef GAME_CORE_MAINLOOP_H
#define GAME_CORE_MAINLOOP_H

#include "types.h"

// The steps of a frame, in the order the loop calls them. The first group may run several times per picture
// when the game is late.
class IGameLoopCallback {
public:
    virtual BOOL ShouldContinue() = 0;
    virtual void OnTimingLost() = 0;

    virtual void ReadInput() = 0;
    virtual BOOL ShouldAdvance() const = 0;
    virtual void Advance() = 0;

    virtual void PrepareDraw() = 0;
    virtual void Draw() = 0;
    virtual void FinishDraw() = 0;
    virtual void ShowPicture() = 0;
};

extern int gFrameCount;       // Frames advanced since the start of the game
extern int gFramesPerPicture; // Frames advanced for the current picture
extern bool gIgnoreLateFrame; // Set after a slow operation, so that the loop does not try to catch up

void RunMainLoop(IGameLoopCallback* steps);

#endif
