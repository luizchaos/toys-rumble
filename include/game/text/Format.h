#ifndef GAME_TEXT_FORMAT_H
#define GAME_TEXT_FORMAT_H

#include <stdarg.h>
#include <string>

// Like sprintf, but the result has the size that it needs
std::string FormatString(const char* format, ...);
std::wstring FormatString(const wchar_t* format, ...);

// Return the length of the text, or a negative number for an error, which leaves `result` as it was
int FormatStringV(std::string& result, const char* format, va_list args);
int FormatStringV(std::wstring& result, const wchar_t* format, va_list args);

#endif
