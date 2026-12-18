#include "types.h"

#define OS_MODULE_HEAD (*(u32*)0x800030C8)
#define OS_MODULE_TAIL (*(u32*)0x800030CC)
#define OS_STRING_TABLE (*(u32*)0x800030D0)

void __OSModuleInit(void) {
    OS_MODULE_TAIL = 0;
    OS_MODULE_HEAD = 0;
    OS_STRING_TABLE = 0;
}
