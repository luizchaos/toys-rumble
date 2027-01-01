// The formatted text, as narrow characters

#include "ctype.h"
#include "msl_decimal.h"
#include "msl_file.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"

size_t wcstombs(char* dst, const wchar_t* src, size_t n);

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
#define INVALID_TYPE 0xFF

typedef long long intmax_t;

// What is between a `%` and the letter of the type
typedef struct Conversion {
    unsigned char justification;
    unsigned char sign;
    unsigned char hasPrecision;
    unsigned char isAlternate;
    unsigned char size;
    unsigned char type;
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
    const char* rangeStart;
    const char* rangeEnd;
} Conversion;

typedef struct StringWriter {
    char* string;
    size_t capacity;
    size_t length;
} StringWriter;

static inline long double absolute(long double x) {
    return __fabs((double)x);
}

static int ignoreCustom(const char* start, const char* end, unsigned long value, char* buffer,
                        size_t capacity) {
    return 0;
}

int (*__printf_custom_format)(const char*, const char*, unsigned long, char*, size_t) = ignoreCustom;

static const char* parseConversion(const char* text, va_list* args, Conversion* result) {
    Conversion conversion;
    const char* p = text;
    int c;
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

    if ((c = *++p) == '%') {
        conversion.type = c;
        *result = conversion;
        return ((const char*)p + 1);
    }
    if (isdigit(c) && p[1] == '$') {
        conversion.argumentIndex = c - '0';
        p += 2;
        c = *p;
    }

    for (;;) {
        isFound = 1;
        switch (c) {
        case '-':
            conversion.justification = JUSTIFY_LEFT;
            break;
        case '+':
            conversion.sign = SIGN_ALWAYS;
            break;
        case ' ':
            if (conversion.sign != SIGN_ALWAYS) {
                conversion.sign = SIGN_SPACE;
            }
            break;
        case '#':
            conversion.isAlternate = 1;
            break;
        case '0':
            if (conversion.justification != JUSTIFY_LEFT) {
                conversion.justification = JUSTIFY_ZERO_FILL;
            }
            break;
        default:
            if (isdigit(c) && p[1] == '$') {
                p += 2;
                c = *p;
            }
            isFound = 0;
            break;
        }
        if (isFound) {
            c = *++p;
        } else {
            break;
        }
    }

    if (c == '*') {
        if ((conversion.width = va_arg(*args, int)) < 0) {
            conversion.justification = JUSTIFY_LEFT;
            conversion.width = -conversion.width;
        }
        c = *++p;
    } else {
        while (isdigit(c)) {
            conversion.width = (conversion.width * 10) + (c - '0');
            c = *++p;
        }
    }
    if (conversion.width > MAX_LENGTH) {
        conversion.type = INVALID_TYPE;
        *result = conversion;
        return ((const char*)p + 1);
    }

    if (c == '.') {
        conversion.hasPrecision = 1;
        if ((c = *++p) == '*') {
            if ((conversion.precision = va_arg(*args, int)) < 0) {
                conversion.hasPrecision = 0;
            }
            c = *++p;
        } else {
            while (isdigit(c)) {
                conversion.precision = (conversion.precision * 10) + (c - '0');
                c = *++p;
            }
        }
    }

    isFound = 1;
    switch (c) {
    case 'h':
        conversion.size = SIZE_SHORT;
        if (p[1] == 'h') {
            conversion.size = SIZE_CHAR;
            c = *++p;
        }
        break;
    case 'l':
        conversion.size = SIZE_LONG;
        if (p[1] == 'l') {
            conversion.size = SIZE_LONG_LONG;
            c = *++p;
        }
        break;
    case 'L':
        conversion.size = SIZE_LONG_DOUBLE;
        break;
    case 'j':
        conversion.size = SIZE_INTMAX;
        break;
    case 't':
        conversion.size = SIZE_PTRDIFF;
        break;
    case 'z':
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
    case 'd':
    case 'i':
    case 'u':
    case 'o':
    case 'x':
    case 'X':
        if (conversion.size == SIZE_LONG_DOUBLE) {
            conversion.type = INVALID_TYPE;
            break;
        }
        if (!conversion.hasPrecision) {
            conversion.precision = 1;
        } else if (conversion.justification == JUSTIFY_ZERO_FILL) {
            conversion.justification = JUSTIFY_RIGHT;
        }
        break;

    case 'f':
    case 'F':
        if (conversion.size == SIZE_SHORT || conversion.size == SIZE_INTMAX || conversion.size == SIZE_SIZE_T ||
            conversion.size == SIZE_PTRDIFF || conversion.size == SIZE_LONG_LONG) {
            conversion.type = INVALID_TYPE;
            break;
        }
        if (!conversion.hasPrecision) {
            conversion.precision = 6;
        }
        break;

    case 'a':
    case 'A':
        if (!conversion.hasPrecision) {
            conversion.precision = 13;
        }
        if (conversion.size == SIZE_SHORT || conversion.size == SIZE_INTMAX || conversion.size == SIZE_SIZE_T ||
            conversion.size == SIZE_PTRDIFF || conversion.size == SIZE_LONG_LONG || conversion.size == SIZE_CHAR) {
            conversion.type = INVALID_TYPE;
        }
        break;

    case 'g':
    case 'G':
        if (!conversion.precision) {
            conversion.precision = 1;
        }
    case 'e':
    case 'E':
        if (conversion.size == SIZE_SHORT || conversion.size == SIZE_INTMAX || conversion.size == SIZE_SIZE_T ||
            conversion.size == SIZE_PTRDIFF || conversion.size == SIZE_LONG_LONG || conversion.size == SIZE_CHAR) {
            conversion.type = INVALID_TYPE;
            break;
        }
        if (!conversion.hasPrecision) {
            conversion.precision = 6;
        }
        break;

    case 'p':
        conversion.type = 'x';
        conversion.isAlternate = 1;
        conversion.size = SIZE_LONG;
        conversion.precision = 8;
        break;

    case 'c':
        if (conversion.size == SIZE_LONG) {
            conversion.size = SIZE_WIDE_CHAR;
        } else {
            if (conversion.hasPrecision || conversion.size != SIZE_NORMAL) {
                conversion.type = INVALID_TYPE;
            }
        }
        break;

    case 's':
    case 'S':
        if (conversion.size == SIZE_LONG) {
            conversion.size = SIZE_WIDE_CHAR;
        } else {
            if (conversion.size != SIZE_NORMAL) {
                conversion.type = INVALID_TYPE;
            }
        }
        break;

    case '(':
        conversion.rangeStart = p;
        do {
            ++p;
        } while (*p != ')');
        conversion.rangeEnd = p;
        break;
    case '[':
        conversion.rangeStart = p;
        do {
            ++p;
        } while (*p != ']');
        conversion.rangeEnd = p;
        break;
    case '<':
        conversion.rangeStart = p;
        do {
            ++p;
        } while (*p != '>');
        conversion.rangeEnd = p;
        break;
    case '{':
        conversion.rangeStart = p;
        do {
            ++p;
        } while (*p != '}');
        conversion.rangeEnd = p;
        break;
    case 'n':
        if (conversion.size == SIZE_LONG_DOUBLE) {
            conversion.type = INVALID_TYPE;
        }
        break;
    default:
        conversion.type = INVALID_TYPE;
        break;
    }
    *result = conversion;
    return ((const char*)p + 1);
}

