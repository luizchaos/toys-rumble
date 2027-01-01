#ifndef MATH_H
#define MATH_H

#ifdef __cplusplus
extern "C" {
#endif

double asin(double x);
double atan(double x);
double ceil(double x) __attribute__((nothrow));
double cos(double x);
double atan2(double y, double x);
double floor(double x);
double fmod(double x, double y);
double frexp(double x, int* exponent);
double ldexp(double x, int exponent);
double modf(double x, double* whole);
double pow(double x, double y);
double sin(double x);
double log(double x);
double log10(double x);
double exp(double x);
double nan(const char* tag);
double sqrt(double x);
double tan(double x);
float roundf(float x);

int __fpclassifyf(float x);
int __fpclassifyd(double x);
int __signbitd(double x);

#define FP_NAN 1
#define FP_INFINITE 2
#define FP_ZERO 3
#define FP_NORMAL 4
#define FP_SUBNORMAL 5

#define fpclassify(x) ((sizeof(x) == sizeof(float)) ? __fpclassifyf((float)(x)) : __fpclassifyd((double)(x)))
#define isfinite(x) (fpclassify(x) > FP_INFINITE)

static inline double fabs(double x) {
    return __fabs(x);
}

static inline float fabsf(float x) {
    return (float)__fabs(x);
}

static inline float powf(float x, float y) {
    return (float)pow(x, y);
}

static inline float log10f(float x) {
    return (float)log10(x);
}

static inline float cosf(float x) {
    return (float)cos(x);
}

static inline float tanf(float x) {
    return (float)tan(x);
}

static inline float ceilf(float x) {
    return (float)ceil(x);
}

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
inline float ceil(float x) {
    return (float)ceil((double)x);
}
#endif

#endif
