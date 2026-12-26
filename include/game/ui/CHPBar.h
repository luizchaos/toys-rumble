#ifndef GAME_UI_CHPBAR_H
#define GAME_UI_CHPBAR_H

#include <list>
#include <memory>

#include "game/ui/CLayout.h"
#include "game/ui/IWorldObjStat.h"

class CPiiPersonalData;

// Shows over a toy the health that it has, and the damage that it takes
class CHPBar : public IWorldObjStat {
public:
    explicit CHPBar(u32 type);
    virtual ~CHPBar();
    virtual void Update(BWorldObj* object);
    virtual void CalcView(const nw4r::math::MTX34& view, const nw4r::math::MTX44& projection);
    virtual bool IsVisible() const;
    virtual void Draw();
    virtual int GetType() const;

    void Load(int player, CPiiPersonalData* toy, bool background); // -1 for the toys without a player
    void SetEnabled(bool isEnabled);

private:
    class CDamage; // A number that goes up

    enum Kind {
        KIND_PLAYER,
        KIND_ENEMY,
        KIND_BOSS,
        KIND_NONE,
    };

    u32 flags_;
    u32 type_; // The order of the drawing
    int kind_;
    int player_;
    int animation_;
    float health_; // From 0 to 1
    float lateHealth_; // Stays for some time after a hit
    int waitFrames_;
    nw4r::math::VEC3 position_;
    CLayout layout_;
    nw4r::lyt::Pane* barPane_;
    float barWidth_;
    nw4r::lyt::Pane* yellowPane_;
    nw4r::lyt::Pane* greenPane_;
    nw4r::lyt::Pane* levelPane_;
    std::list<std::tr1::shared_ptr<CDamage> > damages_;
    bool hasDamageSound_;
};

#endif
