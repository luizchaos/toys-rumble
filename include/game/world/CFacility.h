#ifndef GAME_WORLD_CFACILITY_H
#define GAME_WORLD_CFACILITY_H

#include <memory>

#include "game/world/CItem.h"

class CMiniMapMarker;

// Incomplete. One of the machines and shops of the town.
class CFacility : public CItem {
public:
    enum { TYPE = TYPE_FACILITY };

    explicit CFacility(u32 type);
    virtual ~CFacility();
    virtual CMiniMapMarker* GetMapMarker() const;
    virtual void SetMapMarkerEnabled(bool isEnabled);
    virtual void Load(bool background);

private:
    u32 markerFlags_;
    std::tr1::shared_ptr<CMiniMapMarker> marker_;
};

#endif
