#ifndef GAME_TEXT_TEXTLAYOUT_H
#define GAME_TEXT_TEXTLAYOUT_H

#include "nw4r/lyt.h"
#include "nw4r/ut.h"
#include <string>

// Breaks the lines that are wider than `width`: between two words, or inside a word that fills the whole line
std::wstring WrapText(const std::wstring& text, nw4r::ut::TextWriterBase<wchar_t>& writer, float width);

// The same, for the font and the size of a pane
std::wstring WrapText(const std::wstring& text, const nw4r::lyt::TextBox& textBox);

#endif
