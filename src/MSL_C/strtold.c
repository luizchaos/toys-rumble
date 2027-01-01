#define MSL_INTERNAL
#include <ctype.h>
#include <errno.h>
#include <fdlibm.h>
#include <float.h>
#include <limits.h>
#include <msl_decimal.h>
#include <msl_read.h>
#include <string.h>
#include <stdlib.h>

static inline int isNarrowSpace(int c) {
    return c < 0 || c > 0xFF ? 0 : _current_locale.ctype->classMap[c] & CTYPE_SPACE;
}

static inline int isNarrowDigit(int c) {
    return c < 0 || c > 0xFF ? 0 : _current_locale.ctype->classMap[c] & CTYPE_DIGIT;
}

static inline int isNarrowAlpha(int c) {
    return c < 0 || c > 0xFF ? 0 : _current_locale.ctype->classMap[c] & CTYPE_ALPHA;
}

static inline int isNarrowHexDigit(int c) {
    return c < 0 || c > 0xFF ? 0 : _current_locale.ctype->classMap[c] & CTYPE_HEX_DIGIT;
}

typedef enum ScanState {
    SCAN_START = 0x0001,
    SCAN_SIGNIFICANT_START = 0x0002,
    SCAN_LEADING_ZEROS = 0x0004,
    SCAN_INTEGER_DIGITS = 0x0008,
    SCAN_FRACTION_START = 0x0010,
    SCAN_FRACTION_DIGITS = 0x0020,
    SCAN_EXPONENT_START = 0x0040,
    SCAN_EXPONENT_SIGN = 0x0080,
    SCAN_EXPONENT_DIGIT_START = 0x0100,
    SCAN_EXPONENT_ZEROS = 0x0200,
    SCAN_EXPONENT_DIGITS = 0x0400,
    SCAN_FINISHED = 0x0800,
    SCAN_FAILED = 0x1000,
    SCAN_NAN = 0x2000,
    SCAN_INFINITY = 0x4000,
    SCAN_HEX = 0x8000,
} ScanState;

typedef enum HexState {
    HEX_START = 0x001,
    HEX_LEADING_ZEROS = 0x002,
    HEX_INTEGER_DIGITS = 0x004,
    HEX_FRACTION_DIGITS = 0x008,
    HEX_EXPONENT_START = 0x010,
    HEX_EXPONENT_SIGN = 0x020,
    HEX_EXPONENT_DIGIT_START = 0x040,
    HEX_EXPONENT_ZEROS = 0x080,
    HEX_EXPONENT_DIGITS = 0x100,
} HexState;

#define MAX_DIGITS 20

#define IS_FINAL(state) ((state) & (SCAN_FINISHED | SCAN_FAILED))
#define IS_SUCCESS(state)                                                                                             \
    ((state) & (SCAN_LEADING_ZEROS | SCAN_INTEGER_DIGITS | SCAN_FRACTION_DIGITS | SCAN_EXPONENT_ZEROS |               \
                SCAN_EXPONENT_DIGITS | SCAN_FINISHED))
#define IS_HEX_SUCCESS(count, state)                                                                                  \
    ((count) - 1 > 2 && ((state) & (HEX_LEADING_ZEROS | HEX_INTEGER_DIGITS | HEX_FRACTION_DIGITS |                    \
                                    HEX_EXPONENT_ZEROS | HEX_EXPONENT_DIGITS)))
#define FETCH() (count++, (*read)(reader, 0, READ_NEXT))
#define UNFETCH(c) (*read)(reader, c, READ_UNGET)

