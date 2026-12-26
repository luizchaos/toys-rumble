#ifndef GAME_UI_CMINIMAPMARKER_H
#define GAME_UI_CMINIMAPMARKER_H

#include "game/ui/CLayout.h"

// What the small map shows in the place of an object
class CMiniMapMarker {
public:
    enum Type {
        TYPE_WARP_ZONE = 3,
        TYPE_FACILITY = 4,
    };

    CMiniMapMarker();
    ~CMiniMapMarker();

    void Load(int type, const char* layoutName, bool background);

    int GetType() const { return type_; }
    CLayout& GetLayout() { return layout_; }
    nw4r::lyt::Pane* GetPane() const { return pane_; }

private:
    int type_;
    CLayout layout_;
    nw4r::lyt::Pane* pane_;
};

#endif