static char* convertLong(long number, char* end, Conversion conversion) {
    unsigned long rest, base;
    char* p;
    int digit, digits;
    int isNegative = 0;
    rest = number;
    isNegative = 0;
    p = end;
    *--p = 0;
    digits = 0;
    if (!number && !conversion.precision && !(conversion.isAlternate && conversion.type == 'o')) {
        return p;
    }

    switch (conversion.type) {
    case 'd':
    case 'i':
        base = 10;
        if (number < 0) {
            if (number != 0x80000000) {
                rest = -number;
            }
            isNegative = 1;
        }
        break;
    case 'o':
        base = 8;
        conversion.sign = SIGN_ONLY_MINUS;
        break;
    case 'u':
        base = 10;
        conversion.sign = SIGN_ONLY_MINUS;
        break;
    case 'x':
    case 'X':
        base = 16;
        conversion.sign = SIGN_ONLY_MINUS;
        break;
    }

    do {
        digit = rest % base;
        rest /= base;
        if (digit < 10) {
            digit += '0';
        } else {
            digit -= 10;
            if (conversion.type == 'x') {
                digit += 'a';
            } else {
                digit += 'A';
            }
        }
        *--p = digit;
        ++digits;
    } while (rest != 0);

    if (base == 8 && conversion.isAlternate && *p != '0') {
        *--p = '0';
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
        *--p = '0';
        ++digits;
    }
    if (base == 16 && conversion.isAlternate) {
        *--p = conversion.type;
        *--p = '0';
    }
    if (isNegative) {
        *--p = '-';
    } else if (conversion.sign == SIGN_ALWAYS) {
        *--p = '+';
    } else if (conversion.sign == SIGN_SPACE) {
        *--p = ' ';
    }
    return p;
}

