#include "revolution/os/OSTime.h"
#include "revolution/os/OSInterrupt.h"

#define OS_SYSTEM_TIME_BASE (*(OSTime*)0x800030D8)

#define DAYS_IN_YEAR 365
#define SECONDS_IN_DAY 86400
#define SECONDS_IN_YEAR (SECONDS_IN_DAY * DAYS_IN_YEAR)
#define DAYS_BEFORE_2000 (2000 * 365 + (2000 + 3) / 4 - (2000 - 1) / 100 + (2000 - 1) / 400)

static int YearDays[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
static int LeapYearDays[12] = {0, 31, 60, 91, 121, 152, 182, 213, 244, 274, 305, 335};

asm OSTime OSGetTime(void) {
    nofralloc
@retry:
    mftbu r3
    mftb r4
    mftbu r5
    cmpw r3, r5
    bne @retry
    blr
}

asm OSTick OSGetTick(void) {
    nofralloc
    mftb r3
    blr
}

OSTime __OSGetSystemTime(void) {
    BOOL level = OSDisableInterrupts();
    OSTime now = OS_SYSTEM_TIME_BASE + OSGetTime();
    OSRestoreInterrupts(level);
    return now;
}

OSTime __OSTimeToSystemTime(OSTime time) {
    BOOL level = OSDisableInterrupts();
    OSTime result = OS_SYSTEM_TIME_BASE + time;
    OSRestoreInterrupts(level);
    return result;
}

static BOOL IsLeapYear(int year) {
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

static int LeapDaysBefore(int year) {
    if (year < 1) {
        return 0;
    }
    return (year + 3) / 4 - (year - 1) / 100 + (year - 1) / 400;
}

static void SplitDays(int days, OSCalendarTime* td) {
    int year;
    int start;
    int month;
    int* table;

    td->wday = (days + 6) % 7;

    for (year = days / DAYS_IN_YEAR; days < (start = year * DAYS_IN_YEAR + LeapDaysBefore(year)); year--) {
    }
    days -= start;
    td->year = year;
    td->yday = days;

    table = IsLeapYear(year) ? LeapYearDays : YearDays;
    for (month = 12; days < table[--month];) {
    }
    td->mon = month;
    td->mday = days - table[month] + 1;
}

void OSTicksToCalendarTime(OSTime ticks, OSCalendarTime* td) {
    int days;
    int secs;
    OSTime part;

    part = ticks % OSSecondsToTicks(1);
    if (part < 0) {
        part += OSSecondsToTicks(1);
    }

    td->usec = (int)(OSTicksToMicroseconds(part) % 1000);
    td->msec = (int)(OSTicksToMilliseconds(part) % 1000);

    ticks -= part;
    days = (int)(OSTicksToSeconds(ticks) / SECONDS_IN_DAY + DAYS_BEFORE_2000);
    secs = (int)(OSTicksToSeconds(ticks) % SECONDS_IN_DAY);
    if (secs < 0) {
        days -= 1;
        secs += SECONDS_IN_DAY;
    }

    SplitDays(days, td);
    td->hour = secs / 60 / 60;
    td->min = secs / 60 % 60;
    td->sec = secs % 60;
}

OSTime OSCalendarTimeToTicks(OSCalendarTime* td) {
    OSTime secs;
    int carry;
    int month;
    int year;

    carry = td->mon / 12;
    month = td->mon - carry * 12;
    if (month < 0) {
        month += 12;
        carry--;
    }
    year = td->year + carry;

    secs = (OSTime)SECONDS_IN_YEAR * year
         + (OSTime)SECONDS_IN_DAY * (LeapDaysBefore(year) + (IsLeapYear(year) ? LeapYearDays : YearDays)[month] + td->mday - 1)
         + (OSTime)(60 * 60) * td->hour
         + (OSTime)60 * td->min
         + td->sec
         - (OSTime)SECONDS_IN_DAY * DAYS_BEFORE_2000;

    return OSSecondsToTicks(secs) + OSMillisecondsToTicks((OSTime)td->msec) + OSMicrosecondsToTicks((OSTime)td->usec);
}
