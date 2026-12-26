#include "game/world/CFacility.h"

#include "game/ui/CMiniMapMarker.h"

CFacility::CFacility(u32 type) : CItem(type | TYPE), markerFlags_(0) {}

CFacility::~CFacility() {}

void CFacility::Load(bool background) {
    if (GetMapMarker() == NULL) {
        std::tr1::shared_ptr<CMiniMapMarker> marker(new CMiniMapMarker);
        marker->Load(CMiniMapMarker::TYPE_FACILITY, "minimap_facility", background);
        SetMapMarkerEnabled(true);
        marker_ = marker;
    }
    CItem::Load(background);
}
