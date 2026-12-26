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

    enum Flags {
        FLAG_HAS_POSITION = 1 << 0,
        FLAG_CALCULATED = 1 << 1,
        FLAG_VISIBLE = 1 << 2, // Even when the toy is not
        FLAG_DISABLED = 1 << 3,
        FLAG_ARRIVED = 1 << 4, // The toy of the player finished its fall into the world
        FLAG_BOSS_HIDDEN = 1 << 5,
        FLAG_ON_SCREEN = 1 << 6,
        FLAG_UPDATED = 1 << 7,
        FLAG_LEFT = 1 << 8, // The object is not in the world anymore
    };

    enum Animation {
        ANIMATION_NONE,
        ANIMATION_GAUGE,
        ANIMATION_PLAYER_OUT,
        ANIMATION_PLAYER, // Shows the number of the player
    };

    enum Kind {
        KIND_PLAYER,
        KIND_ENEMY,
        KIND_BOSS,
        KIND_NONE,
    };

    void SetAnimation(int animation);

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
