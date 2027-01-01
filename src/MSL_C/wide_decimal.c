#include <wchar.h>

int wtoi(const wchar_t* str) {
    return wcstol(str, NULL, 10);
}
