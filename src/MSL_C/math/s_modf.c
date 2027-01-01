/*
 * ====================================================
 * Copyright (C) 1993-2004 by Sun Microsystems, Inc. All rights reserved.
 *
 * Permission to use, copy, modify, and distribute this
 * software is freely granted, provided that this notice
 * is preserved.
 * ====================================================
 */

#include "fdlibm.h"

static const double one = 1.0;

double modf(double x, double* whole) {
    int i0, i1, j0;
    unsigned int i;

    i0 = __HI(x);
    i1 = __LO(x);
    j0 = ((i0 >> 20) & 0x7FF) - 0x3FF;
    if (j0 < 20) {
        if (j0 < 0) { // |x| < 1
            __HIp(whole) = i0 & 0x80000000;
            __LOp(whole) = 0;
            return x;
        } else {
            i = 0x000FFFFF >> j0;
            if (((i0 & i) | i1) == 0) {
                *whole = x;
                __HI(x) &= 0x80000000;
                __LO(x) = 0;
                return x;
            } else {
                __HIp(whole) = i0 & (~i);
                __LOp(whole) = 0;
                return x - *whole;
            }
        }
    } else if (j0 > 51) { // There is no fraction
        *whole = x * one;
        __HI(x) &= 0x80000000;
        __LO(x) = 0;
        return x;
    } else {
        i = 0xFFFFFFFF >> (j0 - 20);
        if ((i1 & i) == 0) {
            *whole = x;
            __HI(x) &= 0x80000000;
            __LO(x) = 0;
            return x;
        } else {
            __HIp(whole) = i0;
            __LOp(whole) = i1 & (~i);
            return x - *whole;
        }
    }
}
