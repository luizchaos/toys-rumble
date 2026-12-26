#ifndef STDDEF_H
#define STDDEF_H

#include "types.h"

typedef unsigned long size_t;
typedef long ptrdiff_t;

#define offsetof(type, member) ((unsigned long)&(((type*)0)->member))

#endif
