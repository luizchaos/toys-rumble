// The formatted text, as wide characters

#include "ctype.h"
#include "msl_decimal.h"
#include "stdarg.h"
#include "stdlib.h"
#include "string.h"
#include "wchar.h"
#include "wctype.h"

size_t mbstowcs(wchar_t* dst, const char* src, size_t n);
int mbtowc(wchar_t* dst, const char* src, size_t n);
int vswprintf(wchar_t* str, size_t size, const wchar_t* format, va_list args);

#pragma exceptions on
enum Justification {
    JUSTIFY_LEFT,
    JUSTIFY_RIGHT,
    JUSTIFY_ZERO_FILL,
};

enum SignMode {
    SIGN_ONLY_MINUS,
    SIGN_ALWAYS,
    SIGN_SPACE,
};

enum ArgumentSize {
    SIZE_NORMAL,
    SIZE_CHAR,
    SIZE_SHORT,
    SIZE_LONG,
    SIZE_LONG_LONG,
    SIZE_WIDE_CHAR,
    SIZE_INTMAX,
    SIZE_SIZE_T,
    SIZE_PTRDIFF,
    SIZE_LONG_DOUBLE,
};

#define MAX_LENGTH 509
#define BUFFER_SIZE 512
#define EXPONENT_BITS 11
#define INVALID_TYPE 0xFFFF

typedef long long intmax_t;

// What is between a `%` and the letter of the type
typedef struct Conversion {
    unsigned char justification;
    unsigned char sign;
    unsigned char hasPrecision;
    unsigned char isAlternate;
    unsigned char size;
    wchar_t type;
    int width;
    int precision;
    int argumentIndex; // From 1, or 0 when the arguments are in order
    union {
        long s32Value;
        unsigned long u32Value;
        long long s64Value;
        unsigned long long u64Value;
        long double real;
        char* string;
        wchar_t* wideString;
        void* pointer;
    } argument;
    const wchar_t* rangeStart;
    const wchar_t* rangeEnd;
} Conversion;

typedef struct StringWriter {
    wchar_t* string;
    size_t capacity;
    size_t length;
} StringWriter;

static inline long double absolute(long double x) {
    return __fabs((double)x);
}

static int ignoreCustom(const wchar_t* start, const wchar_t* end, unsigned long value, wchar_t* buffer,
                        size_t capacity) {
    return 0;
}

int (*__wprintf_custom_format)(const wchar_t*, const wchar_t*, unsigned long, wchar_t*, size_t) = ignoreCustom;

