#include "game/ui/PaneRect.h"

#include <algorithm>

using nw4r::lyt::Pane;
using nw4r::lyt::Size;
using nw4r::math::VEC3;

PaneRect GetPaneRect(Pane* pane) {
    const VEC3 position(pane->GetTranslate());
    PaneRect rect;
    const Size size(pane->GetSize());

    switch (pane->GetBasePositionH()) {
        case 0:
            rect.left = position.x;
            break;
        case 1:
            rect.left = position.x - size.width / 2.0f;
            break;
        case 2:
            rect.left = position.x - size.width;
            break;
    }
    rect.right = rect.left + size.width;

    switch (pane->GetBasePositionV()) {
        case 2:
            rect.bottom = position.y;
            break;
        case 1:
            rect.bottom = position.y - size.height / 2.0f;
            break;
        case 0:
            rect.bottom = position.y - size.height;
            break;
    }
    rect.top = rect.bottom + size.height;
    return rect;
}

void SetPaneRect(Pane* pane, const PaneRect& rect) {
    VEC3 position = pane->GetTranslate();

    switch (pane->GetBasePositionH()) {
        case 0:
            position.x = rect.left;
            break;
        case 1:
            position.x = rect.left + rect.GetWidth() / 2.0f;
            break;
        case 2:
            position.x = rect.left + rect.GetWidth();
            break;
    }

    switch (pane->GetBasePositionV()) {
        case 2:
            position.y = rect.bottom;
            break;
        case 1:
            position.y = rect.bottom + rect.GetHeight() / 2.0f;
            break;
        case 0:
            position.y = rect.bottom + rect.GetHeight();
            break;
    }

    pane->SetTranslate(position);
    pane->SetSize(Size(rect.GetWidth(), rect.GetHeight()));
}

PaneRect GetUnion(const PaneRect& a, const PaneRect& b) {
    PaneRect rect;
    rect.left = std::min(a.left, b.left);
    rect.right = std::max(a.right, b.right);
    rect.bottom = std::min(a.bottom, b.bottom);
    rect.top = std::max(a.top, b.top);
    return rect;
}
