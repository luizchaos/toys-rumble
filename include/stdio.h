#ifndef STDIO_H
#define STDIO_H

#include "stdarg.h"
#include "string.h"

#ifdef __cplusplus
extern "C" {
#endif

int sprintf(char* str, const char* format, ...);
int snprintf(char* str, size_t size, const char* format, ...) __attribute__((nothrow));
int vprintf(const char* format, va_list args);
int vsnprintf(char* str, size_t size, const char* format, va_list args);

// Only the length of the text
int __count_printf(const char* format, va_list args);

#ifdef __cplusplus
}
#endif

#endif
