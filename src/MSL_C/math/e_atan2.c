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

#define TINY 1.0e-300
#define PI 3.1415926535897931160E+00
#define PI_LO 1.2246467991473531772E-16
#define PI_O_2 1.5707963267948965580E+00
#define PI_O_4 7.8539816339744827900E-01

double __ieee754_atan2(double y, double x) {
    double z;
    int k, m, hx, hy, ix, iy;
    unsigned int lx, ly;

    hx = __HI(x);
    ix = hx & 0x7FFFFFFF;
    lx = __LO(x);
    hy = __HI(y);
    iy = hy & 0x7FFFFFFF;
    ly = __LO(y);
    if (((ix | ((lx | -lx) >> 31)) > 0x7FF00000) || ((iy | ((ly | -ly) >> 31)) > 0x7FF00000)) {
        return x + y; // One is not a number
    }
    if (((hx - 0x3FF00000) | lx) == 0) {
        return atan(y); // x = 1
    }
    m = ((hy >> 31) & 1) | ((hx >> 30) & 2); // 2 * sign of x + sign of y

    if ((iy | ly) == 0) { // y = 0
        switch (m) {
        case 0:
        case 1:
            return y;
        case 2:
            return PI + TINY;
        case 3:
            return -PI - TINY;
        }
    }
    if ((ix | lx) == 0) { // x = 0
        if (hy < 0) {
            return -PI_O_2 - TINY;
        } else {
            return PI_O_2 + TINY;
        }
    }

    if (ix == 0x7FF00000) { // x is infinite
        if (iy == 0x7FF00000) {
            switch (m) {
            case 0:
                return PI_O_4 + TINY;
            case 1:
                return -PI_O_4 - TINY;
            case 2:
                return 3.0 * PI_O_4 + TINY;
            case 3:
                return -3.0 * PI_O_4 - TINY;
            }
        } else {
            switch (m) {
            case 0:
                return 0.0;
            case 1:
                return -0.0;
            case 2:
                return PI + TINY;
            case 3:
                return -PI - TINY;
            }
        }
    }
    if (iy == 0x7FF00000) {
        return (hy < 0) ? -PI_O_2 - TINY : PI_O_2 + -TINY;
    }

    k = (iy - ix) >> 20;
    if (k > 60) {
        z = PI_O_2 + 0.5 * PI_LO; // |y / x| > 2**60
    } else if (hx < 0 && k < -60) {
        z = 0.0; // |y| / x < -2**60
    } else {
        z = atan(__fabs(y / x));
    }
    switch (m) {
    case 0:
        return z;
    case 1:
        __HI(z) ^= 0x80000000;
        return z;
    case 2:
        return PI - (z - PI_LO);
    default:
        return (z - PI_LO) - PI;
    }
}
