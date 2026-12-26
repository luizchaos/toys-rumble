#ifndef GAME_UI_CCOLORBTNTAGPROC_H
#define GAME_UI_CCOLORBTNTAGPROC_H

#include "nw4r/ut.h"

namespace nw4r {
namespace lyt {
class Pane;
} // namespace lyt
} // namespace nw4r

// Draws the pictures of buttons that are in a text with the colors of the buttons. In the text, the character 1 and
// then 2 come before a picture, and 1 and 1 come after it.
class CColorBtnTagProc : public nw4r::ut::TagProcessorBase<wchar_t> {
public:
    enum Button {
        BUTTON_A,
        BUTTON_B,
        BUTTON_C,
        BUTTON_Z,
        BUTTON_OTHER,
        BUTTON_COUNT,
    };

    CColorBtnTagProc() : gradationMode_(nw4r::ut::CharWriter::GRADATION_VERTICAL) {}
    virtual ~CColorBtnTagProc();

    virtual Operation Process(u16 character, Context* context);
    virtual Operation CalcRect(nw4r::ut::Rect* rect, u16 character, Context* context);

    static void Attach(nw4r::lyt::Pane* pane);
    static void SetColor(int button, nw4r::ut::Color top, nw4r::ut::Color bottom);

private:
    static CColorBtnTagProc sInstance;
    static nw4r::ut::Color sTopColors[BUTTON_COUNT];
    static nw4r::ut::Color sBottomColors[BUTTON_COUNT];

    // Those of the text around the picture
    nw4r::ut::CharWriter::GradationMode gradationMode_;
    nw4r::ut::Color topColor_;
    nw4r::ut::Color bottomColor_;
};

#endif
