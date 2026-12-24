#ifndef STDLIB_H
#define STDLIB_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

int atoi(const char* str);
void* malloc(size_t size) __attribute__((nothrow));
void free(void* memory) __attribute__((nothrow));
int rand(void);
void srand(unsigned int seed);

#ifdef __cplusplus
}
#endif

#endif
