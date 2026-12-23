#include "revolution/sc.h"
#include "string.h"

// setting.txt, still encrypted: scsystem.c reads it to this fixed address
#define PRODUCT_INFO ((u8*)0x80003800)
#define PRODUCT_INFO_SIZE 0x100
#define PRODUCT_INFO_SEED 0x73B5DBFA

#define ROTATE_LEFT(value) ((u32)(((value) >> 31) | ((value) << 1)))

#define CASE_MASK 0xDF

typedef struct AreaName {
    s8 area;
    char name[4];
} AreaName;

typedef struct RegionName {
    s8 region;
    char name[3];
} RegionName;

static AreaName ProductAreaAndStringTbl[] = {
    {0, "JPN"}, {1, "USA"}, {2, "EUR"}, {3, "AUS"}, {4, "BRA"},  {5, "TWN"},  {5, "ROC"},
    {6, "KOR"}, {7, "HKG"}, {8, "ASI"}, {9, "LTN"}, {10, "SAF"}, {11, "CHN"}, {-1},
};

static BOOL GetProductAreaName(char* buffer, u32 size) {
    return __SCF1("AREA", buffer, size);
}

// Decrypts the product information and copies the value of "keyword=value"
BOOL __SCF1(const char* keyword, char* buffer, u32 size) {
    BOOL found = FALSE;
    u8* info = PRODUCT_INFO;
    u32 infoSize = PRODUCT_INFO_SIZE, i, seed = PRODUCT_INFO_SEED, matched = 0;
    u8 c;
    u32 length = 0;

    for (i = 0; i < infoSize; i++) {
        c = info[i];
        if (c != 0) {
            c ^= seed;
            if (keyword[matched] == '\0') {
                if (c == '=') {
                    found = TRUE;
                    break;
                }
            }
            if (((keyword[matched] ^ c) & CASE_MASK) == 0) {
                matched++;
            } else {
                matched = 0;
            }
        }
        seed = ROTATE_LEFT(seed);
    }

    if (found) {
        i++;
        while (i < infoSize && length < size) {
            seed = ROTATE_LEFT(seed);
            c = info[i];
            if (c != 0) {
                c ^= seed;
                if (c == '\r' || c == '\n') {
                    c = 0;
                }
            }
            buffer[length] = (char)c;
            length++;
            if (c == 0) {
                return TRUE;
            }
            i++;
        }
    }
    return FALSE;
}

s8 SCGetProductArea(void) {
    char name[4];
    AreaName* entry = ProductAreaAndStringTbl;

    if (GetProductAreaName(name, sizeof(name))) {
        while (entry->area != -1) {
            if (strcmp(entry->name, name) == 0) {
                return entry->area;
            }
            entry++;
        }
    }
    return -1;
}

static RegionName ProductGameRegionAndStringTbl[] = {
    {0, "JP"}, {1, "US"}, {2, "EU"}, {4, "KR"}, {5, "CN"}, {-1},
};

s8 SCGetProductGameRegion(void) {
    char name[3];
    RegionName* entry = ProductGameRegionAndStringTbl;

    if (__SCF1("GAME", name, sizeof(name))) {
        while (entry->region != -1) {
            if (strcmp(entry->name, name) == 0) {
                return entry->region;
            }
            entry++;
        }
    }
    return -1;
}
