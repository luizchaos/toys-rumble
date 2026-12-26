#ifndef GAME_WORLD_CWARPZONE_H
#define GAME_WORLD_CWARPZONE_H

#include <memory>

#include "game/world/CItem.h"

class CMiniMapMarker;

// Incomplete. It takes the players to another place.
class CWarpZone : public CItem {
public:
    enum { TYPE = TYPE_WARP_ZONE };

    explicit CWarpZone(u32 type);
    virtual ~CWarpZone();
    virtual CMiniMapMarker* GetMapMarker() const;
    virtual void SetMapMarkerEnabled(bool isEnabled);
    virtual void Load(bool background);

private:
    u32 markerFlags_;
    std::tr1::shared_ptr<CMiniMapMarker> marker_;
};

#endif
