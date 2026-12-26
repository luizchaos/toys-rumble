#ifndef GAME_TOYS_CPII_H
#define GAME_TOYS_CPII_H

#include "game/world/BModelObj.h"

// Incomplete. A toy in a world.
class CPii : public BModelObj {
public:
    enum { TYPE = TYPE_TOY };

    virtual ~CPii();

    // Motions by index, for the names that the type of bones has
    int GetToyMotionLength(int motion);
    CModel::MotionPtr PlayToyMotion(int motion, float frame, float speed);
    CModel::MotionPtr PlayNextToyMotion(int motion, float frame, float speed);
    CModel::MotionPtr EnqueueToyMotion(int motion, float frame, float speed);
    CModel::MotionPtr PlayToyMotionFor(int motion, float frame, float length);
    CModel::MotionPtr PlayNextToyMotionFor(int motion, float frame, float length);
    CModel::MotionPtr EnqueueToyMotionFor(int motion, float frame, float length);
    bool IsPlayingToyMotion(int motion);

private:
    u8 unkF8[0x54];
};

#endif