static const wchar_t* parseConversion(const wchar_t* text, va_list* args, Conversion* result) {
    Conversion conversion;
    const wchar_t* p = text;
    wchar_t c;
    int isFound;
    conversion.justification = JUSTIFY_RIGHT;
    conversion.sign = SIGN_ONLY_MINUS;
    conversion.hasPrecision = 0;
    conversion.isAlternate = 0;
    conversion.size = SIZE_NORMAL;
    conversion.width = 0;
    conversion.precision = 0;
    conversion.argumentIndex = 0;
    memset(&conversion.argument, 0, sizeof(conversion.argument));
    conversion.rangeEnd = NULL;
    conversion.rangeStart = NULL;

    if ((c = *++p) == L'%') {
        conversion.type = c;
        *result = conversion;
        return ((const wchar_t*)p + 1);
    }
    if (isdigit(c) && p[1] == '$') {
        conversion.argumentIndex = c - '0';
        p += 2;
        c = *p;
    }

    for (;;) {
        isFound = 1;
        switch (c) {
        case L'-':
            conversion.justification = JUSTIFY_LEFT;
            break;
        case L'+':
            conversion.sign = SIGN_ALWAYS;
            break;
        case L' ':
            if (conversion.sign != SIGN_ALWAYS) {
                conversion.sign = SIGN_SPACE;
            }
            break;
        case L'#':
            conversion.isAlternate = 1;
            break;
        case L'0':
            if (conversion.justification != JUSTIFY_LEFT) {
                conversion.justification = JUSTIFY_ZERO_FILL;
            }
            break;
        default:
            isFound = 0;
            break;
        }
        if (isFound) {
            c = *++p;
        } else {
            break;
        }
    }

    if (c == L'*') {
        if ((conversion.width = va_arg(*args, int)) < 0) {
            conversion.justification = JUSTIFY_LEFT;
            conversion.width = -conversion.width;
        }
        c = *++p;
    } else {
        while (iswdigit(c)) {
            conversion.width = (conversion.width * 10) + (c - L'0');
            c = *++p;
        }
    }
    if (conversion.width > MAX_LENGTH) {
        conversion.type = INVALID_TYPE;
        *result = conversion;
        return ((const wchar_t*)p + 1);
    }

    if (c == L'.') {
        conversion.hasPrecision = 1;
        if ((c = *++p) == L'*') {
            if ((conversion.precision = va_arg(*args, int)) < 0) {
                conversion.hasPrecision = 0;
            }
            c = *++p;
        } else {
            while (iswdigit(c)) {
                conversion.precision = (conversion.precision * 10) + (c - L'0');
                c = *++p;
            }
        }
    }

    isFound = 1;
    switch (c) {
    case L'h':
        conversion.size = SIZE_SHORT;
        if (p[1] == L'h') {
            conversion.size = SIZE_CHAR;
            c = *++p;
        }
        break;
    case L'l':
        conversion.size = SIZE_LONG;
        if (p[1] == L'l') {
            conversion.size = SIZE_LONG_LONG;
            c = *++p;
        }
        break;
    case L'L':
        conversion.size = SIZE_LONG_DOUBLE;
        break;
    case L'j':
        conversion.size = SIZE_INTMAX;
        break;
    case L't':
        conversion.size = SIZE_PTRDIFF;
        break;
    case L'z':
        conversion.size = SIZE_SIZE_T;
        break;
    default:
        isFound = 0;
        break;
    }
    if (isFound) {
        c = *++p;
    }

    conversion.type = c;
    switch (c) {
    case L'd':
    case L'i':
    case L'u':
    case L'o':
    case L'x':
    case L'X':
        if (conversion.size == SIZE_LONG_DOUBLE) {
            conversion.size = SIZE_LONG_LONG;
        }
        if (!conversion.hasPrecision) {
            conversion.precision = 1;
        } else if (conversion.justification == JUSTIFY_ZERO_FILL) {
            conversion.justification = JUSTIFY_RIGHT;
        }
        break;

    case L'f':
    case L'F':
        if (conversion.size == SIZE_SHORT || conversion.size == SIZE_INTMAX || conversion.size == SIZE_SIZE_T ||
            conversion.size == SIZE_PTRDIFF || conversion.size == SIZE_LONG_LONG) {
            conversion.type = INVALID_TYPE;
            break;
        }
        if (!conversion.hasPrecision) {
            conversion.precision = 6;
        }
        break;

    case L'a':
    case L'A':
        if (!conversion.hasPrecision) {
            conversion.precision = 13;
        }
        if (conversion.size == SIZE_SHORT || conversion.size == SIZE_INTMAX || conversion.size == SIZE_SIZE_T ||
            conversion.size == SIZE_PTRDIFF || conversion.size == SIZE_LONG_LONG || conversion.size == SIZE_CHAR) {
            conversion.type = INVALID_TYPE;
        }
        break;

    case L'g':
    case L'G':
        if (!conversion.precision) {
            conversion.precision = 1;
        }
    case L'e':
    case L'E':
        if (conversion.size == SIZE_SHORT || conversion.size == SIZE_INTMAX || conversion.size == SIZE_SIZE_T ||
            conversion.size == SIZE_PTRDIFF || conversion.size == SIZE_LONG_LONG || conversion.size == SIZE_CHAR) {
            conversion.type = INVALID_TYPE;
            break;
        }
        if (!conversion.hasPrecision) {
            conversion.precision = 6;
        }
        break;

    case L'p':
        conversion.size = SIZE_LONG;
        conversion.isAlternate = 1;
        conversion.type = L'x';
        conversion.precision = 8;
        break;

    case L'c':
        if (conversion.size == SIZE_LONG) {
            conversion.size = SIZE_WIDE_CHAR;
        } else {
            if (conversion.hasPrecision || conversion.size != SIZE_NORMAL) {
                conversion.type = INVALID_TYPE;
            }
        }
        break;

    case L'S':
    case L's':
        if (conversion.size == SIZE_LONG) {
            conversion.size = SIZE_WIDE_CHAR;
        } else {
            if (conversion.size != SIZE_NORMAL) {
                conversion.type = INVALID_TYPE;
            }
        }
        break;

    case L'n':
        if (conversion.size == SIZE_LONG_DOUBLE) {
            conversion.size = SIZE_LONG_LONG;
        }
        break;
    case L'(':
        conversion.rangeStart = p;
        do {
            ++p;
        } while (*p != L')');
        conversion.rangeEnd = p;
        break;
    case L'[':
        conversion.rangeStart = p;
        do {
            ++p;
        } while (*p != L']');
        conversion.rangeEnd = p;
        break;
    case L'<':
        conversion.rangeStart = p;
        do {
            ++p;
        } while (*p != L'>');
        conversion.rangeEnd = p;
        break;
    case L'{':
        conversion.rangeStart = p;
        do {
            ++p;
        } while (*p != L'}');
        conversion.rangeEnd = p;
        break;
    default:
        conversion.type = INVALID_TYPE;
        break;
    }
    *result = conversion;
    return ((const wchar_t*)p + 1);
}

