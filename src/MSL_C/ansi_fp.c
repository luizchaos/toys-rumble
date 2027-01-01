#include <fdlibm.h>
#include <float.h>
#include <msl_decimal.h>

static inline int countTrailingZeros32(u32 x) {
    return 32 - __cntlzw(~x & (x - 1));
}

// Of the mantissa
static int countTrailingZeros(double x) {
    u32* words = (u32*)&x;
    u32 high = words[0] | 0x00100000;
    u32 low = words[1];
    int zeros = countTrailingZeros32(low);
    if (low == 0) {
        return 32 + countTrailingZeros32(high);
    }
    return zeros;
}

// 1 to round up and -1 to round down. The halves go to the even digit.
static int getRounding(const Decimal* d, int length) {
    u8 const* i = d->digits.text + length;
    if (*i > 5) {
        return 1;
    }
    if (*i < 5) {
        return -1;
    }
    {
        u8 const* end = d->digits.text + d->digits.length;
        for (i++; i < end; i++) {
            if (*i != 0) {
                return 1;
            }
        }
    }
    if (d->digits.text[length - 1] & 1) {
        return 1;
    }
    return -1;
}

static void roundUp(Decimal* d, int length) {
    u8* start = d->digits.text;
    u8* i = start + length - 1;
    while (1) {
        if (*i < 9) {
            *i += 1;
            break;
        }
        if (i == start) {
            *i = 1;
            d->exponent++;
            break;
        }
        *i-- = 0;
    }
}

static void roundTo(Decimal* d, int length) {
    if (length > 0 && length < d->digits.length) {
        int rounding = getRounding(d, length);
        d->digits.length = length;
        if (rounding >= 0) {
            roundUp(d, length);
        }
    }
}

void __ull2dec(Decimal* result, u64 value) {
    result->sign = 0;
    result->digits.length = 0;
    for (; value != 0; value /= 10) {
        result->digits.text[result->digits.length++] = (u8)(value % 10);
    }
    { // Reverses the digits
        u8* i = result->digits.text;
        u8* j = result->digits.text + result->digits.length;
        for (; i < --j; ++i) {
            u8 digit = *i;
            *i = *j;
            *j = digit;
        }
    }
    result->exponent = result->digits.length - 1;
}

void __timesdec(Decimal* result, const Decimal* a, const Decimal* b) {
    u32 sum = 0;
    u8 product[DECIMAL_DIGITS * 2];
    int i = a->digits.length + b->digits.length - 1;
    u8* unused;
    u8* next = product + i + 1;
    u8* end = next;
    result->sign = 0;

    for (; i > 0; i--) {
        int k = b->digits.length - 1;
        int j = i - k - 1;
        int count;
        int left;
        const u8* aNext;
        const u8* bNext;
        if (j < 0) {
            j = 0;
            k = i - 1;
        }
        aNext = a->digits.text + j;
        bNext = b->digits.text + k;
        count = k + 1;
        left = a->digits.length - j;
        if (count > left) {
            count = left;
        }
        for (; count > 0; count--, aNext++, bNext--) {
            sum += *aNext * *bNext;
        }
        *--next = (u8)(sum % 10);
        sum /= 10;
    }
    result->exponent = (short)(a->exponent + b->exponent);
    if (sum) {
        *--next = (u8)(sum);
        result->exponent++;
    }

    for (i = 0; i < DECIMAL_DIGITS && next < end; i++, next++) {
        result->digits.text[i] = *next;
    }
    result->digits.length = (u8)(i);
    if (next < end && *next >= 5) {
        if (*next == 5) {
            u8* rest = next + 1;
            for (; rest < end; rest++) {
                if (*rest != 0) {
                    goto round;
                }
            }
            if ((next[-1] & 1) == 0) {
                return;
            }
        }
    round:
        roundUp(result, result->digits.length);
    }
}

