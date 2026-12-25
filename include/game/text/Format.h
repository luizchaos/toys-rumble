#ifndef GAME_TEXT_FORMAT_H
#define GAME_TEXT_FORMAT_H

#include <string>

// Like sprintf, but the result has the size that it needs
std::string FormatString(const char* format, ...);
std::wstring FormatString(const wchar_t* format, ...);

#endif
