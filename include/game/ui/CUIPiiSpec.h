#ifndef GAME_UI_CUIPIISPEC_H
#define GAME_UI_CUIPIISPEC_H

#include <memory>

#include "game/ui/BUILayout.h"

class CPiiPersonalData;
class CPiiTex;
class CUIStar;
class CUIType;

// A window with all the values of a toy
class CUIPiiSpec : public BUILayout {
public:
    CUIPiiSpec();
    virtual ~CUIPiiSpec();
    virtual void Calc();
    virtual void CalcMtx();
    virtual void CalcView();
    virtual void Load(const char* const* paths, const char* name, const std::tr1::shared_ptr<FontMap>& fonts,
                      int background);
    virtual void SetToy(std::tr1::shared_ptr<CPiiPersonalData> toy, int player);

private:
    enum { ATTACK_COUNT = 2 };

    std::tr1::shared_ptr<CUIType> types_[2];
    std::tr1::shared_ptr<CUIType> attackTypes_[ATTACK_COUNT];
    std::tr1::shared_ptr<CUIStar> attackStars_[ATTACK_COUNT];
    std::tr1::shared_ptr<CUIStar> powerStars_; // Only some of the layouts have these two
    std::tr1::shared_ptr<CUIStar> defenseStars_;
    std::tr1::shared_ptr<CPiiPersonalData> toy_;
    std::tr1::shared_ptr<CPiiTex> picture_;
    int pictureDelay_; // Until the creation of the picture, so that a quick change of toys is not slow
};

#endif
