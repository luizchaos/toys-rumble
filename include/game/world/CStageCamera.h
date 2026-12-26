#ifndef GAME_WORLD_CSTAGECAMERA_H
#define GAME_WORLD_CSTAGECAMERA_H

#include <memory>

#include "game/script/CPpuEngine.h"
#include "game/world/BWorldCamera.h"

class IUIInput;

// The camera that follows the players. A script moves it.
class CStageCamera : public BWorldCamera {
public:
    enum { TYPE = TYPE_STAGE_CAMERA };

    explicit CStageCamera(u32 type);
    virtual ~CStageCamera();
    virtual void Calc();
    virtual CPpuEngine* GetEngine() const { return engine_.get(); }
    virtual void OnLeaveWorld(BWorld* world);
    virtual void OnIndexChange(int previousIndex);

    void LoadScript(int mode, const std::tr1::shared_ptr<CPpuEnv>& environment);
    void LoadScript(const std::tr1::shared_ptr<CPpuEnv>& environment) { LoadScript(0, environment); }
    // The direction of the stick from the point of view of the camera
    float GetWorldAngle(const IUIInput* input);

private:
    void MoveLights(); // The spotlights stay over the camera

    u32 unk94;
    std::tr1::shared_ptr<CPpuEngine> engine_;
};

#endif