static wchar_t* convertLong(long number, wchar_t* end, Conversion conversion) {
    unsigned long rest, base;
    wchar_t* p;
    int digit, digits;
    int isNegative = 0;
    rest = number;
    isNegative = 0;
    p = end;
    *--p = 0;
    digits = 0;
    if (!number && !conversion.precision && !(conversion.isAlternate && conversion.type == L'o')) {
        return p;
    }

    switch (conversion.type) {
    case L'd':
    case L'i':
        base = 10;
        if (number < 0) {
            if (number != 0x80000000) {
                rest = -number;
            }
            isNegative = 1;
        }
        break;
    case L'o':
        base = 8;
        conversion.sign = SIGN_ONLY_MINUS;
        break;
    case L'u':
        base = 10;
        conversion.sign = SIGN_ONLY_MINUS;
        break;
    case L'x':
    case L'X':
        base = 16;
        conversion.sign = SIGN_ONLY_MINUS;
        break;
    }

    do {
        digit = rest % base;
        rest /= base;
        if (digit < 10) {
            digit += L'0';
        } else {
            digit -= 10;
            if (conversion.type == L'x') {
                digit += L'a';
            } else {
                digit += L'A';
            }
        }
        *--p = digit;
        ++digits;
    } while (rest != 0);

    if (base == 8 && conversion.isAlternate && *p != L'0') {
        *--p = L'0';
        ++digits;
    }
    if (conversion.justification == JUSTIFY_ZERO_FILL) {
        conversion.precision = conversion.width;
        if (isNegative || conversion.sign != SIGN_ONLY_MINUS) {
            --conversion.precision;
        }
        if (base == 16 && conversion.isAlternate) {
            conversion.precision -= 2;
        }
    }
    if (end - p + conversion.precision > MAX_LENGTH) {
        return 0;
    }
    while (digits < conversion.precision) {
        *--p = L'0';
        ++digits;
    }
    if (base == 16 && conversion.isAlternate) {
        *--p = conversion.type;
        *--p = L'0';
    }
    if (isNegative) {
        *--p = L'-';
    } else if (conversion.sign == SIGN_ALWAYS) {
        *--p = L'+';
    } else if (conversion.sign == SIGN_SPACE) {
        *--p = L' ';
    }
    return p;
}

static wchar_t* convertLongLong(long long number, wchar_t* end, Conversion conversion) {
    unsigned long long rest, base;
    wchar_t* p;
    int digit, digits;
    int isNegative = 0;
    rest = number;
    isNegative = 0;
    p = end;
    *--p = 0;
    digits = 0;
    if (!number && !conversion.precision && !(conversion.isAlternate && conversion.type == L'o')) {
        return p;
    }

    switch (conversion.type) {
    case L'd':
    case L'i':
        base = 10;
        if (number < 0) {
            if (number != 0x8000000000000000) {
                rest = -number;
            }
            isNegative = 1;
        }
        break;
    case L'o':
        base = 8;
        conversion.sign = SIGN_ONLY_MINUS;
        break;
    case L'u':
        base = 10;
        conversion.sign = SIGN_ONLY_MINUS;
        break;
    case L'x':
    case L'X':
        base = 16;
        conversion.sign = SIGN_ONLY_MINUS;
        break;
    }

    do {
        digit = rest % base;
        rest /= base;
        if (digit < 10) {
            digit += L'0';
        } else {
            digit -= 10;
            if (conversion.type == L'x') {
                digit += L'a';
            } else {
                digit += L'A';
            }
        }
        *--p = digit;
        ++digits;
    } while (rest != 0);

    if (base == 8 && conversion.isAlternate && *p != L'0') {
        *--p = L'0';
        ++digits;
    }
    if (conversion.justification == JUSTIFY_ZERO_FILL) {
        conversion.precision = conversion.width;
        if (isNegative || conversion.sign != SIGN_ONLY_MINUS) {
            --conversion.precision;
        }
        if (base == 16 && conversion.isAlternate) {
            conversion.precision -= 2;
        }
    }
    if (end - p + conversion.precision > MAX_LENGTH) {
        return 0;
    }
    while (digits < conversion.precision) {
        *--p = L'0';
        ++digits;
    }
    if (base == 16 && conversion.isAlternate) {
        *--p = conversion.type;
        *--p = L'0';
    }
    if (isNegative) {
        *--p = L'-';
    } else if (conversion.sign == SIGN_ALWAYS) {
        *--p = L'+';
    } else if (conversion.sign == SIGN_SPACE) {
        *--p = L' ';
    }
    return p;
}

