#ifndef GAME_TEXT_FORMAT_H
#define GAME_TEXT_FORMAT_H

#include <stdarg.h>
#include <string>

// Return the length of the text, or a negative number for an error, which leaves `result` as it was
int FormatStringV(std::string& result, const char* format, va_list args);
int FormatStringV(std::wstring& result, const wchar_t* format, va_list args);

// Like sprintf, but the result has the size that it needs
template <typename C> std::basic_string<C> FormatString(const C* format, ...) {
    std::basic_string<C> result;
    va_list args;
    va_start(args, format);
    FormatStringV(result, format, args);
    va_end(args);
    return result;
}

#endif
