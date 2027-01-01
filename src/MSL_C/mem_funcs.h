#ifndef MEM_FUNCS_H
#define MEM_FUNCS_H

#include <stddef.h>

// Copy at least 32 bytes, a word at a time. The ones with `rev` start at the end, for the areas that overlap.
void __copy_longs_aligned(void* dst, const void* src, size_t n);
void __copy_longs_rev_aligned(void* dst, const void* src, size_t n);
void __copy_longs_unaligned(void* dst, const void* src, size_t n);
void __copy_longs_rev_unaligned(void* dst, const void* src, size_t n);

#endif