static wchar_t* convertHexFloat(long double number, wchar_t* end, Conversion conversion) {
    wchar_t* p;
    unsigned char* bytes;
    unsigned char digit;
    long double copy;
    int exponentBits, exponentMask;
    unsigned int biased;
    long exponent;
    Conversion exponentConversion;
    int digitsLeft;
    int bit;
    DecimalFormat format;
    Decimal decimal;
    int decimalPoint;
    decimalPoint = *(unsigned char*)(__lconv).decimalPoint;
    p = end;
    copy = number;
    if (conversion.precision > MAX_LENGTH) {
        return 0;
    }
    format.style = (char)0;
    format.digits = 0x20;
    __num2dec(&format, number, &decimal);
    if (absolute(number) == 0.0) {
        p = end - 6;
        wcscpy(p, L"0x0p0");
        return p;
    }
    if (*decimal.digits.text == 'I') {
        if (decimal.sign) {
            p = end - 5;
            if (conversion.type == L'A') {
                wcscpy(p, L"-INF");
            } else {
                wcscpy(p, L"-inf");
            }
        } else {
            p = end - 4;
            if (conversion.type == L'A') {
                wcscpy(p, L"INF");
            } else {
                wcscpy(p, L"inf");
            }
        }
        return p;
    } else if (*decimal.digits.text == 'N') {
        if (decimal.sign) {
            p = end - 5;
            if (conversion.type == L'A') {
                wcscpy(p, L"-NAN");
            } else {
                wcscpy(p, L"-nan");
            }
        } else {
            p = end - 4;
            if (conversion.type == L'A') {
                wcscpy(p, L"NAN");
            } else {
                wcscpy(p, L"nan");
            }
        }
        return p;
    }

    exponentConversion.justification = JUSTIFY_RIGHT;
    exponentConversion.sign = SIGN_ALWAYS;
    exponentConversion.hasPrecision = 0;
    exponentConversion.isAlternate = 0;
    exponentConversion.size = SIZE_NORMAL;
    exponentConversion.width = 0;
    exponentConversion.precision = 1;
    exponentConversion.type = L'd';
    exponentBits = EXPONENT_BITS;
    exponentMask = 0x7FF;
    biased = ((unsigned char*)&number)[0] << 25;
    biased |= ((unsigned char*)&number)[1] << 17;
    biased = (biased >> (32 - exponentBits)) & exponentMask;
    exponent = biased - 0x3FF;
    p = convertLong(exponent, end, exponentConversion);
    if (conversion.type == L'a') {
        *--p = L'p';
    } else {
        *--p = L'P';
    }

    bytes = (unsigned char*)&number;
    bit = (1 + exponentBits + conversion.precision * 4) - 1;
    for (digitsLeft = conversion.precision; digitsLeft >= 1; digitsLeft--) {
        if (bit < 64) {
            int i;
            i = bit >> 3;
            digit = (*(bytes + i)) >> (7 - (bit & 7));
            if ((bit & ~7) != ((bit - 4) & ~7)) { // The digit is in two bytes
                digit |= ((*(bytes + (i - 1))) << 8) >> (7 - ((bit) & 7));
            }
            if ((digit &= 0xF) < 10) {
                digit += L'0';
            } else if (conversion.type == L'a') {
                digit += L'a' - 10;
            } else {
                digit += L'A' - 10;
            }
        } else {
            digit = L'0';
        }
        *--p = digit;
        bit -= 4;
    }
    if (conversion.precision || conversion.isAlternate) {
        *--p = decimalPoint;
    }
    *--p = L'1';
    if (conversion.type == L'a') {
        *--p = L'x';
    } else {
        *--p = L'X';
    }
    *--p = L'0';
    if (decimal.sign) {
        *--p = L'-';
    } else if (conversion.sign == SIGN_ALWAYS) {
        *--p = L'+';
    } else if (conversion.sign == SIGN_SPACE) {
        *--p = L' ';
    }
    return p;
}

static void roundDecimal(Decimal* decimal, int length) {
    char c;
    char* p;
    int carry;
    if (length < 0) {
    zero:
        decimal->exponent = 0;
        decimal->digits.length = 1;
        *decimal->digits.text = '0';
        return;
    }
    if (length >= decimal->digits.length) {
        return;
    }

    p = (char*)decimal->digits.text + length + 1;
    c = *--p - L'0';
    if (c == 5) { // The halves go to the even digit
        char* last = &((char*)decimal->digits.text)[decimal->digits.length];
        while (--last > p && *last == '0') {
        }
        carry = (last == p) ? p[-1] & 1 : 1;
    } else {
        carry = (c > 5);
    }
    while (length != 0) {
        c = *--p - L'0' + carry;
        if ((carry = (c > 9)) != 0 || c == 0) {
            --length;
        } else {
            *p = c + L'0';
            break;
        }
    }
    if (carry != 0) {
        decimal->exponent += 1;
        decimal->digits.length = 1;
        *decimal->digits.text = '1';
        return;
    } else if (length == 0) {
        goto zero;
    }
    decimal->digits.length = length;
}

