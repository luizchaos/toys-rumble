#ifndef GAME_GRAPHICS_CPOSTEFFECT_H
#define GAME_GRAPHICS_CPOSTEFFECT_H

#include <list>
#include <memory>

#include "game/graphics/COffScreenTexture.h"
#include "game/graphics/IPostEffect.h"
#include "nw4r/g3d.h"

class CFileData;
class CModel;

// Draws the picture again as the texture of models, which move or change it
class CPostEffect : public IPostEffect {
public:
    enum ScaleMode {
        SCALE_BY_WIDTH, // These two keep the proportions of the model
        SCALE_BY_HEIGHT,
        SCALE_BOTH,
    };

    struct Desc {
        int effect;
        const char* modelName;
        const char* motionName; // NULL for the first one of the model
        float width;            // The size of the picture in the model
        float height;
        int unk14;
        int scaleMode;
    };

    CPostEffect(bool unk, std::tr1::shared_ptr<CFileData> file);
    virtual void Show(int effect);
    virtual void Hide();
    virtual void Calc();
    virtual void Draw();

private:
    void SetPicture(std::tr1::shared_ptr<CModel> model);

    std::tr1::shared_ptr<CFileData> file_;
    int unkC;
    std::list<std::tr1::shared_ptr<CModel> > models_;
    std::tr1::shared_ptr<nw4r::g3d::ScnRoot> scene_;
    COffScreenTexture picture_;
};

extern const CPostEffect::Desc gPostEffects[8];

#endif
