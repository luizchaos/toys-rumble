#ifndef GAME_UI_ICOLORCONST_H
#define GAME_UI_ICOLORCONST_H

#include "nw4r/ut.h"

class CLayout;

namespace nw4r {
namespace lyt {

class Pane;

} // namespace lyt
} // namespace nw4r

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

IColorConst* GetColorConst();

#endif
