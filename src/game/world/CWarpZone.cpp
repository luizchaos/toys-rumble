#include "game/world/CWarpZone.h"

#include "game/ui/CMiniMapMarker.h"

CWarpZone::CWarpZone(u32 type) : CItem(type | TYPE), markerFlags_(0) {}

CWarpZone::~CWarpZone() {}

void CWarpZone::Load(bool background) {
    if (GetMapMarker() == NULL) {
        std::tr1::shared_ptr<CMiniMapMarker> marker(new CMiniMapMarker);
        marker->Load(CMiniMapMarker::TYPE_WARP_ZONE, "minimap_warp", background);
        SetMapMarkerEnabled(true);
        marker_ = marker;
    }
    CItem::Load(background);
}

CMiniMapMarker* CWarpZone::GetMapMarker() const {
    if ((markerFlags_ & FLAG_MARKER) != 0) {
        return marker_.get();
    }
    return NULL;
}

void CWarpZone::SetMapMarkerEnabled(bool isEnabled) {
    if (isEnabled) {
        markerFlags_ |= FLAG_MARKER;
    } else {
        markerFlags_ &= ~FLAG_MARKER;
    }
}
