#ifndef REVOLUTION_OS_OSFATAL_H
#define REVOLUTION_OS_OSFATAL_H

#include "revolution/gx.h"

#ifdef __cplusplus
extern "C" {
#endif

void OSFatal(GXColor foreground, GXColor background, const char* msg);

#ifdef __cplusplus
}
#endif

#endif
