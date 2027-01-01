#include "fdlibm.h"

int __fpclassifyf(float x) {
    switch (__HI(x) & 0x7F800000) {
    case 0x7F800000:
        if (__HI(x) & 0x007FFFFF) {
            return FP_NAN;
        }
        return FP_INFINITE;
    case 0:
        return (__HI(x) & 0x007FFFFF) != 0 ? FP_SUBNORMAL : FP_ZERO;
    }
    return FP_NORMAL;
}

int __signbitd(double x) {
    return __HI(x) & 0x80000000;
}

int __fpclassifyd(double x) {
    switch (__HI(x) & 0x7FF00000) {
    case 0x7FF00000:
        if ((__HI(x) & 0x000FFFFF) || __LO(x)) {
            return FP_NAN;
        }
        return FP_INFINITE;
    case 0:
        if ((__HI(x) & 0x000FFFFF) || __LO(x)) {
            return FP_SUBNORMAL;
        }
        return FP_ZERO;
    }
    return FP_NORMAL;
}
