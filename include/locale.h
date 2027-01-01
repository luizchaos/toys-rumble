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

typedef struct Locale {
    struct Locale* next;
    char name[48];
    const void* collate;
    const LocaleCtype* ctype;
    const void* monetary;
    const void* numeric;
    const void* time;
} Locale;

// How the locale writes the numbers. Only the beginning is described.
typedef struct LocaleConvention {
    char* decimalPoint;
    char* thousandsSeparator;
    char* grouping;
    char* monetary[6];
    char monetaryFormat[7];
    char* internationalSymbol;
    char internationalFormat[7];
} LocaleConvention;

extern LocaleConvention __lconv;
extern Locale _current_locale;

#ifdef __cplusplus
}
#endif

#endif
