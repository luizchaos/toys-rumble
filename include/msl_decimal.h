#ifndef MSL_DECIMAL_H
#define MSL_DECIMAL_H

#include "types.h"

// Decimal numbers, between the text and the double

#ifdef __cplusplus
extern "C" {
#endif

enum { DECIMAL_DIGITS = 36 };

typedef struct Decimal {
    char sign;
    char unused;
    s16 exponent;
    struct {
        u8 length;
        u8 text[DECIMAL_DIGITS];
        u8 unused;
    } digits;
} Decimal;

typedef struct DecimalFormat {
    char style;
    char unused;
    short digits;
} DecimalFormat;

void __ull2dec(Decimal* result, u64 value);
void __timesdec(Decimal* result, const Decimal* a, const Decimal* b);
void __str2dec(Decimal* result, const char* text, short exponent);
void __two_exp(Decimal* result, long exponent); // 2**exponent
BOOL __equals_dec(const Decimal* a, const Decimal* b);
BOOL __less_dec(const Decimal* a, const Decimal* b);
void __minus_dec(Decimal* result, const Decimal* a, const Decimal* b);
void __num2dec_internal(Decimal* result, double value);

// The digits are numbers in the functions above, and characters in the two below
void __num2dec(const DecimalFormat* format, double value, Decimal* result);
double __dec2num(const Decimal* value);

#ifdef __cplusplus
}
#endif

#endif
