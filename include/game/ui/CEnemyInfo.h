#ifndef GAME_UI_CENEMYINFO_H
#define GAME_UI_CENEMYINFO_H

#include <memory>

#include "game/ui/CLayout.h"
#include "game/ui/IEnemyInfo.h"

class CPiiTex;

// The picture, the name and the types of the enemy that a player attacks
class CEnemyInfo : public IEnemyInfo {
public:
    CEnemyInfo() {}
    virtual void Calc();
    virtual void CalcMtx();
    virtual void CalcView();
    virtual void Draw();
    virtual void Show(const std::tr1::shared_ptr<CPiiPersonalData>& enemy, bool isFlashing, int frames);
    virtual void Hide();

    static std::tr1::shared_ptr<IEnemyInfo> Create(bool background);

private:
    enum {
        PANE_FIRST_COLOR,
        PANE_SECOND_COLOR,
        PANE_FIRST_TYPE,
        PANE_SECOND_TYPE,
        PANE_FIRST_FLASH,
        PANE_SECOND_FLASH,
        PANE_COUNT,
    };

    void Load(bool background);

    CLayout layout_;
    nw4r::lyt::Pane* panes_[PANE_COUNT];
    int frames_; // Until it hides
    bool isFlashing_;
    std::tr1::shared_ptr<CPiiTex> picture_;
    bool isCollected_;
};

#endif