void __str2dec(Decimal* d, const char* text, short exponent) {
    int i;
    d->exponent = exponent;
    d->sign = 0;
    for (i = 0; i < DECIMAL_DIGITS && *text;) {
        d->digits.text[i++] = *text++ - '0';
    }
    d->digits.length = i;
    if (*text != 0) {
        // The comparison is with the number and not with the character, so this always rounds up
        if (*text < 5) {
            return;
        }
        if (*text > 5) {
            goto round;
        }
        {
            const char* rest = text + 1;
            for (; *rest != 0; rest++) {
                if (*rest != '0') {
                    goto round;
                }
            }
            if ((d->digits.text[i - 1] & 1) == 0) {
                return;
            }
        }
    round:
        roundUp(d, d->digits.length);
    }
}

void __two_exp(Decimal* result, long exponent) {
    switch (exponent) {
    case -64:
        __str2dec(result, "542101086242752217003726400434970855712890625", -20);
        return;
    case -53:
        __str2dec(result, "11102230246251565404236316680908203125", -16);
        return;
    case -32:
        __str2dec(result, "23283064365386962890625", -10);
        return;
    case -16:
        __str2dec(result, "152587890625", -5);
        return;
    case -8:
        __str2dec(result, "390625", -3);
        return;
    case -7:
        __str2dec(result, "78125", -3);
        return;
    case -6:
        __str2dec(result, "15625", -2);
        return;
    case -5:
        __str2dec(result, "3125", -2);
        return;
    case -4:
        __str2dec(result, "625", -2);
        return;
    case -3:
        __str2dec(result, "125", -1);
        return;
    case -2:
        __str2dec(result, "25", -1);
        return;
    case -1:
        __str2dec(result, "5", -1);
        return;
    case 0:
        __str2dec(result, "1", 0);
        return;
    case 1:
        __str2dec(result, "2", 0);
        return;
    case 2:
        __str2dec(result, "4", 0);
        return;
    case 3:
        __str2dec(result, "8", 0);
        return;
    case 4:
        __str2dec(result, "16", 1);
        return;
    case 5:
        __str2dec(result, "32", 1);
        return;
    case 6:
        __str2dec(result, "64", 1);
        return;
    case 7:
        __str2dec(result, "128", 2);
        return;
    case 8:
        __str2dec(result, "256", 2);
        return;
    }
    {
        Decimal half, square;
        __two_exp(&half, exponent / 2);
        __timesdec(result, &half, &half);
        if (exponent & 1) {
            square = *result;
            if (exponent > 0) {
                __str2dec(&half, "2", 0);
            } else {
                __str2dec(&half, "5", -1);
            }
            __timesdec(result, &square, &half);
        }
    }
}

BOOL __equals_dec(const Decimal* a, const Decimal* b) {
    if (a->digits.text[0] == 0) {
        return b->digits.text[0] == 0;
    }
    if (b->digits.text[0] == 0) {
        return a->digits.text[0] == 0;
    }
    if (a->exponent == b->exponent) {
        int i;
        int length = a->digits.length;
        if (length > b->digits.length) {
            length = b->digits.length;
        }
        for (i = 0; i < length; i++) {
            if (a->digits.text[i] != b->digits.text[i]) {
                return FALSE;
            }
        }
        // The rest of the longest one must be 0
        if (length == a->digits.length) {
            a = b;
        }
        for (; i < a->digits.length; i++) {
            if (a->digits.text[i] != 0) {
                return FALSE;
            }
        }
        return TRUE;
    }
    return FALSE;
}

BOOL __less_dec(const Decimal* a, const Decimal* b) {
    if (a->digits.text[0] == 0) {
        return b->digits.text[0] != 0;
    }
    if (b->digits.text[0] == 0) {
        return FALSE;
    }
    if (a->exponent == b->exponent) {
        int i;
        int length = a->digits.length;
        if (length > b->digits.length) {
            length = b->digits.length;
        }
        for (i = 0; i < length; i++) {
            if (a->digits.text[i] < b->digits.text[i]) {
                return TRUE;
            } else if (b->digits.text[i] < a->digits.text[i]) {
                return FALSE;
            }
        }
        if (length == a->digits.length) {
            for (; i < b->digits.length; i++) {
                if (b->digits.text[i] != 0) {
                    return TRUE;
                }
            }
        }
        return FALSE;
    }
    return a->exponent < b->exponent;
}

