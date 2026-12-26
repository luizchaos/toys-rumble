#ifndef GAME_WORLD_CSHADOWCAMERA_H
#define GAME_WORLD_CSHADOWCAMERA_H

#include "game/graphics/COffScreenTexture.h"
#include "game/world/BWorldCamera.h"

// Incomplete. Draws the shadows, from the place of a light.
class CShadowCamera : public BWorldCamera {
public:
    enum { TYPE = TYPE_SHADOW_CAMERA };

    explicit CShadowCamera(u32 type);
    virtual ~CShadowCamera();
    virtual void UpdateVisibility();
    void Setup(u16 width, u16 height, int textureCount, bool usesAlpha);

    bool FollowsLight() const { return followsLight_; }
    void ChooseLight();

private:
    int textureCount_; // Each one has a quarter of the size of the previous one
    COffScreenTexture textures_[3];
    bool usesAlpha_;
    u8 alpha_;
    bool followsLight_;
    int lightSet_;
    int light_;
    float groundHeight_;
};

#endif