static wchar_t* convertFloat(long double number, wchar_t* end, Conversion conversion) {
    Decimal decimal;
    DecimalFormat format;
    char* p;
    wchar_t* result;
    char* from;
    char buffer[BUFFER_SIZE];
    int n, digits, sign;
    int integerDigits, fractionDigits;
    int decimalPoint;
    decimalPoint = *(unsigned char*)__lconv.decimalPoint;
    if (conversion.precision > MAX_LENGTH) {
        return 0;
    }
    format.style = 0;
    format.digits = 0x20;
    __num2dec(&format, number, &decimal);
    p = (char*)decimal.digits.text + decimal.digits.length;
    while (decimal.digits.length > 1 && *--p == '0') {
        --decimal.digits.length;
        ++decimal.exponent;
    }

    switch (*decimal.digits.text) {
    case '0':
        decimal.exponent = 0;
        break;
    case 'I':
        if (number < 0) {
            result = end - 5;
            if (iswupper(conversion.type)) {
                wcscpy(result, L"-INF");
            } else {
                wcscpy(result, L"-inf");
            }
        } else {
            result = end - 4;
            if (iswupper(conversion.type)) {
                wcscpy(result, L"INF");
            } else {
                wcscpy(result, L"inf");
            }
        }
        return result;
    case 'N':
        if (decimal.sign) {
            result = end - 5;
            if (iswupper(conversion.type)) {
                wcscpy(result, L"-NAN");
            } else {
                wcscpy(result, L"-nan");
            }
        } else {
            result = end - 4;
            if (iswupper(conversion.type)) {
                wcscpy(result, L"NAN");
            } else {
                wcscpy(result, L"nan");
            }
        }
        return result;
    }

    decimal.exponent += decimal.digits.length - 1;
    p = buffer + BUFFER_SIZE;
    *--p = 0;
    switch (conversion.type) {
    case L'g':
    case L'G':
        if (decimal.digits.length > conversion.precision) {
            roundDecimal(&decimal, conversion.precision);
        }
        if (decimal.exponent < -4 || decimal.exponent >= conversion.precision) {
            if (conversion.isAlternate) {
                --conversion.precision;
            } else {
                conversion.precision = decimal.digits.length - 1;
            }
            if (conversion.type == L'g') {
                conversion.type = L'e';
            } else {
                conversion.type = L'E';
            }
            goto withExponent;
        }
        if (conversion.isAlternate) {
            conversion.precision -= decimal.exponent + 1;
        } else {
            if ((conversion.precision = decimal.digits.length - (decimal.exponent + 1)) < 0) {
                conversion.precision = 0;
            }
        }
        goto withoutExponent;

    case L'e':
    case L'E':
    withExponent:
        if (decimal.digits.length > conversion.precision + 1) {
            roundDecimal(&decimal, conversion.precision + 1);
        }
        n = decimal.exponent;
        sign = '+';
        if (n < 0) {
            n = -n;
            sign = '-';
        }
        for (digits = 0; n || digits < 2; ++digits) {
            *--p = n % 10 + '0';
            n /= 10;
        }
        *--p = sign;
        *--p = conversion.type;
        if (buffer - p + conversion.precision > MAX_LENGTH) {
            return 0;
        }
        if (decimal.digits.length < conversion.precision + 1) {
            for (n = conversion.precision + 1 - decimal.digits.length + 1; --n;) {
                *--p = '0';
            }
        }
        for (n = decimal.digits.length, from = (char*)decimal.digits.text + decimal.digits.length; --n;) {
            *--p = *--from;
        }
        if (conversion.precision || conversion.isAlternate) {
            *--p = decimalPoint;
        }
        *--p = *decimal.digits.text;
        if (decimal.sign) {
            *--p = '-';
        } else if (conversion.sign == SIGN_ALWAYS) {
            *--p = '+';
        } else if (conversion.sign == SIGN_SPACE) {
            *--p = ' ';
        }
        break;

    case L'f':
    case L'F':
    withoutExponent:
        if ((fractionDigits = -decimal.exponent + decimal.digits.length - 1) < 0) {
            fractionDigits = 0;
        }
        if (fractionDigits > conversion.precision) {
            roundDecimal(&decimal, decimal.digits.length - (fractionDigits - conversion.precision));
            if ((fractionDigits = -decimal.exponent + decimal.digits.length - 1) < 0) {
                fractionDigits = 0;
            }
        }
        if ((integerDigits = decimal.exponent + 1) < 0) {
            integerDigits = 0;
        }
        if (integerDigits + fractionDigits > MAX_LENGTH) {
            return 0;
        }

        from = (char*)decimal.digits.text + decimal.digits.length;
        for (digits = 0; digits < (conversion.precision - fractionDigits); ++digits) {
            *--p = '0';
        }
        for (digits = 0; digits < fractionDigits && digits < decimal.digits.length; ++digits) {
            *--p = *--from;
        }
        for (; digits < fractionDigits; ++digits) {
            *--p = '0';
        }
        if (conversion.precision || conversion.isAlternate) {
            *--p = decimalPoint;
        }
        if (integerDigits) {
            for (digits = 0; digits < integerDigits - decimal.digits.length; ++digits) {
                *--p = '0';
            }
            for (; digits < integerDigits; ++digits) {
                *--p = *--from;
            }
        } else {
            *--p = '0';
        }
        if (decimal.sign) {
            *--p = '-';
        } else if (conversion.sign == SIGN_ALWAYS) {
            *--p = '+';
        } else if (conversion.sign == SIGN_SPACE) {
            *--p = ' ';
        }
        break;
    }
    result = end - strlen(p) - 1;
    mbstowcs(result, p, strlen(p));
    return result;
}