double __strtold(int maxWidth, int (*read)(void*, int, int), void* reader, int* readCount, int* isOverflow) {
    int state = SCAN_START;
    int hexState = 0;
    int count = 0;
    int spaces = 0;
    int c;
    Decimal d = {0, 0, 0, {0, ""}};
    int isNegative = 0;
    int isExponentNegative = 0;
    long exponent = 0;
    int exponentAdjust = 0;
    register double result = 0.0;
    int hasSign = 0;
    int decimalPoint = *(unsigned char*)(__lconv).decimalPoint;
    unsigned char* next;
    unsigned char mantissa[8];
    unsigned int mantissaDigits;
    unsigned long hexExponent = 0;
    int digit;
    unsigned char uch, half;
    int nibble;
    int isHexExponentNegative = 0;
    int exponentDigits = 0;
    unsigned int integerDigits = 0;

    *isOverflow = 0;
    c = FETCH();
    while (count <= maxWidth && c != -1 && !IS_FINAL(state)) {
        switch (state) {
        case SCAN_START:
            if (isNarrowSpace(c)) {
                c = FETCH();
                count--;
                spaces++;
                break;
            }
            switch (toupper(c)) {
            case '-':
                isNegative = 1;
            case '+':
                c = FETCH();
                hasSign = 1;
                break;
            case 'I':
                c = FETCH();
                state = SCAN_INFINITY;
                break;
            case 'N':
                c = FETCH();
                state = SCAN_NAN;
                break;
            default:
                state = SCAN_SIGNIFICANT_START;
                break;
            }
            break;

        case SCAN_INFINITY: {
            int i = 1;
            char model[] = "INFINITY";
            while ((i < 8) && (toupper(c) == model[i])) {
                i++;
                c = FETCH();
            }
            if ((i == 3) || (i == 8)) {
                if (isNegative) {
                    float infinity = -INFINITY;
                    result = infinity;
                } else {
                    result = INFINITY;
                }
                *readCount = spaces + i + hasSign;
                return result;
            } else {
                state = SCAN_FAILED;
            }
            break;
        }

        case SCAN_NAN: {
            int i = 1, j = 0;
            char model[] = "NAN(";
            char tag[32] = "";
            while ((i < 4) && (toupper(c) == model[i])) {
                i++;
                c = FETCH();
            }
            if ((i == 3) || (i == 4)) {
                if (i == 4) {
                    while ((j < 32) && (isNarrowDigit(c) || isNarrowAlpha(c) || (c == decimalPoint))) {
                        tag[j++] = (char)c;
                        c = FETCH();
                    }
                    if (c != ')') {
                        state = SCAN_FAILED;
                        break;
                    } else {
                        j++;
                    }
                }
                tag[j] = '\0';
                if (isNegative) {
                    result = -nan(tag);
                } else {
                    result = nan(tag);
                }
                *readCount = spaces + i + j + hasSign;
                return result;
            } else {
                state = SCAN_FAILED;
            }
            break;
        }

        case SCAN_SIGNIFICANT_START:
            if (c == decimalPoint) {
                state = SCAN_FRACTION_START;
                c = FETCH();
                break;
            }
            if (!isNarrowDigit(c)) {
                state = SCAN_FAILED;
                break;
            }
            if (c == '0') {
                c = FETCH();
                if (toupper(c) == 'X') {
                    state = SCAN_HEX;
                    hexState = HEX_START;
                } else {
                    state = SCAN_LEADING_ZEROS;
                }
                break;
            }
            state = SCAN_INTEGER_DIGITS;
            break;

        case SCAN_LEADING_ZEROS:
            if (c == '0') {
                c = FETCH();
                break;
            }
            state = SCAN_INTEGER_DIGITS;
            break;

        case SCAN_INTEGER_DIGITS:
            if (!isNarrowDigit(c)) {
                if (c == decimalPoint) {
                    state = SCAN_FRACTION_DIGITS;
                    c = FETCH();
                } else {
                    state = SCAN_EXPONENT_START;
                }
                break;
            }
            if (d.digits.length < MAX_DIGITS) {
                d.digits.text[d.digits.length++] = (unsigned char)c;
            } else {
                exponentAdjust++;
            }
            c = FETCH();
            break;

        case SCAN_FRACTION_START:
            if (!isNarrowDigit(c)) {
                state = SCAN_FAILED;
                break;
            }
            state = SCAN_FRACTION_DIGITS;
            break;

        case SCAN_FRACTION_DIGITS:
            if (!isNarrowDigit(c)) {
                state = SCAN_EXPONENT_START;
                break;
            }
            if (d.digits.length < MAX_DIGITS) {
                if (c != '0' || d.digits.length) {
                    d.digits.text[d.digits.length++] = (unsigned char)c;
                }
                exponentAdjust--;
            }
            c = FETCH();
            break;

        case SCAN_EXPONENT_START:
            if (toupper(c) == 'E') {
                state = SCAN_EXPONENT_SIGN;
                c = FETCH();
                break;
            }
            state = SCAN_FINISHED;
            break;

        case SCAN_EXPONENT_SIGN:
            if (c == '+') {
                c = FETCH();
            } else if (c == '-') {
                c = FETCH();
                isExponentNegative = 1;
            }
            state = SCAN_EXPONENT_DIGIT_START;
            break;

        case SCAN_EXPONENT_DIGIT_START:
            if (!isNarrowDigit(c)) {
                state = SCAN_FAILED;
                break;
            }
            if (c == '0') {
                state = SCAN_EXPONENT_ZEROS;
                c = FETCH();
                break;
            }
            state = SCAN_EXPONENT_DIGITS;
            break;

        case SCAN_EXPONENT_ZEROS:
            if (c == '0') {
                c = FETCH();
                break;
            }
            state = SCAN_EXPONENT_DIGITS;
            break;

        case SCAN_EXPONENT_DIGITS:
            if (!isNarrowDigit(c)) {
                state = SCAN_FINISHED;
                break;
            }
            exponent = exponent * 10 + (c - '0');
            if (exponent > DBL_MAX_10_EXP) {
                *isOverflow = 1;
            }
            c = FETCH();
            break;

        case SCAN_HEX:
            switch (hexState) {
            case HEX_START:
                memset(mantissa, 0, sizeof(mantissa));
                next = mantissa;
                mantissaDigits = (DBL_MANT_DIG + 3) / 4;
                integerDigits = 0;
                nibble = 0;
                hexState = HEX_LEADING_ZEROS;
                c = FETCH();
                break;

            case HEX_LEADING_ZEROS:
                if (c == '0') {
                    c = FETCH();
                    break;
                }
                hexState = HEX_INTEGER_DIGITS;
                break;

            case HEX_INTEGER_DIGITS:
                if (!isNarrowHexDigit(c)) {
                    if (c == decimalPoint) {
                        hexState = HEX_FRACTION_DIGITS;
                        c = FETCH();
                    } else {
                        hexState = HEX_EXPONENT_START;
                    }
                    break;
                }
                if (integerDigits < mantissaDigits) {
                    integerDigits++;
                    uch = *(next + nibble / 2);
                    digit = toupper(c);
                    if (digit >= 'A') {
                        digit = digit - 'A' + 10;
                    } else {
                        digit -= '0';
                    }
                    half = (unsigned char)digit;
                    if ((nibble % 2) != 0) {
                        uch |= half;
                    } else {
                        uch |= (unsigned char)(half << 4);
                    }
                    *(next + nibble++ / 2) = uch;
                    c = FETCH();
                } else {
                    c = FETCH();
                }
                break;

            case HEX_FRACTION_DIGITS:
                if (!isNarrowHexDigit(c)) {
                    hexState = HEX_EXPONENT_START;
                    break;
                }
                if (integerDigits < mantissaDigits) {
                    uch = *(next + nibble / 2);
                    digit = toupper(c);
                    if (digit >= 'A') {
                        digit = digit - 'A' + 10;
                    } else {
                        digit -= '0';
                    }
                    half = (unsigned char)digit;
                    if ((nibble % 2) != 0) {
                        uch |= half;
                    } else {
                        uch |= (unsigned char)(half << 4);
                    }
                    *(next + nibble++ / 2) = uch;
                    c = FETCH();
                } else {
                    c = FETCH();
                }
                break;

            case HEX_EXPONENT_START:
                if (toupper(c) == 'P') {
                    hexState = HEX_EXPONENT_SIGN;
                    exponentDigits++;
                    c = FETCH();
                } else {
                    state = SCAN_FINISHED;
                }
                break;

            case HEX_EXPONENT_SIGN:
                exponentDigits++;
                if (c == '-') {
                    isHexExponentNegative = 1;
                } else if (c != '+') {
                    c = UNFETCH(c);
                    count--;
                    exponentDigits--;
                }
                hexState = HEX_EXPONENT_DIGIT_START;
                c = FETCH();
                break;

            case HEX_EXPONENT_DIGIT_START:
                if (!isNarrowDigit(c)) {
                    state = SCAN_FAILED;
                    break;
                }
                if (c == '0') {
                    exponentDigits++;
                    hexState = HEX_EXPONENT_ZEROS;
                    c = FETCH();
                    break;
                }
                hexState = HEX_EXPONENT_DIGITS;
                break;

            case HEX_EXPONENT_ZEROS:
                if (c == '0') {
                    c = FETCH();
                    break;
                }
                hexState = HEX_EXPONENT_DIGITS;
                break;

            case HEX_EXPONENT_DIGITS:
                if (!isNarrowDigit(c)) {
                    state = SCAN_FINISHED;
                    break;
                }
                hexExponent = hexExponent * 10 + (c - '0');
                if (exponent > SHRT_MAX) {
                    *isOverflow = 1;
                }
                exponentDigits++;
                c = FETCH();
                break;
            }
            break;
        }
    }

    if (state != SCAN_HEX ? !IS_SUCCESS(state) : !IS_HEX_SUCCESS(count, hexState)) {
        count = 0;
        *readCount = 0;
    } else {
        count--;
        *readCount = count + spaces;
    }
    UNFETCH(c);

    if (hexState == 0) {
        if (isExponentNegative) {
            exponent = -exponent;
        }
        { // Without the zeros at the end
            int n = d.digits.length;
            unsigned char* last = &d.digits.text[n];
            while (n-- && *--last == '0') {
                exponentAdjust++;
            }
            d.digits.length = (unsigned char)(n + 1);
            if (d.digits.length == 0) {
                d.digits.text[d.digits.length++] = '0';
            }
        }
        if (exponent < DBL_MIN_10_EXP || exponent > DBL_MAX_10_EXP) {
            if (!*isOverflow && d.digits.text[0] == '0' && d.digits.text[1] == 0) {
                return 0.0;
            }
            *isOverflow = 1;
        }
        exponent += exponentAdjust;
        if (*isOverflow) {
            if (isExponentNegative) {
                return 0.0;
            } else {
                return isNegative ? -HUGE_VAL : HUGE_VAL;
            }
        }

        d.exponent = (short)exponent;
        result = __dec2num(&d);
        if (result != 0.0 && result < DBL_MIN) {
            *isOverflow = 1;
        } else if (result > DBL_MAX) {
            *isOverflow = 1;
            result = HUGE_VAL;
        }
        if (isNegative && IS_SUCCESS(state)) {
            result = -result;
        }
        return result;
    } else {
        unsigned int mantissaBit, bit;
        unsigned int firstBit;
        double storage;
        unsigned char* bytes = (unsigned char*)&storage;
        if (isHexExponentNegative) {
            hexExponent = -hexExponent;
        }
        hexExponent += integerDigits * 4;

        // The first bit of the mantissa is implicit
        firstBit = 0;
        while (firstBit < 4 && !(mantissa[0] & (0x80 >> firstBit))) {
            firstBit++;
            hexExponent--;
        }
        hexExponent--;
        firstBit++;
        if (firstBit) {
            unsigned char carry = 0;
            for (next = mantissa + sizeof(mantissa) - 1; next >= mantissa; next--) {
                unsigned char byte = *next;
                *next = (unsigned char)((byte << firstBit) | carry);
                carry = (unsigned char)(byte >> (8 - firstBit));
            }
        }

        memset(bytes, 0, sizeof(storage));
        bit = (64 - 52);
        for (mantissaBit = 0; mantissaBit < 52; mantissaBit += 8) {
            unsigned char byte = mantissa[mantissaBit >> 3];
            int offset;
            if (mantissaBit + 8 > 52) {
                byte &= 0xFF << (52 - mantissaBit);
            }
            offset = (bit & 7);
            bytes[bit >> 3] |= (unsigned char)(byte >> offset);
            bit += 8;
            bytes[bit >> 3] |= (unsigned char)(byte << (8 - offset));
        }

        hexExponent += exponent + 1023;
        if ((hexExponent & ~(1024 * 2 - 1))) {
            *isOverflow = 1;
            return 0.0;
        }
        hexExponent <<= 32 - 11;
        bytes[0] |= hexExponent >> 25;
        bytes[1] |= hexExponent >> 17;
        if (isNegative) {
            bytes[0] |= 0x80;
        }
        result = *(double*)bytes;
        return result;
    }
}

float strtof(const char* str, char** end) {
    float value;
    int count;
    int isOverflow;
    StringReader reader;
    reader.next = (char*)str;
    reader.isAtEnd = 0;
    value = __strtold(INT_MAX, __StringRead, &reader, &count, &isOverflow);
    if (end != NULL) {
        *end = (char*)str + count;
    }
    if (isOverflow) {
        errno = ERANGE;
    }
    return (float)value;
}