// `a` is the largest one
void __minus_dec(Decimal* result, const Decimal* a, const Decimal* b) {
    int length, shift;
    u8 *start, *i, *end;
    u8 const *bStart, *j, *bNext;

    *result = *a;
    if (b->digits.text[0] == 0) {
        return;
    }
    length = result->digits.length;
    if (length < b->digits.length) {
        length = b->digits.length;
    }
    shift = result->exponent - b->exponent;
    length += shift;
    if (length > DECIMAL_DIGITS) {
        length = DECIMAL_DIGITS;
    }
    while (result->digits.length < length) {
        result->digits.text[result->digits.length++] = 0;
    }

    start = result->digits.text;
    i = start + length;
    if (b->digits.length + shift < length) {
        i = start + (b->digits.length + shift);
    }
    bStart = b->digits.text;
    j = bStart + (i - start - shift);
    bNext = j;
    while (i > start && j > bStart) {
        i--;
        j--;
        if (*i < *j) {
            u8* borrow = i - 1;
            while (*borrow == 0) {
                borrow--;
            }
            while (borrow != i) {
                --*borrow;
                *++borrow += 10;
            }
        }
        *i -= *j;
    }

    if (bNext - bStart < b->digits.length) { // Digits of `b` that did not fit
        BOOL isRoundedDown = FALSE;
        if (*bNext < 5) {
            isRoundedDown = TRUE;
        } else if (*bNext == 5) {
            u8 const* bEnd = b->digits.text + b->digits.length;
            for (j = bNext + 1; j < bEnd; j++) {
                if (*j != 0) {
                    goto done;
                }
            }
            i = start + (bNext - bStart) + shift - 1;
            if (*i & 1) {
                isRoundedDown = 1;
            }
        }
        if (isRoundedDown) {
            if (*i < 1) {
                u8* borrow = i - 1;
                while (*borrow == 0) {
                    borrow--;
                }
                while (borrow != i) {
                    --*borrow;
                    *++borrow += 10;
                }
            }
            *i -= 1;
        }
    }

done:
    // Removes the zeros of both ends
    for (i = start; *i == 0; ++i) {
    }
    if (i > start) {
        u8 zeros = (u8)(i - start);
        result->exponent -= zeros;
        end = start + result->digits.length;
        for (; i < end; ++i, ++start) {
            *start = *i;
        }
        result->digits.length -= zeros;
    }
    start = result->digits.text;
    for (i = start + result->digits.length; i > start;) {
        i--;
        if (*i != 0) {
            break;
        }
    }
    result->digits.length = (u8)(i - start + 1);
}

void __num2dec_internal(Decimal* d, double x) {
    s8 sign = (s8)(__signbitd(x) != 0);
    if (x == 0) {
        d->sign = sign;
        d->exponent = 0;
        d->digits.length = 1;
        d->digits.text[0] = 0;
        return;
    }
    if (!isfinite(x)) {
        d->sign = sign;
        d->exponent = 0;
        d->digits.length = 1;
        d->digits.text[0] = fpclassify(x) == FP_NAN ? 'N' : 'I';
        return;
    }
    if (sign != 0) {
        x = -x;
    }
    {
        int exponent;
        double fraction = frexp(x, &exponent);
        int bits = DBL_MANT_DIG - countTrailingZeros(fraction);
        Decimal mantissa, power;
        __two_exp(&power, exponent - bits);
        __ull2dec(&mantissa, ldexp(fraction, bits));
        __timesdec(d, &mantissa, &power);
        d->sign = sign;
    }
}

