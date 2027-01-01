#define MSL_INTERNAL
#include <errno.h>
#include <limits.h>
#include <msl_read.h>
#include <wctype.h>

typedef enum IntegerState {
    STATE_START = 0x01,
    STATE_CHECK_ZERO = 0x02,
    STATE_LEADING_ZERO = 0x04,
    STATE_NEED_DIGIT = 0x08,
    STATE_DIGITS = 0x10,
    STATE_FINISHED = 0x20,
    STATE_FAILED = 0x40,
} IntegerState;

#define IS_FINAL(state) ((state) & (STATE_FINISHED | STATE_FAILED))
#define IS_SUCCESS(state) ((state) & (STATE_LEADING_ZERO | STATE_DIGITS | STATE_FINISHED))
#define FETCH() (count++, (*read)(reader, 0, READ_NEXT))
#define UNFETCH(c) (*read)(reader, c, READ_UNGET)

unsigned long __wcstoul(int base, int maxWidth, wchar_t (*read)(void*, wchar_t, int), void* reader, int* readCount,
                        int* isNegative, int* isOverflow) {
    int state = STATE_START;
    int count = 0;
    int spaces = 0;
    unsigned long value = 0;
    unsigned long maxValue = 0;
    wchar_t c;

    *isNegative = *isOverflow = 0;
    if (base < 0 || base == 1 || base > 36 || maxWidth < 1) {
        state = STATE_FAILED;
    } else {
        c = FETCH();
    }
    if (base) {
        maxValue = ULONG_MAX / base;
    }

    while (count <= maxWidth && c != -1 && !IS_FINAL(state)) {
        switch (state) {
        case STATE_START:
            if (iswspace(c)) {
                c = FETCH();
                count--;
                spaces++;
                break;
            }
            if (c == L'+') {
                c = FETCH();
            } else if (c == L'-') {
                c = FETCH();
                *isNegative = 1;
            }
            state = STATE_CHECK_ZERO;
            break;

        case STATE_CHECK_ZERO:
            if (base == 0 || base == 16) {
                if (c == L'0') {
                    state = STATE_LEADING_ZERO;
                    c = FETCH();
                    break;
                }
            }
            state = STATE_NEED_DIGIT;
            break;

        case STATE_LEADING_ZERO:
            if (c == L'X' || c == L'x') {
                base = 16;
                state = STATE_NEED_DIGIT;
                c = FETCH();
                break;
            }
            if (base == 0) {
                base = 8;
            }
            state = STATE_DIGITS;
            break;

        case STATE_NEED_DIGIT:
        case STATE_DIGITS:
            if (base == 0) {
                base = 10;
            }
            if (!maxValue) {
                maxValue = ULONG_MAX / base;
            }
            if (iswdigit(c)) {
                if ((c -= L'0') >= base) {
                    if (state == STATE_DIGITS) {
                        state = STATE_FINISHED;
                    } else {
                        state = STATE_FAILED;
                    }
                    c += L'0';
                    break;
                }
            } else if (!iswalpha(c) || (toupper(c) - L'A' + 10) >= base) {
                if (state == STATE_DIGITS) {
                    state = STATE_FINISHED;
                } else {
                    state = STATE_FAILED;
                }
                break;
            } else {
                c = towupper(c) - L'A' + 10;
            }
            if (value > maxValue) {
                *isOverflow = 1;
            }
            value *= base;
            if (c > (ULONG_MAX - value)) {
                *isOverflow = 1;
            }
            value += c;
            state = STATE_DIGITS;
            c = FETCH();
            break;
        }
    }

    if (!IS_SUCCESS(state)) {
        count = 0;
        value = 0;
        *readCount = 0;
    } else {
        count--;
        *readCount = count + spaces;
    }
    UNFETCH(c);
    return value;
}

long wcstol(const wchar_t* str, wchar_t** end, int base) {
    unsigned long value;
    long result;
    int count;
    int isNegative;
    int isOverflow;
    WideStringReader reader;
    reader.next = (wchar_t*)str;
    reader.isAtEnd = 0;
    value = __wcstoul(base, INT_MAX, &__wStringRead, (void*)&reader, &count, &isNegative, &isOverflow);
    if (end) {
        *end = (wchar_t*)str + count;
    }
    if (isOverflow || (!isNegative && value > LONG_MAX) || (isNegative && value > -LONG_MIN)) {
        result = (isNegative ? -LONG_MIN : LONG_MAX);
        errno = ERANGE;
    } else {
        result = isNegative ? (long)-value : (long)value;
    }
    return result;
}
