#ifndef STRING_H
#define STRING_H

#include "stddef.h"

#ifdef __cplusplus
extern "C" {
#endif

void* memcpy(void* dst, const void* src, size_t n) __attribute__((nothrow));
void* memset(void* dst, int c, size_t n) __attribute__((nothrow));
void* memmove(void* dst, const void* src, size_t n) __attribute__((nothrow));
int memcmp(const void* lhs, const void* rhs, size_t n) __attribute__((nothrow));
void* memchr(const void* data, int c, size_t n);
void* __memrchr(const void* data, int c, size_t n); // From the end
size_t strlen(const char* str) __attribute__((nothrow));
char* strchr(const char* str, int c) __attribute__((nothrow));
char* strstr(const char* str, const char* part);
char* strcpy(char* dst, const char* src) __attribute__((nothrow));
char* strncpy(char* dst, const char* src, size_t n) __attribute__((nothrow));
char* strncat(char* dst, const char* src, size_t n) __attribute__((nothrow));
char* strcat(char* dst, const char* src) __attribute__((nothrow));
int strcmp(const char* lhs, const char* rhs) __attribute__((nothrow));
int stricmp(const char* lhs, const char* rhs);
int __msl_strnicmp(const char* lhs, const char* rhs, int n);
int strncasecmp(const char* lhs, const char* rhs, size_t n);
int strncmp(const char* lhs, const char* rhs, size_t n) __attribute__((nothrow));

#ifdef __cplusplus
}
#endif

#endif
