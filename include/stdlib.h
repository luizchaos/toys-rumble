#ifndef STDLIB_H
#define STDLIB_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int quot;
    int rem;
} div_t;

int atoi(const char* str);
unsigned long strtoul(const char* str, char** end, int base);
float strtof(const char* str, char** end);
void* malloc(size_t size) __attribute__((nothrow));
void free(void* memory) __attribute__((nothrow));
div_t div(int numerator, int denominator);
int rand(void);
void srand(unsigned int seed);

#ifdef __cplusplus
}
#endif

#endif
