#ifndef GAME_WORLD_CFACILITY_H
#define GAME_WORLD_CFACILITY_H

#include <memory>

#include "game/world/CItem.h"

class CMiniMapMarker;

// One of the machines and shops of the town.
class CFacility : public CItem {
public:
    enum { TYPE = TYPE_FACILITY };

    explicit CFacility(u32 type);
    virtual ~CFacility();
    virtual CMiniMapMarker* GetMapMarker() const {
        return (markerFlags_ & FLAG_MARKER) != 0 ? marker_.get() : NULL;
    }
    virtual void SetMapMarkerEnabled(bool isEnabled) {
        if (isEnabled) {
            markerFlags_ |= FLAG_MARKER;
        } else {
            markerFlags_ &= ~FLAG_MARKER;
        }
    }
    virtual void Load(bool background);

private:
    enum MarkerFlags {
        FLAG_MARKER = 1 << 0,
    };

    u32 markerFlags_;
    std::tr1::shared_ptr<CMiniMapMarker> marker_;
};

#endif
