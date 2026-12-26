#include "game/text/Locale.h"
#include "revolution/os.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSFont.h"
#include "revolution/sc.h"
#include "revolution/vi.h"

static const char* sRegionNames[] = {
    "JPN", "USA", "EUR", "AUS", "BRA", "TWN", "KOR", "CHN", "HKG", "ASI", "LTN", "SAF", "ALL", NULL,
};

// By language
static const char* sLocales[] = {
    "ja_JP", "en_GB", "de_DE", "fr_FR", "es_ES", "it_IT", "nl_NL", "zh_CN", "zh_TW", "ko_KR", NULL,
};

static char sLocaleUSA[] = "en_US";
static char sLocaleAustralia[] = "en_AU";
static char sLocaleCanada[] = "fr_CA";

static Region sConsoleRegion = REGION_UNKNOWN;
static Region sGameRegion = REGION_UNKNOWN;
static int sConsoleLanguage = -1;
static int sGameLanguage = -1;
static const char* sGameLocale = NULL;
static const char* sConsoleLocale = NULL;

const char* GetRegionName(Region region) {
    return sRegionNames[region];
}

Region GetConsoleRegion() {
    if (sConsoleRegion != REGION_UNKNOWN) {
        return sConsoleRegion;
    }

    switch (VIGetTvFormat()) {
        case VI_NTSC:
            switch (OSGetFontEncode()) {
                case OS_FONT_ENCODE_SJIS:
                    return sConsoleRegion = REGION_JAPAN;
                case OS_FONT_ENCODE_ANSI:
                    return sConsoleRegion = REGION_USA;
            }
            break;
        case VI_PAL:
        case VI_EURGB60:
            return sConsoleRegion = REGION_EUROPE;
        case VI_MPAL:
            return sConsoleRegion = REGION_BRAZIL;
    }
    return sConsoleRegion;
}

// `code` is the last letter of the game ID
static inline Region GetRegionFromCode(char code) {
    switch (code) {
        case 'J':
            return REGION_JAPAN;
        case 'E':
            return REGION_USA;
        case 'P':
        case 'D':
        case 'F':
        case 'I':
        case 'S':
            return REGION_EUROPE;
        case 'U':
            return REGION_AUSTRALIA;
        case 'K':
            return REGION_KOREA;
        case 'A':
            return REGION_ALL;
    }
    return REGION_JAPAN;
}

Region GetGameRegion() {
    if (sGameRegion != REGION_UNKNOWN) {
        return sGameRegion;
    }
    return sGameRegion = GetRegionFromCode(OSGetAppGamename()[3]);
}

int GetConsoleLanguage() {
    if (sConsoleLanguage >= 0) {
        return sConsoleLanguage;
    }
    return sConsoleLanguage = SCGetLanguage();
}

int GetGameLanguage() {
    if (sGameLanguage >= 0) {
        return sGameLanguage;
    }

    switch (GetGameRegion()) {
        case REGION_ALL:
            sGameLanguage = SCGetLanguage();
            switch (sGameLanguage) {
                case SC_LANG_JAPANESE:
                case SC_LANG_ENGLISH:
                case SC_LANG_GERMAN:
                case SC_LANG_FRENCH:
                case SC_LANG_SPANISH:
                case SC_LANG_ITALIAN:
                    return sGameLanguage;
            }
            return sGameLanguage = SC_LANG_ENGLISH;
        case REGION_JAPAN:
            return sGameLanguage = SC_LANG_JAPANESE;
        case REGION_USA:
            return sGameLanguage = SC_LANG_ENGLISH;
        case REGION_EUROPE:
            sGameLanguage = SCGetLanguage();
            switch (sGameLanguage) {
                case SC_LANG_ENGLISH:
                case SC_LANG_GERMAN:
                case SC_LANG_FRENCH:
                case SC_LANG_SPANISH:
                case SC_LANG_ITALIAN:
                    return sGameLanguage;
            }
            return sGameLanguage = SC_LANG_ENGLISH;
        case REGION_AUSTRALIA:
            return sGameLanguage = SC_LANG_ENGLISH;
        case REGION_TAIWAN:
        case REGION_HONG_KONG:
            return sGameLanguage = SC_LANG_TRADITIONAL_CHINESE;
        case REGION_KOREA:
            return sGameLanguage = SC_LANG_KOREAN;
        case REGION_CHINA:
            return sGameLanguage = SC_LANG_SIMPLIFIED_CHINESE;
        case REGION_LATIN_AMERICA:
            return sGameLanguage = SC_LANG_SPANISH;
    }
    return sGameLanguage = SC_LANG_ENGLISH;
}

// The region where the game runs
static inline Region GetCurrentRegion() {
    Region region = GetGameRegion();
    if (region == REGION_ALL) {
        region = GetConsoleRegion();
    }
    return region;
}

static inline const char* GetLocale(Region region, int language) {
    if (region == REGION_EUROPE) {
        return sLocales[language];
    }

    switch (language) {
        case SC_LANG_ENGLISH:
            switch (region) {
                case REGION_USA:
                case REGION_BRAZIL:
                    return sLocaleUSA;
                case REGION_AUSTRALIA:
                    return sLocaleAustralia;
            }
            break;
        case SC_LANG_FRENCH:
            if (region == REGION_USA) {
                return sLocaleCanada;
            }
            break;
    }
    return sLocales[language];
}

const char* GetGameLocale() {
    if (sGameLocale == NULL) {
        const Region region = GetCurrentRegion();
        const int language = GetGameLanguage();
        sGameLocale = GetLocale(region, language);
    }
    return sGameLocale;
}

const char* GetConsoleLocale() {
    if (sConsoleLocale == NULL) {
        const Region region = GetCurrentRegion();
        const int language = GetConsoleLanguage();
        sConsoleLocale = GetLocale(region, language);
    }
    return sConsoleLocale;
}
