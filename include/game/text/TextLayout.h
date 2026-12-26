#ifndef GAME_TEXT_TEXTLAYOUT_H
#define GAME_TEXT_TEXTLAYOUT_H

#include "nw4r/lyt.h"
#include <string>

// Breaks the lines that do not fit in the pane
std::wstring WrapText(const std::wstring& text, const nw4r::lyt::TextBox& textBox);

#endif
