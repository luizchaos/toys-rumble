#ifndef GAME_TEXT_LOCALE_H
#define GAME_TEXT_LOCALE_H

enum Region {
    REGION_JAPAN,
    REGION_USA,
    REGION_EUROPE,
    REGION_AUSTRALIA,
    REGION_BRAZIL,
    REGION_TAIWAN,
    REGION_KOREA,
    REGION_CHINA,
    REGION_HONG_KONG,
    REGION_ASIA,
    REGION_LATIN_AMERICA,
    REGION_SOUTH_AFRICA,
    REGION_ALL,
    REGION_UNKNOWN,
};

const char* GetRegionName(Region region); // Like "JPN"

Region GetConsoleRegion();
Region GetGameRegion(); // From the game ID

// As a SC_LANG. The language of the game is one that its region has.
int GetConsoleLanguage();
int GetGameLanguage();

// Like "en_US", for the region of the game
const char* GetGameLocale();
const char* GetConsoleLocale();

#endif
