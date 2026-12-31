#ifndef GAME_TEXT_MESSAGE_H
#define GAME_TEXT_MESSAGE_H

#include "types.h"
#include <memory>
#include <string>

class CMsgRes;

// The messages of the game, by ID. The high half of an ID is the group, which is a file, and the low half is the index.
#define MESSAGE_GROUP(id) ((id) >> 16)
#define MESSAGE_INDEX(id) ((id) & 0xFFFF)

void InitMessages(u32 groupCount);
void SetMessageFile(int group, std::tr1::shared_ptr<CMsgRes> file);

// `other` when there is no such message
const wchar_t* GetMessageText(int id, const wchar_t* other);
// The second parameter has no use
inline const wchar_t* GetMessageOrEmpty(int id, const wchar_t* = NULL) {
    return GetMessageText(id, L"");
}

// The IDs of the messages that make a date. The names of months and of days of the week have consecutive IDs.
struct DateMessages {
    int firstShortMonth;
    int firstMonth;
    int yearMonthDayFormat; // With the name of the month
    int monthDayFormat;
    int yearMonthDayNumberFormat;
    int monthDayNumberFormat;
    int firstDaySuffix; // Only for the day 1, like in French
    int firstShortWeekday;
    int firstMediumWeekday;
    int firstWeekday;
    int isWeekdayLast; // The text "0" when the weekday is before the date
};

#define DATE_MONTH_NAME 0x01
#define DATE_MEDIUM_WEEKDAY 0x02
#define DATE_NO_YEAR 0x08
#define DATE_WEEKDAY 0x20
#define DATE_SHORT_NAMES 0x40

struct TimeMessages {
    int longSecondFormat;
    int longMinuteFormat;
    int secondFormat;
    int minuteFormat;
    int hourCount; // The text "24" for a clock of 24 hours
    int am;
    int pm;
    int isAmPmLast; // The text "0" when it is before the time
};

#define TIME_LONG 0x01
#define TIME_NO_SECOND 0x08
#define TIME_12_HOURS 0x10
#define TIME_24_HOURS 0x20

void SetDateMessages(const DateMessages& messages);
void SetTimeMessages(const TimeMessages& messages);

void FormatDate(std::wstring& result, int year, int month, int day, u32 flags);
void FormatTime(std::wstring& result, int hour, int minute, int second, u32 flags);

#endif