void __num2dec(const DecimalFormat* format, double x, Decimal* d) {
    short length = format->digits;
    int i;
    __num2dec_internal(d, x);
    if (d->digits.text[0] > 9) { // Infinity or not a number
        return;
    }
    if (length > DECIMAL_DIGITS) {
        length = DECIMAL_DIGITS;
    }
    roundTo(d, length);
    while (d->digits.length < length) {
        d->digits.text[d->digits.length++] = 0;
    }
    d->exponent -= d->digits.length - 1;
    for (i = 0; i < d->digits.length; i++) {
        d->digits.text[i] += '0';
    }
}

double __dec2num(const Decimal* d) {
    if (d->digits.length <= 0) {
        return copysign(0.0, d->sign == 0 ? 1.0 : -1.0);
    }
    switch (d->digits.text[0]) {
    case '0':
        return copysign(0.0, d->sign == 0 ? 1.0 : -1.0);
    case 'I':
        return copysign((double)INFINITY, d->sign == 0 ? 1.0 : -1.0);
    case 'N': {
        double result;
        u64* bits = (u64*)&result;
        *bits = 0x7FF0000000000000;
        if (d->sign) {
            *bits |= 0x8000000000000000;
        }
        *bits |= 0x8000000000000;
        return result;
    }
    }
    {
        static double powersOf10[8] = {1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8};
        Decimal value = *d;
        u8* i = value.digits.text;
        u8* end = i + value.digits.length;
        double guess;
        int exponent;
        for (; i < end; ++i) {
            *i -= '0';
        }
        value.exponent += value.digits.length - 1;
        exponent = value.exponent;
        {
            Decimal max;
            __str2dec(&max, "179769313486231580793728714053034151", 308);
            if (__less_dec(&max, &value)) {
                return copysign((double)INFINITY, d->sign == 0 ? 1.0 : -1.0);
            }
        }

        // The first guess, with 8 digits at a time
        i = value.digits.text;
        guess = *i++;
        while (i < end) {
            u32 group = 0;
            int j;
            double scaled, sum;
            int count = (int)(end - i) % 8;
            if (count == 0) {
                count = 8;
            }
            for (j = 0; j < count; ++j, ++i) {
                group = group * 10 + *i;
            }
            scaled = guess * powersOf10[count - 1];
            sum = scaled + group;
            if (group != 0 && scaled == sum) {
                break;
            }
            guess = sum;
            exponent -= count;
        }
        if (exponent < 0) {
            guess /= pow(5.0, -exponent);
        } else {
            guess *= pow(5.0, exponent);
        }
        guess = ldexp(guess, exponent);
        if (fpclassify(guess) == FP_INFINITE) {
            guess = DBL_MAX;
        }

        // Walks to the next doubles until the value is between two of them, and takes the nearest one
        {
            Decimal low, high, lowDistance, highDistance;
            double next;
            u64* nextBits = (u64*)&next;
            int isLow = 0;
            __num2dec_internal(&low, guess);
            if (__equals_dec(&low, &value)) {
                goto done;
            }
            if (__less_dec(&low, &value)) {
                isLow = 1;
            }
            next = guess;
            while (1) {
                if (isLow) {
                    ++*nextBits;
                    if (fpclassify(next) == FP_INFINITE) {
                        goto done;
                    }
                } else {
                    --*nextBits;
                }
                __num2dec_internal(&high, next);
                if (isLow && !__less_dec(&high, &value)) {
                    break;
                } else if (!isLow && !__less_dec(&value, &high)) {
                    lowDistance = low;
                    low = high;
                    high = lowDistance;
                    {
                        double previous = guess;
                        guess = next;
                        next = previous;
                    }
                    break;
                }
                low = high;
                guess = next;
            }
            __minus_dec(&lowDistance, &value, &low);
            __minus_dec(&highDistance, &high, &value);
            if (__equals_dec(&lowDistance, &highDistance)) {
                if (*(u64*)&guess & 1) {
                    guess = next;
                }
            } else if (!__less_dec(&lowDistance, &highDistance)) {
                guess = next;
            }
        }

    done:
        if (value.sign) {
            guess = -guess;
        }
        return guess;
    }
}
