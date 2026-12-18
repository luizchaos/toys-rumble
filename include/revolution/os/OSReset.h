#ifndef REVOLUTION_OS_OSRESET_H
#define REVOLUTION_OS_OSRESET_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef BOOL (*OSShutdownFunction)(BOOL final, u32 event);

typedef struct OSShutdownFunctionInfo {
    OSShutdownFunction func;
    u32 priority;
    struct OSShutdownFunctionInfo* next;
    struct OSShutdownFunctionInfo* prev;
} OSShutdownFunctionInfo;

void OSRegisterShutdownFunction(OSShutdownFunctionInfo* info);

#ifdef __cplusplus
}
#endif

#endif
