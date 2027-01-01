#include <ctype.h>
#include <string.h>

int stricmp(const char* lhs, const char* rhs) {
    char a, b;
    while (1) {
        a = tolower(*lhs++);
        b = tolower(*rhs++);
        if (a < b) {
            return -1;
        }
        if (a > b) {
            return 1;
        }
        if (a == 0) {
            return 0;
        }
    }
}

int strncasecmp(const char* lhs, const char* rhs, size_t n) {
    return __msl_strnicmp(lhs, rhs, n);
}
