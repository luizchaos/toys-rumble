#include "revolution/gd.h"

#include "revolution/os.h"

typedef void (*GDOverflowCallback)(void);

GDLObj* __GDCurrentDL = NULL;
static GDOverflowCallback sOverflowCallback = NULL;

void GDInitGDLObj(GDLObj* list, void* start, u32 length) {
    list->start = start;
    list->ptr = (u8*)start;
    list->top = (u8*)start + length;
    list->length = length;
}

void GDFlushCurrToMem(void) {
    DCFlushRange(__GDCurrentDL->start, __GDCurrentDL->length);
}

void GDPadCurr32(void) {
    u32 position = (u32)__GDCurrentDL->ptr & 31;
    if (position != 0) {
        for (; position < 32; position++) {
            __GDWrite(0);
        }
    }
}

void GDOverflowed(void) {
    if (sOverflowCallback != NULL) {
        sOverflowCallback();
    }
}
