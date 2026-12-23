#ifndef STDDEF_H
#define STDDEF_H

#include "types.h"

#define offsetof(type, member) ((unsigned long)&(((type*)0)->member))

#endif