static char* convertLongLong(long long number, char* end, Conversion conversion) {
    unsigned long long rest, base;
    char* p;
    int digit, digits;
    int isNegative = 0;
    rest = number;
    isNegative = 0;
    p = end;
    *--p = 0;
    digits = 0;
    if (!number && !conversion.precision && !(conversion.isAlternate && conversion.type == 'o')) {
        return p;
    }

    switch (conversion.type) {
    case 'd':
    case 'i':
        base = 10;
        if (number < 0) {
            if (number != 0x8000000000000000LL) {
                rest = -number;
            }
            isNegative = 1;
        }
        break;
    case 'o':
        base = 8;
        conversion.sign = SIGN_ONLY_MINUS;
        break;
    case 'u':
        base = 10;
        conversion.sign = SIGN_ONLY_MINUS;
        break;
    case 'x':
    case 'X':
        base = 16;
        conversion.sign = SIGN_ONLY_MINUS;
        break;
    }

    do {
        digit = rest % base;
        rest /= base;
        if (digit < 10) {
            digit += '0';
        } else {
            digit -= 10;
            if (conversion.type == 'x') {
                digit += 'a';
            } else {
                digit += 'A';
            }
        }
        *--p = digit;
        ++digits;
    } while (rest != 0);

    if (base == 8 && conversion.isAlternate && *p != '0') {
        *--p = '0';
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
        *--p = '0';
        ++digits;
    }
    if (base == 16 && conversion.isAlternate) {
        *--p = conversion.type;
        *--p = '0';
    }
    if (isNegative) {
        *--p = '-';
    } else if (conversion.sign == SIGN_ALWAYS) {
        *--p = '+';
    } else if (conversion.sign == SIGN_SPACE) {
        *--p = ' ';
    }
    return p;
}

