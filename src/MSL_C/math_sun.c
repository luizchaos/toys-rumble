#include "fdlibm.h"

double scalbn(double x, int n) {
    int exponent;
    double fraction = frexp(x, &exponent);
    exponent += n;
    return ldexp(fraction, exponent);
}

// The halves go away from zero
float roundf(float x) {
    int isNegative = 0;
    float fraction;
    float result;
    if (!isfinite(x)) {
        return x;
    }
    if (x < 0.0) {
        isNegative = 1;
        x = -x;
    }
    fraction = x - (float)(int)x;
    result = x - fraction;
    if (fraction >= 0.5) {
        result += 1.0;
    }
    if (isNegative) {
        result = -result;
    }
    return result;
}
