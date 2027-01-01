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

#define C1 4.16666666666666019037e-02
#define C2 -1.38888888888741095749e-03
#define C3 2.48015872894767294178e-05
#define C4 -2.75573143513906633035e-07
#define C5 2.08757232129817482790e-09
#define C6 -1.13596475577881948265e-11

double __kernel_cos(double x, double y) {
    double a, hz, z, r, qx;
    int ix = __HI(x) & 0x7FFFFFFF;
    if (ix < 0x3E400000) { // |x| < 2**-27
        if ((int)x == 0) {
            return 1.0;
        }
    }
    z = x * x;
    r = z * (C1 + z * (C2 + z * (C3 + z * (C4 + z * (C5 + z * C6)))));
    if (ix < 0x3FD33333) { // |x| < 0.3
        return 1.0 - (0.5 * z - (z * r - x * y));
    } else {
        if (ix > 0x3FE90000) {
            qx = 0.28125;
        } else {
            __HI(qx) = ix - 0x00200000; // x / 4
            __LO(qx) = 0;
        }
        hz = 0.5 * z - qx;
        a = 1.0 - qx;
        return a - (hz - (z * r - x * y));
    }
}
