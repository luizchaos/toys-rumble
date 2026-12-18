#ifndef REVOLUTION_DB_H
#define REVOLUTION_DB_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct DBInterface {
    u32 bPresent;
    u32 exceptionMask;
    void (*ExceptionDestination)(void);
    void* exceptionReturn;
} DBInterface;

extern DBInterface* __DBInterface;
extern BOOL DBVerbose;

void DBInit(void);
BOOL __DBIsExceptionMarked(u8 exception);
void DBPrintf(char* format, ...);

#ifdef __cplusplus
}
#endif

#endif