static char* convertHexFloat(long double number, char* end, Conversion conversion) {
    char* p;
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
        strcpy(p, "0x0p0");
        return p;
    }
    if (*decimal.digits.text == 'I') {
        if (decimal.sign) {
            p = end - 5;
            if (conversion.type == 'A') {
                strcpy(p, "-INF");
            } else {
                strcpy(p, "-inf");
            }
        } else {
            p = end - 4;
            if (conversion.type == 'A') {
                strcpy(p, "INF");
            } else {
                strcpy(p, "inf");
            }
        }
        return p;
    } else if (*decimal.digits.text == 'N') {
        if (decimal.sign) {
            p = end - 5;
            if (conversion.type == 'A') {
                strcpy(p, "-NAN");
            } else {
                strcpy(p, "-nan");
            }
        } else {
            p = end - 4;
            if (conversion.type == 'A') {
                strcpy(p, "NAN");
            } else {
                strcpy(p, "nan");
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
    exponentConversion.type = 'd';
    exponentBits = EXPONENT_BITS;
    exponentMask = 0x7FF;
    biased = ((unsigned char*)&number)[0] << 25;
    biased |= ((unsigned char*)&number)[1] << 17;
    biased = (biased >> (32 - exponentBits)) & exponentMask;
    exponent = biased - 0x3FF;
    p = convertLong(exponent, end, exponentConversion);
    if (conversion.type == 'a') {
        *--p = 'p';
    } else {
        *--p = 'P';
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
                digit += '0';
            } else if (conversion.type == 'a') {
                digit += 'a' - 10;
            } else {
                digit += 'A' - 10;
            }
        } else {
            digit = '0';
        }
        *--p = digit;
        bit -= 4;
    }
    if (conversion.precision || conversion.isAlternate) {
        *--p = decimalPoint;
    }
    *--p = '1';
    if (conversion.type == 'a') {
        *--p = 'x';
    } else {
        *--p = 'X';
    }
    *--p = '0';
    if (decimal.sign) {
        *--p = '-';
    } else if (conversion.sign == SIGN_ALWAYS) {
        *--p = '+';
    } else if (conversion.sign == SIGN_SPACE) {
        *--p = ' ';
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
    c = *--p - '0';
    if (c == 5) { // The halves go to the even digit
        char* last = &((char*)decimal->digits.text)[decimal->digits.length];
        while (--last > p && *last == '0') {
        }
        carry = (last == p) ? p[-1] & 1 : 1;
    } else {
        carry = (c > 5);
    }
    while (length != 0) {
        c = *--p - '0' + carry;
        if ((carry = (c > 9)) != 0 || c == 0) {
            --length;
        } else {
            *p = c + '0';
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

static char* convertFloat(long double number, char* end, Conversion conversion) {
    Decimal decimal;
    DecimalFormat format;
    char* p;
    char* from;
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
            p = end - 5;
            if (isupper(conversion.type)) {
                strcpy(p, "-INF");
            } else {
                strcpy(p, "-inf");
            }
        } else {
            p = end - 4;
            if (isupper(conversion.type)) {
                strcpy(p, "INF");
            } else {
                strcpy(p, "inf");
            }
        }
        return p;
    case 'N':
        if (decimal.sign) {
            p = end - 5;
            if (isupper(conversion.type)) {
                strcpy(p, "-NAN");
            } else {
                strcpy(p, "-nan");
            }
        } else {
            p = end - 4;
            if (isupper(conversion.type)) {
                strcpy(p, "NAN");
            } else {
                strcpy(p, "nan");
            }
        }
        return p;
    }

    decimal.exponent += decimal.digits.length - 1;
    p = end;
    *--p = 0;
    switch (conversion.type) {
    case 'g':
    case 'G':
        if (decimal.digits.length > conversion.precision) {
            roundDecimal(&decimal, conversion.precision);
        }
        if (decimal.exponent < -4 || decimal.exponent >= conversion.precision) {
            if (conversion.isAlternate) {
                --conversion.precision;
            } else {
                conversion.precision = decimal.digits.length - 1;
            }
            if (conversion.type == 'g') {
                conversion.type = 'e';
            } else {
                conversion.type = 'E';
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

    case 'e':
    case 'E':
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
        if (end - p + conversion.precision > MAX_LENGTH) {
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

    case 'f':
    case 'F':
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
    return p;
}

int __pformatter(void* (*write)(void*, const char*, size_t), void* writer, const char* text, va_list args) {
    char* p;
    int count, written, width;
    const char* next;
    const char* start;
    Conversion conversion;
    long number;
    long long longNumber;
    long double real;
    char buffer[BUFFER_SIZE];
    char* terminator;
    char fill = ' ';
    Conversion arguments[9];
    int i;
    Conversion* indexed;
    int argumentCount = 0;

    next = text;
    written = 0;
    memset(arguments, 0, sizeof(arguments));
    if (strchr(text, '$')) { // The arguments have indices: finds their types, and reads all of them
        while (*next) {
            if (!(start = strchr(next, '%'))) {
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
            case 'd':
            case 'i':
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
            case 'o':
            case 'u':
            case 'x':
            case 'X':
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
            case 'f':
            case 'F':
            case 'e':
            case 'E':
            case 'g':
            case 'G':
                if (indexed->size == SIZE_LONG_DOUBLE) {
                    indexed->argument.real = va_arg(args, long double);
                } else {
                    indexed->argument.real = va_arg(args, double);
                }
                break;
            case 'a':
            case 'A':
                if (indexed->size == SIZE_LONG_DOUBLE) {
                    indexed->argument.real = va_arg(args, long double);
                } else {
                    indexed->argument.real = va_arg(args, double);
                }
                break;
            case 's':
            case 'S':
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
            case '(':
            case '<':
                --i;
                break;
            case '[':
            case '{':
                indexed->argument.u32Value = va_arg(args, unsigned int);
                break;
            case 'n':
                indexed->argument.pointer = va_arg(args, void*);
                break;
            case 'c':
                indexed->argument.s32Value = va_arg(args, int);
                break;
            default:
                va_arg(args, int);
                break;
            }
        }
    }

    while (*next) {
        if (!(start = strchr(next, '%'))) {
            count = strlen(next);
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
        case 'd':
        case 'i':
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
            if (conversion.size == SIZE_CHAR) {
                number = (signed char)number;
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

        case 'o':
        case 'u':
        case 'x':
        case 'X':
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
            if (conversion.size == SIZE_CHAR) {
                number = (unsigned char)number;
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

        case 'f':
        case 'F':
        case 'e':
        case 'E':
        case 'g':
        case 'G':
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

        case 'a':
        case 'A':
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

        case 'S':
        case 's':
            if (conversion.size == SIZE_WIDE_CHAR) {
                wchar_t* wide = (argumentCount > 0 ? conversion.argument.wideString : va_arg(args, wchar_t*));
                if (wide == 0) {
                    wide = L"";
                }
                if ((count = wcstombs(buffer, wide, sizeof(buffer))) < 0) {
                    goto invalid;
                }
                if (conversion.type == 'S') {
                    buffer[0] = toupper(buffer[0]);
                }
                p = &buffer[0];
            } else {
                p = (argumentCount > 0 ? conversion.argument.string : va_arg(args, char*));
            }
            if (p == 0) {
                p = "";
            }
            if (conversion.isAlternate) { // The first byte is the length
                count = (unsigned char)*p++;
                if (conversion.hasPrecision && count > conversion.precision) {
                    count = conversion.precision;
                }
            } else if (conversion.hasPrecision) {
                count = conversion.precision;
                if ((terminator = (char*)memchr(p, 0, count)) != 0) {
                    count = terminator - p;
                }
            } else {
                count = strlen(p);
            }
            if (conversion.type == 'S') {
                if (count > MAX_LENGTH) {
                    count = MAX_LENGTH;
                }
                strncpy(buffer, p, count);
                buffer[count] = 0;
                buffer[0] = toupper(buffer[0]);
                p = buffer;
            }
            break;

        case '(':
        case '<':
            count = __printf_custom_format(conversion.rangeStart, conversion.rangeEnd, 0, buffer, MAX_LENGTH);
            p = buffer;
            break;

        case '[':
        case '{':
            if (argumentCount > 0) {
                count = __printf_custom_format(conversion.rangeStart, conversion.rangeEnd,
                                               conversion.argument.u32Value, buffer, MAX_LENGTH);
            } else {
                count = __printf_custom_format(conversion.rangeStart, conversion.rangeEnd,
                                               va_arg(args, unsigned long), buffer, MAX_LENGTH);
            }
            p = buffer;
            break;

        case 'n': // Saves how many characters were written
            p = (argumentCount > 0 ? conversion.argument.string : va_arg(args, char*));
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

        case 'c':
            p = buffer;
            if (argumentCount > 0) {
                *p = conversion.argument.s32Value;
            } else {
                *p = va_arg(args, int);
            }
            count = 1;
            break;

        case '%':
            p = buffer;
            *p = '%';
            count = 1;
            break;

        case INVALID_TYPE:
        default:
        invalid: // The rest of the text goes as it is
            count = strlen(start);
            written += count;
            if (count && !(*write)(writer, start, count)) {
                return -1;
            }
            return written;
            break;
        }

        width = count;
        if (conversion.justification != JUSTIFY_LEFT) {
            fill = (conversion.justification == JUSTIFY_ZERO_FILL) ? '0' : ' ';
            if (((*p == '+') || (*p == '-') || (*p == ' ')) && (fill == '0')) {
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
                char blank = ' ';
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

void* __FileWrite(void* file, const char* text, size_t count) {
    return (__fwrite(text, 1, count, (FILE*)file) == count ? file : 0);
}

void* __StringWrite(void* context, const char* text, size_t count) {
    size_t copied;
    void* result;
    StringWriter* writer = (StringWriter*)context;
    copied = ((writer->length + count) <= writer->capacity) ? count : writer->capacity - writer->length;
    result = (void*)memcpy(writer->string + writer->length, text, copied);
    writer->length += copied;
    return (void*)1;
}

static void* discard(void* context, const char* text, size_t count) {
    return (void*)1;
}

int vprintf(const char* format, va_list args) {
    int result;
    if (fwide(stdout, -1) >= 0) {
        return -1;
    }
    result = __pformatter(&__FileWrite, (void*)stdout, format, args);
    return result;
}

int vsnprintf(char* str, size_t size, const char* format, va_list args) {
    int length;
    StringWriter writer;
    writer.string = str;
    writer.capacity = size;
    writer.length = 0;
    length = __pformatter(&__StringWrite, &writer, format, args);
    if (str) {
        if (length < size) {
            str[length] = '\0';
        } else {
            if (size > 0) {
                str[size - 1] = '\0';
            }
        }
    }
    return length;
}

int __count_printf(const char* format, va_list args) {
    return __pformatter(discard, NULL, format, args);
}

int vsprintf(char* str, const char* format, va_list args) {
    return vsnprintf(str, 0xFFFFFFFF, format, args);
}

int snprintf(char* str, size_t size, const char* format, ...) {
    va_list args;
    va_start(args, format);
    return vsnprintf(str, size, format, args);
}

int sprintf(char* str, const char* format, ...) {
    va_list args;
    va_start(args, format);
    return vsnprintf(str, 0xFFFFFFFF, format, args);
}
