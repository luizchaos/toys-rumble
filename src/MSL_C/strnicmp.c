#include <ctype.h>
#include <string.h>

int __msl_strnicmp(const char* lhs, const char* rhs, int n) {
    int i;
    char a;
    char b;
    for (i = 0; i < n; i++) {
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
    return 0;
}
