#include "revolution/fa_system.h"
#include "revolution/os/OSTime.h"

FaSystem gFaSystem;

void FaSystemInit(void) {
    FaRequestInit();
}

s32 FaSystemGetContext(s32* context) {
    *context = gFaVolumeSet.currentContext;
    return 0;
}

void FaSystemGetTime(FaDate* date, FaTime* time) {
    OSCalendarTime calendar;
    OSTicksToCalendarTime(OSGetTime(), &calendar);
    date->year = calendar.year;
    date->month = calendar.mon + 1;
    date->day = calendar.mday;
    time->hour = calendar.hour;
    time->minute = calendar.min;
    time->second = calendar.sec;
    time->millisecond = 1;
}
