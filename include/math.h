#ifndef MATH_H
#define MATH_H

#ifdef __cplusplus
extern "C" {
#endif

double asin(double x);
double atan(double x);
double ceil(double x);
double cos(double x);
double floor(double x);
double fmod(double x, double y);
double pow(double x, double y);
double sin(double x);
double sqrt(double x);
double tan(double x);
float roundf(float x);

static inline double fabs(double x) {
    return __fabs(x);
}

static inline float fabsf(float x) {
    return (float)__fabs(x);
}

static inline float powf(float x, float y) {
    return (float)pow(x, y);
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
