#ifndef GAME_UI_PANERECT_H
#define GAME_UI_PANERECT_H

#include "nw4r/lyt.h"

// The place that a pane uses inside its parent. The vertical axis points up.
struct PaneRect {
    float left;
    float top;
    float right;
    float bottom;

    float GetWidth() const { return right - left; }
    float GetHeight() const { return top - bottom; }
};

PaneRect GetPaneRect(nw4r::lyt::Pane* pane);
void SetPaneRect(nw4r::lyt::Pane* pane, const PaneRect& rect);
PaneRect GetUnion(const PaneRect& a, const PaneRect& b);

#endif
