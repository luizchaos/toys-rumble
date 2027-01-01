/*
 * ====================================================
 * Copyright (C) 1993-2004 by Sun Microsystems, Inc. All rights reserved.
 *
 * Permission to use, copy, modify, and distribute this
 * software is freely granted, provided that this notice
 * is preserved.
 * ====================================================
 */

#ifndef FDLIBM_H
#define FDLIBM_H

#include <math.h>

// The math library is the Freely Distributable LIBM, whose sources are public. This header has what its parts share.
// The notice above covers the files of src/MSL_C/math that have it.

#ifdef __cplusplus
extern "C" {
#endif

// The two words of a double: the sign, the exponent and 20 bits of the mantissa are in the first one
#define __HI(x) (*(int*)&(x))
#define __LO(x) (*(1 + (int*)&(x)))
#define __HIp(x) (*(int*)(x))
#define __LOp(x) (*(1 + (int*)(x)))

extern int __float_nan[];
extern int __float_huge[];
extern int __double_huge[];

#define NAN (*(float*)__float_nan)
#define INFINITY (*(float*)__float_huge)
#define HUGE_VAL (*(double*)__double_huge)

double copysign(double x, double y);
double scalbn(double x, int n);

// The functions behind the public ones
double __ieee754_asin(double x);
double __ieee754_atan2(double y, double x);
double __ieee754_exp(double x);
double __ieee754_fmod(double x, double y);
double __ieee754_log(double x);
double __ieee754_log10(double x);
double __ieee754_pow(double x, double y);
double __ieee754_sqrt(double x);

// `y` is the tail of `x`: what is left of it below the precision of a double
double __kernel_sin(double x, double y, int hasTail);
double __kernel_cos(double x, double y);
double __kernel_tan(double x, double y, int k); // -1 in `k` gives -1 / tan

// The rest of `x` by pi/2 and its tail in `y`. Return the last bits of the quotient.
int __ieee754_rem_pio2(double x, double* y);
int __kernel_rem_pio2(double* x, double* y, int e0, int nx, int precision, const int* twoOverPi);

#ifdef __cplusplus
}
#endif

#endif
