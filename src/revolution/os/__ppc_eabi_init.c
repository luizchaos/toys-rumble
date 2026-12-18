#include "types.h"

typedef void (*StaticHook)(void);

extern StaticHook _ctors[];
extern StaticHook _dtors[];

void __OSPSInit(void);
void __OSFPRInit(void);
void __OSCacheInit(void);
void PPCHalt(void);

static void __init_cpp(void);

__declspec(section ".init") asm void __init_hardware(void) {
    nofralloc
    mfmsr r0
    ori r0, r0, 0x2000
    mtmsr r0
    mflr r31
    bl __OSPSInit
    bl __OSFPRInit
    bl __OSCacheInit
    mtlr r31
    blr
}

__declspec(section ".init") asm void __flush_cache(register void* addr, register u32 size) {
    nofralloc
    lis r5, 0xFFFF
    ori r5, r5, 0xFFF1
    and r5, r5, addr
    subf r3, r5, addr
    add size, size, r3
@next_block:
    dcbst r0, r5
    sync
    icbi r0, r5
    addic r5, r5, 8
    subic. size, size, 8
    bge @next_block
    isync
    blr
}

asm void __init_user(void) {
    fralloc
    bl __init_cpp
    frfree
    blr
}

static void __init_cpp(void) {
    StaticHook* hook;

    for (hook = _ctors; *hook != NULL; hook++) {
        (*hook)();
    }
}

__declspec(weak) void exit(int status) {
    StaticHook* hook;

    for (hook = _dtors; *hook != NULL; hook++) {
        (*hook)();
    }
    PPCHalt();
}
