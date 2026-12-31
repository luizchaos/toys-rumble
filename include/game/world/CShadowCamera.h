#ifndef GAME_WORLD_CSHADOWCAMERA_H
#define GAME_WORLD_CSHADOWCAMERA_H

#include "game/graphics/COffScreenTexture.h"
#include "game/world/BWorldCamera.h"

class CModel;

// Draws the shadows, from the place of a light
class CShadowCamera : public BWorldCamera {
public:
    enum { TYPE = TYPE_SHADOW_CAMERA };

    explicit CShadowCamera(u32 type);
    virtual ~CShadowCamera();
    virtual void UpdateVisibility();
    void SetupModel(std::tr1::shared_ptr<CModel> model); // Draws the shadows over it
    void Setup(u16 width, u16 height, int textureCount, bool usesAlpha);

    int GetTextureCount() const { return textureCount_; }
    COffScreenTexture& GetTexture(int index) { return textures_[index]; }
    const COffScreenTexture& GetTexture(int index) const { return textures_[index]; }
    bool UsesAlpha() const { return usesAlpha_; }
    u8 GetAlpha() const { return alpha_; }

    bool FollowsLight() const { return followsLight_; }
    void ChooseLight();

private:
    bool UpdateProjection(); // Covers the ground that the current camera shows. False if it shows none.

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
