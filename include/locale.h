#ifndef LOCALE_H
#define LOCALE_H

#ifdef __cplusplus
extern "C" {
#endif

// Character tables of a locale.
typedef struct LocaleCtype {
    char name[8];
    const unsigned short* classMap;
    const unsigned char* upperMap;
    const unsigned char* lowerMap;
    const unsigned short* wideClassMap;
    const unsigned short* wideUpperMap;
    const unsigned short* wideLowerMap;
    int (*decodeChar)(unsigned short* dst, const char* src, unsigned long n);
    int (*encodeChar)(char* dst, unsigned short c);
} LocaleCtype;

typedef struct LocaleCollate {
    char name[8];
    int firstChar;
    int tableSize;
    short flags;
    unsigned short* table;
    unsigned short* wideTable;
} LocaleCollate;

// Where the sign and the symbol go. CHAR_MAX is "not defined".
typedef struct MoneyFormat {
    char fractionDigits;
    char isSymbolFirst;
    char isNegativeSymbolFirst;
    char hasSpace;
    char hasNegativeSpace;
    char signPosition;
    char negativeSignPosition;
} MoneyFormat;

typedef struct LocaleMonetary {
    char name[8];
    char* decimalPoint;
    char* thousandsSeparator;
    char* grouping;
    char* positiveSign;
    char* negativeSign;
    char* symbol;
    MoneyFormat format;
    char* internationalSymbol;
    MoneyFormat internationalFormat;
} LocaleMonetary;

typedef struct LocaleNumeric {
    char name[8];
    char* decimalPoint;
    char* thousandsSeparator;
    char* grouping;
} LocaleNumeric;

typedef struct LocaleTime {
    char name[8];
    const char* amPm;
    const char* dateTimeFormat;
    const char* time12Format;
    const char* dateFormat;
    const char* timeFormat;
    const char* dayNames;
    const char* monthNames;
    char* timeZone;
} LocaleTime;

typedef struct Locale {
    struct Locale* next;
    char name[48];
    LocaleCollate* collate;
    LocaleCtype* ctype;
    LocaleMonetary* monetary;
    LocaleNumeric* numeric;
    LocaleTime* time;
} Locale;

// How the locale writes the numbers
typedef struct LocaleConvention {
    char* decimalPoint;
    char* thousandsSeparator;
    char* grouping;
    char* moneyDecimalPoint;
    char* moneyThousandsSeparator;
    char* moneyGrouping;
    char* positiveSign;
    char* negativeSign;
    char* symbol;
    MoneyFormat format;
    char* internationalSymbol;
    MoneyFormat internationalFormat;
} LocaleConvention;

extern LocaleConvention __lconv;
extern Locale _current_locale;

#ifdef __cplusplus
}
#endif

#endif