int __wpformatter(void* (*write)(void*, const wchar_t*, size_t), void* writer, const wchar_t* text, va_list args) {
    int count, written, width;
    const wchar_t* next;
    const wchar_t* start;
    Conversion conversion;
    long number;
    long long longNumber;
    long double real;
    wchar_t buffer[BUFFER_SIZE];
    wchar_t* p;
    wchar_t* terminator;
    char* narrowTerminator;
    wchar_t fill = L' ';
    char* narrow;
    Conversion arguments[9];
    int i;
    Conversion* indexed;
    int argumentCount = 0;

    next = text;
    written = 0;
    memset(arguments, 0, sizeof(arguments));
    if (wcschr(text, L'$')) { // The arguments have indices: finds their types, and reads all of them
        while (*next) {
            if (!(start = wcschr(next, L'%'))) {
                break;
            }
            next = parseConversion(start, NULL, &conversion);
            if (1 <= conversion.argumentIndex && conversion.argumentIndex <= 9) {
                arguments[conversion.argumentIndex - 1] = conversion;
            }
            if (argumentCount < conversion.argumentIndex) {
                argumentCount = conversion.argumentIndex;
            }
        }
        next = text;
        for (i = 1; i <= argumentCount; ++i) {
            indexed = &arguments[i - 1];
            switch (indexed->type) {
            case L'd':
            case L'i':
                if (indexed->size == SIZE_LONG) {
                    indexed->argument.s32Value = va_arg(args, long);
                } else if (indexed->size == SIZE_LONG_LONG) {
                    indexed->argument.s64Value = va_arg(args, long long);
                } else if (indexed->size == SIZE_INTMAX) {
                    indexed->argument.s64Value = va_arg(args, intmax_t);
                } else if (indexed->size == SIZE_SIZE_T) {
                    indexed->argument.s32Value = va_arg(args, size_t);
                } else if (indexed->size == SIZE_PTRDIFF) {
                    indexed->argument.s32Value = va_arg(args, ptrdiff_t);
                } else {
                    indexed->argument.s32Value = va_arg(args, int);
                }
                break;
            case L'o':
            case L'u':
            case L'x':
            case L'X':
                if (indexed->size == SIZE_LONG) {
                    indexed->argument.u32Value = va_arg(args, unsigned long);
                } else if (indexed->size == SIZE_LONG_LONG) {
                    indexed->argument.u64Value = va_arg(args, unsigned long long);
                } else if (indexed->size == SIZE_INTMAX) {
                    indexed->argument.u64Value = va_arg(args, intmax_t);
                } else if (indexed->size == SIZE_SIZE_T) {
                    indexed->argument.u32Value = va_arg(args, size_t);
                } else if (indexed->size == SIZE_PTRDIFF) {
                    indexed->argument.u32Value = va_arg(args, ptrdiff_t);
                } else {
                    indexed->argument.u32Value = va_arg(args, unsigned int);
                }
                break;
            case L'f':
            case L'F':
            case L'e':
            case L'E':
            case L'g':
            case L'G':
                if (indexed->size == SIZE_LONG_DOUBLE) {
                    indexed->argument.real = va_arg(args, long double);
                } else {
                    indexed->argument.real = va_arg(args, double);
                }
                break;
            case L'a':
            case L'A':
                if (indexed->size == SIZE_LONG_DOUBLE) {
                    indexed->argument.real = va_arg(args, long double);
                } else {
                    indexed->argument.real = va_arg(args, double);
                }
                break;
            case L's':
            case L'S':
                if (indexed->size == SIZE_WIDE_CHAR) {
                    indexed->argument.wideString = va_arg(args, wchar_t*);
                    if (!indexed->argument.wideString) {
                        indexed->argument.wideString = L"";
                    }
                } else {
                    indexed->argument.string = va_arg(args, char*);
                    if (!indexed->argument.string) {
                        indexed->argument.string = "";
                    }
                }
                break;
            case L'(':
            case L'<':
                --i;
                break;
            case L'[':
            case L'{':
                indexed->argument.u32Value = va_arg(args, unsigned int);
                break;
            case L'n':
                indexed->argument.pointer = va_arg(args, void*);
                break;
            case L'c':
                indexed->argument.s32Value = va_arg(args, int);
                break;
            default:
                va_arg(args, int);
                break;
            }
        }
    }

    while (*next) {
        if (!(start = wcschr(next, L'%'))) {
            count = wcslen(next);
            written += count;
            if (count && !(*write)(writer, next, count)) {
                return -1;
            }
            break;
        }
        count = start - next;
        written += count;
        if (count && !(*write)(writer, next, count)) {
            return -1;
        }
        next = start;
        next = parseConversion(next, (va_list*)args, &conversion);
        if (argumentCount > 0) {
            conversion = arguments[conversion.argumentIndex - 1];
        }

        switch (conversion.type) {
        case L'd':
        case L'i':
            if (argumentCount > 0) {
                number = conversion.argument.s32Value;
                longNumber = conversion.argument.s64Value;
            } else {
                if (conversion.size == SIZE_LONG) {
                    number = va_arg(args, long);
                } else if (conversion.size == SIZE_LONG_LONG) {
                    longNumber = va_arg(args, long long);
                } else if (conversion.size == SIZE_INTMAX) {
                    longNumber = va_arg(args, intmax_t);
                } else if (conversion.size == SIZE_SIZE_T) {
                    number = va_arg(args, size_t);
                } else if (conversion.size == SIZE_PTRDIFF) {
                    number = va_arg(args, ptrdiff_t);
                } else {
                    number = va_arg(args, int);
                }
            }
            if (conversion.size == SIZE_SHORT) {
                number = (short)number;
            }
            if ((conversion.size == SIZE_LONG_LONG) || (conversion.size == SIZE_INTMAX)) {
                if (!(p = convertLongLong(longNumber, buffer + BUFFER_SIZE, conversion))) {
                    goto invalid;
                }
            } else {
                if (!(p = convertLong(number, buffer + BUFFER_SIZE, conversion))) {
                    goto invalid;
                }
            }
            count = buffer + BUFFER_SIZE - 1 - p;
            break;

        case L'o':
        case L'u':
        case L'x':
        case L'X':
            if (argumentCount > 0) {
                number = conversion.argument.s32Value;
                longNumber = conversion.argument.s64Value;
            } else {
                if (conversion.size == SIZE_LONG) {
                    number = va_arg(args, unsigned long);
                } else if (conversion.size == SIZE_LONG_LONG) {
                    longNumber = va_arg(args, long long);
                } else if (conversion.size == SIZE_INTMAX) {
                    longNumber = va_arg(args, intmax_t);
                } else if (conversion.size == SIZE_SIZE_T) {
                    number = va_arg(args, size_t);
                } else if (conversion.size == SIZE_PTRDIFF) {
                    number = va_arg(args, ptrdiff_t);
                } else {
                    number = va_arg(args, unsigned int);
                }
            }
            if (conversion.size == SIZE_SHORT) {
                number = (unsigned short)number;
            }
            if ((conversion.size == SIZE_LONG_LONG) || (conversion.size == SIZE_INTMAX)) {
                if (!(p = convertLongLong(longNumber, buffer + BUFFER_SIZE, conversion))) {
                    goto invalid;
                }
            } else {
                if (!(p = convertLong(number, buffer + BUFFER_SIZE, conversion))) {
                    goto invalid;
                }
            }
            count = buffer + BUFFER_SIZE - 1 - p;
            break;

        case L'f':
        case L'F':
        case L'e':
        case L'E':
        case L'g':
        case L'G':
            if (argumentCount > 0) {
                real = conversion.argument.real;
            } else {
                if (conversion.size == SIZE_LONG_DOUBLE) {
                    real = va_arg(args, long double);
                } else {
                    real = va_arg(args, double);
                }
            }
            if (!(p = convertFloat(real, buffer + BUFFER_SIZE, conversion))) {
                goto invalid;
            }
            count = buffer + BUFFER_SIZE - 1 - p;
            break;

        case L'a':
        case L'A':
            if (argumentCount > 0) {
                real = conversion.argument.real;
            } else {
                if (conversion.size == SIZE_LONG_DOUBLE) {
                    real = va_arg(args, long double);
                } else {
                    real = va_arg(args, double);
                }
            }
            if (!(p = convertHexFloat(real, buffer + BUFFER_SIZE, conversion))) {
                goto invalid;
            }
            count = buffer + BUFFER_SIZE - 1 - p;
            break;

        case L'S':
        case L's':
            if (conversion.size == SIZE_WIDE_CHAR) {
                p = (argumentCount > 0 ? conversion.argument.wideString : va_arg(args, wchar_t*));
                if (p == 0) {
                    p = L"";
                }
                if (conversion.isAlternate) { // The first character is the length
                    count = (unsigned char)*p++;
                    if (conversion.hasPrecision && count > conversion.precision) {
                        count = conversion.precision;
                    }
                } else if (conversion.hasPrecision) {
                    count = conversion.precision;
                    if ((terminator = (wchar_t*)wmemchr(p, 0, count)) != 0) {
                        count = terminator - p;
                    }
                } else {
                    count = wcslen(p);
                }
                if (conversion.type == L'S') {
                    if (count > MAX_LENGTH) {
                        count = MAX_LENGTH;
                    }
                    wcsncpy(buffer, p, count);
                    buffer[count] = 0;
                    buffer[0] = towupper(buffer[0]);
                    p = buffer;
                }
            } else {
                narrow = (argumentCount > 0 ? conversion.argument.string : va_arg(args, char*));
                if (narrow == 0) {
                    narrow = "";
                }
                if (conversion.isAlternate) {
                    count = (unsigned char)*p++;
                    if (conversion.hasPrecision && count > conversion.precision) {
                        count = conversion.precision;
                    }
                } else if (conversion.hasPrecision) {
                    count = conversion.precision;
                    if ((narrowTerminator = (char*)memchr(narrow, 0, count)) != 0) {
                        count = narrowTerminator - narrow;
                    }
                } else {
                    count = strlen(narrow);
                }
                if ((count = mbstowcs(buffer, narrow, count)) < 0) {
                    goto invalid;
                }
                if (conversion.type == L'S') {
                    buffer[0] = toupper(buffer[0]);
                }
                p = &buffer[0];
            }
            break;

        case L'(':
        case L'<':
            count = __wprintf_custom_format(conversion.rangeStart, conversion.rangeEnd, 0, buffer, MAX_LENGTH);
            p = buffer;
            break;

        case L'[':
        case L'{':
            if (argumentCount > 0) {
                count = __wprintf_custom_format(conversion.rangeStart, conversion.rangeEnd,
                                               conversion.argument.u32Value, buffer, MAX_LENGTH);
            } else {
                count = __wprintf_custom_format(conversion.rangeStart, conversion.rangeEnd,
                                               va_arg(args, unsigned long), buffer, MAX_LENGTH);
            }
            p = buffer;
            break;

        case 'n': // Saves how many characters were written
            p = (argumentCount > 0 ? conversion.argument.wideString : va_arg(args, wchar_t*));
            switch (conversion.size) {
            case SIZE_NORMAL:
                *(int*)p = written;
                break;
            case SIZE_SHORT:
                *(short*)p = written;
                break;
            case SIZE_LONG:
                *(long*)p = written;
                break;
            case SIZE_INTMAX:
                *(intmax_t*)p = written;
                break;
            case SIZE_SIZE_T:
                *(size_t*)p = written;
                break;
            case SIZE_PTRDIFF:
                *(ptrdiff_t*)p = written;
                break;
            case SIZE_LONG_LONG:
                *(long long*)p = written;
                break;
            }
            continue;

        case L'c':
            p = buffer;
            if (conversion.size == SIZE_WIDE_CHAR) {
                if (argumentCount > 0) {
                    *p = conversion.argument.s32Value;
                } else {
                    *p = va_arg(args, int);
                }
                count = 1;
            } else {
                char c = (argumentCount > 0 ? (signed char)conversion.argument.s32Value
                                            : (signed char)va_arg(args, int));
                count = mbtowc(buffer, (const char*)&c, 1);
            }
            break;

        case L'%':
            p = buffer;
            *p = '%';
            count = 1;
            break;

        case INVALID_TYPE:
        default:
        invalid: // The rest of the text goes as it is
            count = wcslen(start);
            written += count;
            if (count && !(*write)(writer, start, count)) {
                return -1;
            }
            return written;
            break;
        }

        width = count;
        if (conversion.justification != JUSTIFY_LEFT) {
            fill = (conversion.justification == JUSTIFY_ZERO_FILL) ? L'0' : L' ';
            if (((*p == L'+') || (*p == L'-') || (*p == L' ')) && (fill == L'0')) {
                if ((*write)(writer, p, 1) == 0) {
                    return -1;
                }
                ++p;
                count--;
            }
            while (width < conversion.width) {
                if ((*write)(writer, &fill, 1) == 0) {
                    return -1;
                }
                ++width;
            }
        }
        if (count && !(*write)(writer, p, count)) {
            return -1;
        }
        if (conversion.justification == JUSTIFY_LEFT) {
            while (width < conversion.width) {
                wchar_t blank = L' ';
                if ((*write)(writer, &blank, 1) == 0) {
                    return -1;
                }
                ++width;
            }
        }
        written += width;
    }
    return written;
}

static void* writeString(void* context, const wchar_t* text, size_t count) {
    size_t copied;
    void* result;
    StringWriter* writer = (StringWriter*)context;
    copied = ((writer->length + count) <= writer->capacity) ? count : writer->capacity - writer->length;
    result = (void*)wmemcpy(writer->string + writer->length, text, copied);
    writer->length += copied;
    return result;
}

static void* discard(void* context, const wchar_t* text, size_t count) {
    return (void*)1;
}

int swprintf(wchar_t* str, size_t size, const wchar_t* format, ...) {
    va_list args;
    va_start(args, format);
    return vswprintf(str, size, format, args);
}

int vswprintf(wchar_t* str, size_t size, const wchar_t* format, va_list args) {
    int length;
    StringWriter writer;
    writer.string = str;
    writer.capacity = size;
    writer.length = 0;
    length = __wpformatter(&writeString, &writer, format, args);
    if (length >= 0) {
        if (length < size) {
            str[length] = 0;
        } else {
            str[size - 1] = 0;
            length = -1;
        }
    }
    return length;
}

int __count_wprintf(const wchar_t* format, va_list args) {
    return __wpformatter(discard, NULL, format, args);
}
