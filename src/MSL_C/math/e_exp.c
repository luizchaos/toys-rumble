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
static const double halF[2] = {0.5, -0.5};
static const double huge = 1.0e+300;
static const double twom1000 = 9.33263618503218878990e-302; // 2**-1000
static const double o_threshold = 7.09782712893383973096e+02;
static const double u_threshold = -7.45133219101941108420e+02;
static const double ln2HI[2] = {6.93147180369123816490e-01, -6.93147180369123816490e-01};
static const double ln2LO[2] = {1.90821492927058770002e-10, -1.90821492927058770002e-10};
static const double invln2 = 1.44269504088896338700e+00;
static const double P1 = 1.66666666666666019037e-01;
static const double P2 = -2.77777777770155933842e-03;
static const double P3 = 6.61375632143793436117e-05;
static const double P4 = -1.65339022054652515390e-06;
static const double P5 = 4.13813679705723846039e-08;

double __ieee754_exp(double x) {
    double y, hi, lo, c, t;
    int k, xsb;
    unsigned int hx;

    hx = __HI(x);
    xsb = (hx >> 31) & 1;
    hx &= 0x7FFFFFFF;

    if (hx >= 0x40862E42) { // |x| >= 709.78...
        if (hx >= 0x7FF00000) {
            if (((hx & 0xFFFFF) | __LO(x)) != 0) {
                return x + x;
            } else {
                return (xsb == 0) ? x : 0.0;
            }
        }
        if (x > o_threshold) {
            return huge * huge;
        }
        if (x < u_threshold) {
            return twom1000 * twom1000;
        }
    }

    // x = k * ln2 + hi - lo
    if (hx > 0x3FD62E42) { // |x| > 0.5 * ln2
        if (hx < 0x3FF0A2B2) {
            hi = x - ln2HI[xsb];
            lo = ln2LO[xsb];
            k = 1 - xsb - xsb;
        } else {
            k = (int)(invln2 * x + halF[xsb]);
            t = k;
            hi = x - t * ln2HI[0];
            lo = t * ln2LO[0];
        }
        x = hi - lo;
    } else if (hx < 0x3E300000) { // |x| < 2**-28
        if (huge + x > one) {
            return one + x;
        }
    } else {
        k = 0;
    }

    t = x * x;
    c = x - t * (P1 + t * (P2 + t * (P3 + t * (P4 + t * P5))));
    if (k == 0) {
        return one - ((x * c) / (c - 2.0) - x);
    } else {
        y = one - ((lo - (x * c) / (2.0 - c)) - hi);
    }
    if (k >= -1021) {
        __HI(y) += (k << 20);
        return y;
    } else {
        __HI(y) += ((k + 1000) << 20);
        return y * twom1000;
    }
}
