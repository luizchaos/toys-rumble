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

double frexp(double x, int* exponent) {
    int hx, ix, lx;

    hx = __HI(x);
    ix = 0x7FFFFFFF & hx;
    lx = __LO(x);
    *exponent = 0;
    if (ix >= 0x7FF00000 || ((ix | lx) == 0)) {
        return x;
    }
    if (ix < 0x00100000) { // Subnormal
        x *= two54;
        hx = __HI(x);
        ix = hx & 0x7FFFFFFF;
        *exponent = -54;
    }
    *exponent += (ix >> 20) - 1022;
    hx = (hx & 0x800FFFFF) | 0x3FE00000;
    __HI(x) = hx;
    return x;
}
