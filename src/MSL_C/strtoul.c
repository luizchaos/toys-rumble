#define MSL_INTERNAL
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <msl_read.h>
#include <stdlib.h>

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

unsigned long __strtoul(int base, int maxWidth, int (*read)(void*, int, int), void* reader, int* readCount,
                        int* isNegative, int* isOverflow) {
    int state = STATE_START;
    int count = 0;
    int spaces = 0;
    unsigned long value = 0;
    unsigned long maxValue = 0;
    int c;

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
            if (isspace(c)) {
                c = FETCH();
                count--;
                spaces++;
                break;
            }
            if (c == '+') {
                c = FETCH();
            } else if (c == '-') {
                c = FETCH();
                *isNegative = 1;
            }
            state = STATE_CHECK_ZERO;
            break;

        case STATE_CHECK_ZERO:
            if (base == 0 || base == 16) {
                if (c == '0') {
                    state = STATE_LEADING_ZERO;
                    c = FETCH();
                    break;
                }
            }
            state = STATE_NEED_DIGIT;
            break;

        case STATE_LEADING_ZERO:
            if (c == 'X' || c == 'x') {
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
            if (isdigit(c)) {
                if ((c -= '0') >= base) {
                    if (state == STATE_DIGITS) {
                        state = STATE_FINISHED;
                    } else {
                        state = STATE_FAILED;
                    }
                    c += '0';
                    break;
                }
            } else if (!isalpha(c) || (toupper(c) - 'A' + 10) >= base) {
                if (state == STATE_DIGITS) {
                    state = STATE_FINISHED;
                } else {
                    state = STATE_FAILED;
                }
                break;
            } else {
                c = toupper(c) - 'A' + 10;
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

unsigned long strtoul(const char* str, char** end, int base) {
    unsigned long value;
    int count;
    int isNegative;
    int isOverflow;
    StringReader reader;
    reader.next = (char*)str;
    reader.isAtEnd = 0;
    value = __strtoul(base, INT_MAX, &__StringRead, (void*)&reader, &count, &isNegative, &isOverflow);
    if (end) {
        *end = (char*)str + count;
    }
    if (isOverflow) {
        value = ULONG_MAX;
        errno = ERANGE;
    } else {
        value = isNegative ? -value : value;
    }
    return value;
}

long strtol(const char* str, char** end, int base) {
    unsigned long value;
    long result;
    int count;
    int isNegative;
    int isOverflow;
    StringReader reader;
    reader.next = (char*)str;
    reader.isAtEnd = 0;
    value = __strtoul(base, INT_MAX, &__StringRead, (void*)&reader, &count, &isNegative, &isOverflow);
    if (end) {
        *end = (char*)str + count;
    }
    if (isOverflow || (!isNegative && value > LONG_MAX) || (isNegative && value > -LONG_MIN)) {
        result = (isNegative ? -LONG_MIN : LONG_MAX);
        errno = ERANGE;
    } else {
        result = isNegative ? (long)-value : (long)value;
    }
    return result;
}

int atoi(const char* str) {
    return strtol(str, NULL, 10);
}
