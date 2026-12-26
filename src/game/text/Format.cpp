#include "game/text/Format.h"
#include <stdio.h>
#include <wchar.h>

int FormatStringV(std::string& result, const char* format, va_list args) {
    va_list copy;
    va_copy(copy, args);
    const int length = __count_printf(format, copy);
    if (length >= 0) {
        result.resize(length);
        va_copy(copy, args);
        vsnprintf(const_cast<char*>(result.c_str()), result.size() + 1, format, copy);
    }
    return length;
}

int FormatStringV(std::wstring& result, const wchar_t* format, va_list args) {
    va_list copy;
    va_copy(copy, args);
    const int length = __count_wprintf(format, copy);
    if (length >= 0) {
        result.resize(length);
        va_copy(copy, args);
        vswprintf(const_cast<wchar_t*>(result.c_str()), result.size() + 1, format, copy);
    }
    return length;
}
