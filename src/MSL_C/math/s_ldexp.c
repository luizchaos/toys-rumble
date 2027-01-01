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

#define two54 1.80143985094819840000e+16
#define twom54 5.55111512312578270212e-17
#define big 1.0e+300
#define tiny 1.0e-300

double ldexp(double x, int n) {
    int k, hx, lx;

    if (!isfinite(x) || x == 0.0) {
        return x;
    }
    hx = __HI(x);
    lx = __LO(x);
    k = (hx & 0x7FF00000) >> 20;
    if (k == 0) { // Subnormal
        if ((lx | (hx & 0x7FFFFFFF)) == 0) {
            return x;
        }
        x *= two54;
        hx = __HI(x);
        k = ((hx & 0x7FF00000) >> 20) - 54;
        if (n < -50000) {
            return tiny * x;
        }
    }
    if (k == 0x7FF) {
        return x + x;
    }
    k = k + n;
    if (k > 0x7FE) {
        return big * copysign(big, x);
    }
    if (k > 0) {
        __HI(x) = (hx & 0x800FFFFF) | (k << 20);
        return x;
    }
    if (k <= -54) {
        if (n > 50000) {
            return big * copysign(big, x);
        } else {
            return tiny * copysign(tiny, x);
        }
    }
    k += 54;
    __HI(x) = (hx & 0x800FFFFF) | (k << 20);
    return x * twom54;
}
