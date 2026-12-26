#ifndef GAME_UI_ICOLORCONST_H
#define GAME_UI_ICOLORCONST_H

#include "nw4r/ut.h"

class CLayout;

namespace nw4r {
namespace lyt {

class Pane;

} // namespace lyt
} // namespace nw4r

// Which color. Those of the texts have a top and a bottom, and those of the types have one for each corner.
enum ColorIndex {
    COLOR_NAME_NORMAL,
    COLOR_NAME_DEAD,
    COLOR_NAME_PREFIXED,
    COLOR_NAME_RARE,
    COLOR_NAME_MINE,
    COLOR_NAME_OTHER_PLAYER,
    COLOR_BUTTONS, // One for each button of CColorBtnTagProc
    COLOR_TYPES = 11,
    COLOR_COUNT = 29,
};

// The colors that the whole game uses, like the ones of the types of the toys. They come from a layout.
class IColorConst {
public:
    virtual nw4r::ut::Color GetTextColor(int index, int end) const = 0;
    virtual nw4r::ut::Color GetVertexColor(int index, int end) const = 0;
    virtual bool SetTextColor(nw4r::lyt::Pane* pane, int index, int mode) const = 0;
    virtual bool SetTextColor(CLayout* layout, const char* paneName, int index, int mode) const = 0;
    virtual bool SetVertexColor(nw4r::lyt::Pane* pane, int index, int mode) const = 0;
    virtual bool SetVertexColor(CLayout* layout, const char* paneName, int index, int mode) const = 0;
};

void CreateColorConst(bool background);
void FreeColorConst();
IColorConst* GetColorConst();

#endif
