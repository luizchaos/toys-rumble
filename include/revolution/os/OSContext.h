#ifndef REVOLUTION_OS_OSCONTEXT_H
#define REVOLUTION_OS_OSCONTEXT_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OSContext OSContext;

void OSDumpContext(OSContext* context);

#ifdef __cplusplus
}
#endif

#endif
