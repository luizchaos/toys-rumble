#ifndef GAME_WORLD_CSTAGECAMERA_H
#define GAME_WORLD_CSTAGECAMERA_H

#include "game/world/BWorldCamera.h"

class IUIInput;

// Incomplete. The camera that follows the players.
class CStageCamera : public BWorldCamera {
public:
    enum { TYPE = TYPE_STAGE_CAMERA };

    virtual ~CStageCamera();

    // The direction of the stick from the point of view of the camera
    float GetWorldAngle(const IUIInput* input);
};

#endif
