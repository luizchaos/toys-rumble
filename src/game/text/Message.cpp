#include "game/text/Message.h"
#include "ctype.h"
#include "game/text/CMsgRes.h"
#include "revolution/os/OSTime.h"
#include "wchar.h"
#include <vector>

#define TEXT_LENGTH 256

typedef std::vector<std::tr1::shared_ptr<CMsgRes> > FileList;

static std::tr1::shared_ptr<FileList> spFiles;

void InitMessages(u32 groupCount) {
    spFiles.reset(new FileList(groupCount));
}

void SetMessageFile(int group, std::tr1::shared_ptr<CMsgRes> file) {
    if (spFiles && group < static_cast<int>(spFiles->size())) {
        (*spFiles)[group] = file;
    }
}

inline CMsgRes* GetMessageFile(int group) {
    if (spFiles && group >= 0 && group < spFiles->size() && (*spFiles)[group]) {
        return (*spFiles)[group].get();
    }
    return NULL;
}

const wchar_t* GetMessageText(int id, const wchar_t* other) {
    int group = MESSAGE_GROUP(id);
    CMsgRes* file = GetMessageFile(group);
    if (file == NULL) {
        return other;
    }
    const wchar_t* text = file->GetMessage(MESSAGE_INDEX(id));
    if (text == NULL) {
        return other;
    }
    return text;
}

// The options are messages too
inline long GetMessageNumber(int id) {
    return wcstol(GetMessageText(id, L"0"), NULL, 10);
}

inline wchar_t ToUpper(wchar_t c) {
    return c >= 0x100 ? c : _current_locale.ctype->wideUpperMap[c];
}

static DateMessages sDateMessages = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};

static const wchar_t* sMonths[] = {L"1", L"2", L"3", L"4", L"5", L"6", L"7", L"8", L"9", L"10", L"11", L"12"};

// In Japanese, from Sunday
static const wchar_t* sWeekdays[] = {L"\x65E5", L"\x6708", L"\x706B", L"\x6C34", L"\x6728", L"\x91D1", L"\x571F"};

void SetDateMessages(const DateMessages& messages) {
    sDateMessages = messages;
}

void FormatDate(std::wstring& result, int year, int month, int day, u32 flags) {
    wchar_t text[TEXT_LENGTH];

    if (flags & DATE_MONTH_NAME) {
        const wchar_t* monthName = GetMessageText(
            month + ((flags & DATE_SHORT_NAMES) ? sDateMessages.firstShortMonth : sDateMessages.firstMonth) - 1, NULL);
        if (monthName == NULL) {
            monthName = sMonths[month - 1];
        }
        const wchar_t* suffix = day == 1 ? GetMessageText(sDateMessages.firstDaySuffix, L"") : L"";

        if (flags & DATE_NO_YEAR) {
            const wchar_t* format = GetMessageText(sDateMessages.monthDayFormat, L"%1$ls/%2$d");
            swprintf(text, TEXT_LENGTH, format, monthName, day, suffix);
        } else {
            const wchar_t* format = GetMessageText(sDateMessages.yearMonthDayFormat, L"%1$d/%2$ls/%3$d");
            swprintf(text, TEXT_LENGTH, format, year, monthName, day, suffix);
        }
    } else if (flags & DATE_NO_YEAR) {
        const wchar_t* format = GetMessageText(sDateMessages.monthDayNumberFormat, L"%1$d/%2$d");
        swprintf(text, TEXT_LENGTH, format, month, day);
    } else {
        const wchar_t* format = GetMessageText(sDateMessages.yearMonthDayNumberFormat, L"%1$d/%2$d/%3$d");
        swprintf(text, TEXT_LENGTH, format, year, month, day);
    }

    if (!(flags & DATE_WEEKDAY)) {
        result = text;
    } else {
        OSCalendarTime time;
        memset(&time, 0, sizeof(time));
        time.year = year;
        time.mon = month - 1;
        time.mday = day;
        OSTicksToCalendarTime(OSCalendarTimeToTicks(&time), &time);
        const int weekday = time.wday;

        const wchar_t* weekdayName =
            GetMessageText(weekday + ((flags & DATE_SHORT_NAMES)      ? sDateMessages.firstShortWeekday
                                      : (flags & DATE_MEDIUM_WEEKDAY) ? sDateMessages.firstMediumWeekday
                                                                      : sDateMessages.firstWeekday),
                           NULL);
        if (weekdayName == NULL) {
            weekdayName = sWeekdays[weekday];
        }

        if (GetMessageNumber(sDateMessages.isWeekdayLast) == 0) {
            result = std::wstring(weekdayName) + L' ' + text;
        } else {
            result = std::wstring(text) + L' ' + weekdayName;
        }
    }

    result[0] = ToUpper(result[0]);
}

static TimeMessages sTimeMessages = {-1, -1, -1, -1, -1, -1, -1, -1};

void SetTimeMessages(const TimeMessages& messages) {
    sTimeMessages = messages;
}

void FormatTime(std::wstring& result, int hour, int minute, int second, u32 flags) {
    wchar_t text[TEXT_LENGTH];

    const wchar_t* amPm;
    int hourCount;
    if (flags & TIME_12_HOURS) {
        hourCount = 12;
    } else if (flags & TIME_24_HOURS) {
        hourCount = 24;
    } else {
        hourCount = GetMessageNumber(sTimeMessages.hourCount) == 24 ? 24 : 12;
    }

    int shownHour = hour % hourCount;
    if (hourCount == 12 && shownHour == 0) {
        shownHour = 12;
    }

    if (flags & TIME_LONG) {
        if (flags & TIME_NO_SECOND) {
            const wchar_t* format = GetMessageText(sTimeMessages.longMinuteFormat, L"%d:%02d");
            swprintf(text, TEXT_LENGTH, format, shownHour, minute);
        } else {
            const wchar_t* format = GetMessageText(sTimeMessages.longSecondFormat, L"%d:%02d:%02d");
            swprintf(text, TEXT_LENGTH, format, shownHour, minute, second);
        }
    } else if (flags & TIME_NO_SECOND) {
        const wchar_t* format = GetMessageText(sTimeMessages.minuteFormat, L"%d:%02d");
        swprintf(text, TEXT_LENGTH, format, shownHour, minute);
    } else {
        const wchar_t* format = GetMessageText(sTimeMessages.secondFormat, L"%d:%02d:%02d");
        swprintf(text, TEXT_LENGTH, format, shownHour, minute, second);
    }

    if (hourCount == 24) {
        result = text;
        return;
    }

    if (hour < 12) {
        amPm = GetMessageText(sTimeMessages.am, L"AM");
    } else {
        amPm = GetMessageText(sTimeMessages.pm, L"PM");
    }
    if (GetMessageNumber(sTimeMessages.isAmPmLast) == 0) {
        result = std::wstring(amPm) + L' ' + text;
    } else {
        result = std::wstring(text) + L' ' + amPm;
    }
}
