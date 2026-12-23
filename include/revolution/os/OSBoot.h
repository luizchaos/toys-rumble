#ifndef REVOLUTION_OS_OSBOOT_H
#define REVOLUTION_OS_OSBOOT_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define OS_APP_TYPE_IPL 0x40
#define OS_APP_TYPE_DVD 0x80

typedef struct OSIOSRev {
    u8 reserved;
    u8 major;
    u8 minor;
    u8 micro;
    u8 month;
    u8 date;
    u16 year;
} OSIOSRev;

typedef struct OSExecParams {
    BOOL valid;
    u32 restartCode;
    u32 bootDol;
    void* regionStart;
    void* regionEnd;
    BOOL argsUseDefault;
    void* argsAddr;
} OSExecParams;

extern OSExecParams __OSRebootParams;
extern BOOL __OSInIPL;
extern BOOL __OSInNandBoot;
extern BOOL __OSInReboot;

void OSInit(void);
void __OSGetIOSRev(OSIOSRev* rev);
u32 OSGetConsoleType(void);
u8 OSGetAppType(void);
const char* OSGetAppGamename(void);
void OSRegisterVersion(const char* version);
void __OSGetExecParams(OSExecParams* params);
void __OSLaunchMenu(void);
void __OSBootDol(u32 dolOffset, u32 restartCode, char* const argv[]);

#ifdef __cplusplus
}
#endif

#endif
