#include "game/core/MainLoop.h"

#include "game/core/VideoClock.h"

#define PICTURE_HISTORY 60

int gFrameCount;
int gFramesPerPicture;
bool gIgnoreLateFrame;

// Which of the last frames were shown, and how many of them. It gives the pictures per second.
static int sShownCount;
static int sHistoryIndex;
static bool sShownHistory[PICTURE_HISTORY];

void RunMainLoop(IGameLoopCallback* steps) {
    u32 lastRetrace = VideoClock::GetRetraceCount();
    int retraceTicks = VideoClock::GetRetraceTicks();
    int frameTicks = VideoClock::GetFrameTicks();

    int elapsed = 0;
    int target = 0;
    bool timingLost = false;

    gIgnoreLateFrame = true;

    while (steps->ShouldContinue()) {
        int frames = 0;
        int advanced = 0;

        if (timingLost) {
            // The time that passed still counts in the history, but the game does not catch up with it
            if (elapsed - target > 0) {
                frames = (elapsed - target) / frameTicks;
            }

            elapsed = 0;
            target = 0;
            lastRetrace = VideoClock::GetRetraceCount();
            timingLost = false;
            steps->OnTimingLost();
        }

        while (true) {
            target += frameTicks;
            steps->ReadInput();
            frames++;

            if (steps->ShouldAdvance()) {
                steps->Advance();
                advanced++;
                gFrameCount++;
            }

            u32 retrace = VideoClock::GetRetraceCount();
            elapsed += retraceTicks * (retrace - lastRetrace);
            lastRetrace = retrace;

            if (elapsed <= target) {
                break;
            }

            // Late: advance again without drawing, unless the delay was expected
            bool ignoreLate = gIgnoreLateFrame;
            gIgnoreLateFrame = false;
            if (ignoreLate) {
                timingLost = true;
                break;
            }
        }

        for (int i = 0; i < frames; i++) {
            if (sShownHistory[sHistoryIndex]) {
                sShownCount--;
            }

            sShownHistory[sHistoryIndex] = i == frames - 1;
            if (sShownHistory[sHistoryIndex]) {
                sShownCount++;
            }

            sHistoryIndex = (sHistoryIndex + 1) % PICTURE_HISTORY;
        }

        gFramesPerPicture = advanced;
        steps->PrepareDraw();
        steps->Draw();
        steps->FinishDraw();

        if (!timingLost) {
            while (true) {
                u32 retrace = VideoClock::GetRetraceCount();
                int retraces = retrace - lastRetrace;
                elapsed += retraces * retraceTicks;
                lastRetrace = retrace;

                if (target <= elapsed + retraceTicks) {
                    break;
                }
                VideoClock::WaitRetrace();
            }
        }

        steps->ShowPicture();
    }
}
