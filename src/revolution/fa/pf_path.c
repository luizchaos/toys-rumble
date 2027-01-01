#include "revolution/fa_internal.h"

#define LOWER_TO_UPPER ('a' - 'A')

#define MAKE_WIDE(high, low) ((u16)(((u8)(high) << 8) + (u8)(low)))

#define CAN_BE_LONG 1
#define CAN_BE_SHORT 2

#define IS_VALID(c, flag) ((u8)(c) >= 0x80 || ((u8)(c) >= ' ' && (kFaNameChars[(u8)(c) - ' '] & flag)))
#define IS_WIDE_VALID(c, flag)                                                                                         \
    ((c) >= 0x80 || (u8)(c) >= ' ' && ((u8)(c) & 0xFF00) == 0 && (kFaNameChars[(u8)((c & 0x00FF) - ' ')] & flag))

#define IS_SEPARATOR(string, position, offset)                                                                         \
    (FaStringCompareAt(string, (s8*)"\\", position, offset, 1) == 0 ||                                                 \
     FaStringCompareAt(string, (s8*)"/", position, offset, 1) == 0)
#define IS_END(string, position, offset) (FaStringCompareAt(string, (s8*)"\0", position, offset, 1) == 0)
#define IS_NOT_END(string, position, offset) (FaStringCompareAt(string, (s8*)"\0", position, offset, 1) != 0)

static s32 Split(FaString* path, FaString* directory, FaString* name, u32 isPattern) {
    s8* start;
    s8* directoryEnd;
    u32 encoding;
    FaString part;
    FaString previous;
    s32 error;
    encoding = FaStringGetEncoding(path);
    FaStringSetEncoding(directory, encoding);
    FaStringSetEncoding(name, encoding);
    directory->start = NULL;
    if (name != NULL) {
        name->start = NULL;
    }
    if (FaStringCompareAt(path, (s8*)":", FA_POSITION_START, 1, 1) == 0) {
        FaStringSkip(path, 2);
    }

    start = (s8*)path->start;
    directoryEnd = start;
    FaPathStart(&part, start, encoding);
    error = FaPathNext(&part, isPattern);
    if (error != 0) {
        return error;
    }
    if (part.start == NULL || FaStringGetSize(&part) == 0) {
        return FA_ERROR_PATH;
    }
    if (path->end < part.end) {
        return FA_ERROR_PATH;
    }
    previous = part;
    while (TRUE) {
        if (IS_END(&part, FA_POSITION_END, 0)) {
            directoryEnd = (s8*)previous.end;
            break;
        }
        error = FaPathNext(&part, isPattern);
        if (error != 0) {
            return error;
        }
        if (FaStringGetSize(&part) == 0) {
            return FA_ERROR_PATH;
        }
        if (path->end < part.end) {
            break;
        }
        if (part.start == NULL) {
            break;
        }
        directoryEnd = (s8*)previous.end;
        previous = part;
    }
    directory->start = path->start;
    directory->end = directoryEnd;
    if (name != NULL) {
        *name = previous;
    }
    return 0;
}

// Small letters of full width
static u32 WideToUpper(s32 c, u16* upper) {
    if (c >= 0xFF41UL && c <= 0xFF5AUL) {
        *upper = c - LOWER_TO_UPPER;
        return TRUE;
    }
    return FALSE;
}

static u32 NarrowToUpper(const s8* text, u16* upper) {
    gFaVolumeSet.charCode.toUnicode((s8*)text, upper);
    if (WideToUpper(*upper, upper) == TRUE) {
        gFaVolumeSet.charCode.fromUnicode(upper, (s8*)upper);
        *upper = (u16)*upper;
        return TRUE;
    }
    return FALSE;
}

typedef struct NameReader {
    const s8* name;
    u32 _4;
    u32 isLong;
    u16 offset;
} NameReader;

static u16 ReadShort(NameReader* reader) {
    u32 c;
    s8 second;
    if (reader->offset >= 12) {
        return 0;
    }
    c = (u8)reader->name[reader->offset++];
    if (gFaVolumeSet.charCode.isWide(c, 1) != 0) {
        second = reader->name[reader->offset++];
        c = MAKE_WIDE(c, second);
    }
    return ('a' <= c) && (c <= 'z') ? c - LOWER_TO_UPPER : c;
}

static u16 ReadLong(NameReader* reader) {
    u16 c;
    u16 upper;
    if (reader->offset > FA_MAX_NAME * sizeof(u16)) {
        return 0;
    }
    c = *(u16*)&reader->name[reader->offset];
    reader->offset += sizeof(u16);
    c = ('a' <= c) && (c <= 'z') ? c - LOWER_TO_UPPER : c;
    if (WideToUpper(c, &upper) == TRUE) {
        c = upper;
    }
    return c;
}

static u16 ReadName(NameReader* reader) {
    if (reader->isLong) {
        return ReadLong(reader);
    }
    return ReadShort(reader);
}

static u16 ReadPattern(FaString* pattern, u32 isLong) {
    u16 c;
    u16 narrow;
    s8 text[3];
    u16 upper;
    if (pattern->encoding == FA_ENCODING_NARROW) {
        text[0] = *pattern->start++;
        text[1] = 0;
        if (text[0] == 0 || pattern->end < pattern->start) {
            return 0;
        }
        if (gFaVolumeSet.charCode.isWide(text[0], 1) != 0) {
            text[1] = *pattern->start++;
            c = MAKE_WIDE(text[0], text[1]);
        } else if ((gFaVolumeSet.config & FA_CONFIG_ANY_CHARACTER) != 0 || IS_VALID(text[0], CAN_BE_SHORT)) {
            c = (u8)text[0];
        } else {
            c = '_';
        }
        if (isLong) {
            gFaVolumeSet.charCode.toUnicode(&text[0], &c);
        }
    } else {
        text[0] = (u8)(*(u16*)pattern->start);
        text[1] = (u8)(*(u16*)pattern->start >> 8);
        pattern->start += sizeof(u16);
        text[2] = 0;
        if (((text[0] == 0) && (text[1] == 0)) || (pattern->end < pattern->start)) {
            return 0;
        }
        c = ((u8)text[1] << 8) + (u8)text[0];
        if (isLong == FALSE) {
            gFaVolumeSet.charCode.fromUnicode(&c, (s8*)&narrow);
            narrow = (u16)narrow;
            if (gFaVolumeSet.charCode.isWide((u8)(narrow >> 8), 1) != 0) {
                c = narrow;
            } else {
                text[0] = (u8)(narrow >> 8);
                if ((gFaVolumeSet.config & FA_CONFIG_ANY_CHARACTER) != 0 || IS_VALID(text[0], CAN_BE_SHORT)) {
                    c = (u8)text[0];
                } else {
                    c = '_';
                }
            }
        }
    }

    c = ('a' <= c) && (c <= 'z') ? c - LOWER_TO_UPPER : c;
    if (isLong) {
        if (WideToUpper(c, &upper) == TRUE) {
            c = upper;
        }
    } else {
        if ((c >> 8) == 0) {
            text[0] = c;
            text[1] = 0;
        } else {
            text[0] = (u8)(c >> 8);
            text[1] = (u8)c;
        }
        if (NarrowToUpper(text, &upper) == TRUE) {
            c = upper;
        }
    }
    return c;
}

static u32 Match(u16 c, NameReader* reader, u16 wanted, FaString* pattern, u32 isLong) {
    NameReader readerCopy;
    FaString patternCopy;
    for (; wanted != 0; wanted = ReadPattern(pattern, isLong)) {
        switch (wanted) {
        case '?':
            if (c == 0) {
                return FALSE;
            }
            break;
        case '*':
            for (wanted = ReadPattern(pattern, isLong); wanted == '*' || wanted == '?';
                 wanted = ReadPattern(pattern, isLong)) {
            }
            if (wanted == 0) {
                return TRUE;
            }
            for (; c != 0; c = ReadName(reader)) {
                if (c == wanted) {
                    readerCopy = *reader;
                    patternCopy = *pattern;
                    c = ReadName(&readerCopy);
                    wanted = ReadPattern(&patternCopy, isLong);
                    if (Match(c, &readerCopy, wanted, &patternCopy, isLong) != FALSE) {
                        return TRUE;
                    }
                }
            }
            return FALSE;
        default:
            if (c != wanted) {
                return FALSE;
            }
            break;
        }
        c = ReadName(reader);
    }
    if (c != 0) {
        return FALSE;
    }
    return TRUE;
}

// Gives 0 if the name matches
static s32 CompareShort(const s8* name, const s8* pattern, u32* isEnd) {
    s32 wantedWidth;
    s32 width;
    s32 result;
    u16 wanted;
    u16 c;
    u16 wantedUpper;
    u16 upper;
    while (*pattern != 0) {
        wantedWidth = gFaVolumeSet.charCode.getWidth((s8*)pattern);
        width = gFaVolumeSet.charCode.getWidth((s8*)name);
        wanted = wantedWidth == 1 ? FaToUpper(*pattern) : FaReadLittle16((u8*)pattern);
        c = width == 1 ? FaToUpper(*name) : FaReadLittle16((u8*)name);
        if (wantedWidth == 2 && NarrowToUpper(pattern, &wantedUpper) == TRUE) {
            wanted = wantedUpper;
        }
        if (width == 2 && NarrowToUpper(name, &upper) == TRUE) {
            c = upper;
        }
        pattern = &pattern[wantedWidth];
        switch (wanted) {
        case '?':
            if (c == 0) {
                return 1;
            }
            break;
        case '*':
            do {
                wantedWidth = gFaVolumeSet.charCode.getWidth((s8*)pattern);
                wanted = wantedWidth == 1 ? FaToUpper(*pattern) : FaReadLittle16((u8*)pattern);
                pattern = &pattern[wantedWidth];
                if (wanted == '?') {
                    if (c == 0) {
                        return 1;
                    }
                    name = &name[width];
                    width = gFaVolumeSet.charCode.getWidth((s8*)name);
                    c = width == 1 ? FaToUpper(*name) : FaReadLittle16((u8*)name);
                }
            } while (wanted == '?' || wanted == '*');
            if (wanted == 0) {
                return 0;
            }
            for (; c != 0; c = width == 1 ? FaToUpper(*name) : FaReadLittle16((u8*)name)) {
                name = &name[width];
                if (c == wanted) {
                    result = CompareShort(name, pattern, isEnd);
                    if (result == 0) {
                        return 0;
                    }
                    if (*isEnd != FALSE) {
                        return result;
                    }
                }
                width = gFaVolumeSet.charCode.getWidth((s8*)name);
            }
            if ((*name == 0) || (*pattern == 0)) {
                *isEnd = TRUE;
            }
        default:
            if (c != wanted) {
                return 1;
            }
            break;
        }
        name = &name[width];
    }
    return *name != 0 ? 1 : 0;
}

s32 FaPathCompareLong(const u16* name, FaString* pattern) {
    if (FaPathMatch((s8*)name, pattern, TRUE) != FALSE) {
        return 0;
    }
    return 1;
}

s32 FaPathCompareShort(const s8* shortName, FaString* pattern, u32 isShortSearch) {
    u32 isEnd;
    s8 name[13];
    s8* c;
    const s8* wanted;
    isEnd = FALSE;
    c = name;
    wanted = FaStringGetPosition(pattern, FA_POSITION_MARK);
    FaStrCopy(name, shortName);
    if (((gFaVolumeSet.setting & FA_ENCODING_UNICODE) == FA_ENCODING_UNICODE) &&
        (FaStringGetEncoding(pattern) == FA_ENCODING_UNICODE) && (FaStrCompare(name, (s8*)".") != 0) &&
        (FaStrCompare(name, (s8*)"..") != 0) && (FaPathGetIndexLength(pattern, FA_POSITION_MARK, TRUE) == 0) &&
        (isShortSearch == FALSE)) {
        return 1;
    }
    if (FaStrCompare(wanted, (s8*)"*.") == 0) {
        for (; *c != 0 && *c != '.'; c++) {
        }
        if (*c == 0) {
            *c = '.';
            c++;
            *c = 0;
        }
    } else {
        if (*wanted == 0) {
            return 1;
        }
        if (*name == 0) {
            return 1;
        }
    }
    return CompareShort(name, wanted, &isEnd);
}

s32 FaPathCompareTail(const s8* name, const s8* pattern) {
    if (FaStrCompare(name, pattern) != 0) {
        return 1;
    }
    return 0;
}

void FaPathStart(FaString* name, const s8* path, u32 encoding) {
    name->start = path;
    name->end = path;
    name->encoding = encoding;
}

// Goes to the next name of the path, which can be a pattern. At the end of the path it has no start.
s32 FaPathNext(FaString* name, u32 isPattern) {
    u32 indexLength;
    u32 encoding;
    indexLength = 0;
    name->start = name->end;
    if (IS_END(name, FA_POSITION_START, 0)) {
        name->start = name->end = NULL;
        return 0;
    }
    if (IS_SEPARATOR(name, FA_POSITION_START, 0)) {
        FaStringSkip(name, 1);
    }
    if (IS_SEPARATOR(name, FA_POSITION_START, 0)) {
        return FA_ERROR_PATH;
    }

    encoding = FaStringGetEncoding(name);
    name->end = name->start;
    if ((gFaVolumeSet.setting & FA_ENCODING_UNICODE) == FA_ENCODING_UNICODE) {
        indexLength = FaPathGetIndexLength(name, FA_POSITION_END, isPattern);
        if (indexLength != 0) {
            if (encoding == FA_ENCODING_NARROW) {
                name->end += indexLength;
            } else {
                name->end += indexLength * sizeof(u16);
            }
        }
    }
    if (indexLength == 0) {
        while (IS_NOT_END(name, FA_POSITION_END, 0)) {
            if (encoding == FA_ENCODING_NARROW && gFaVolumeSet.charCode.isWide(*name->end, 1) != 0) {
                name->end++;
                if (gFaVolumeSet.charCode.isWide(*name->end, 2) == 0 || name->end[0] == 0) {
                    return FA_ERROR_PATH;
                }
            } else {
                if (IS_SEPARATOR(name, FA_POSITION_END, 0)) {
                    break;
                }
                if ((gFaVolumeSet.config & FA_CONFIG_ANY_CHARACTER) == 0) {
                    if ((encoding == FA_ENCODING_NARROW && !IS_VALID(*name->end, CAN_BE_LONG)) ||
                        (encoding == FA_ENCODING_UNICODE &&
                         IS_WIDE_VALID(MAKE_WIDE(name->end[0], name->end[0 + 1]), CAN_BE_LONG) == FALSE)) {
                        if (isPattern == FALSE ||
                            !(FaStringCompareAt(name, (s8*)"*", FA_POSITION_END, 0, 1) == 0 ||
                              FaStringCompareAt(name, (s8*)"?", FA_POSITION_END, 0, 1) == 0)) {
                            return FA_ERROR_PATH;
                        }
                    }
                }
            }
            encoding == FA_ENCODING_NARROW ? name->end++ : (name->end += sizeof(u16));
        }
    }
    return 0;
}

s32 FaPathSplit(FaString* path, FaString* directory, FaString* name) {
    return Split(path, directory, name, FALSE);
}

s32 FaPathSplitPattern(FaString* path, FaString* directory, FaString* pattern) {
    return Split(path, directory, pattern, TRUE);
}

FaVolume* FaPathGetVolume(FaString* path) {
    s8 letter[2];
    if (FaStringGetLength(path, FA_POSITION_START) >= 2 &&
        FaStringCompareAt(path, (const s8*)":", FA_POSITION_START, 1, 1) == 0) {
        FaStringToUpper(path, 1, letter);
        return FaVolumeFromLetter(letter[0]);
    }
    return FaVolumeGetCurrent();
}

u32 FaPathMatch(const s8* name, FaString* pattern, u32 isLong) {
    u16 c;
    u16 wanted;
    NameReader reader;
    FaString patternCopy;
    u32 isMatch = TRUE;
    reader.name = name;
    reader._4 = 0;
    reader.isLong = isLong;
    reader.offset = 0;
    patternCopy = *pattern;
    if (FaStringGetEncoding(pattern) == FA_ENCODING_NARROW) {
        if (isLong == FALSE && (gFaVolumeSet.setting & FA_ENCODING_UNICODE) == FA_ENCODING_UNICODE &&
            FaPathHasIndex(&patternCopy) == TRUE) {
            isMatch = FaPathHasIndex(&patternCopy);
            if (isMatch == TRUE) {
                reader.offset += 2;
                patternCopy.start += 2;
            }
        }
    } else if ((gFaVolumeSet.setting & FA_ENCODING_UNICODE) == FA_ENCODING_UNICODE && isLong == FALSE &&
               FaStringCompareAt(pattern, (s8*)".", FA_POSITION_START, 0, 1) != 0 &&
               FaStringCompareAt(pattern, (s8*)"..", FA_POSITION_START, 0, 2) != 0 &&
               FaPathGetIndexLength(pattern, FA_POSITION_START, FALSE) == 0) {
        isMatch = FALSE;
    }
    if (isMatch == TRUE) {
        c = ReadName(&reader);
        wanted = ReadPattern(&patternCopy, isLong);
        isMatch = Match(c, &reader, wanted, &patternCopy, isLong);
    }
    return isMatch;
}

// In an entry the name has 8 characters and the extension 3, with spaces at their ends and without the point
s32 FaPathWriteShortName(u8* data, const s8* name, u8 attributes) {
    s32 i = 0;
    for (i = 0; (i < 8) && *name != 0 && *name != '.'; i++) {
        *data++ = *name++;
    }
    if (i == 0) {
        for (i = 0; i < 2 && *name != 0; i++) {
            *data++ = *name++;
        }
    }
    if ((attributes & FA_ATTRIBUTE_VOLUME) == 0) {
        for (; i < 8; i++) {
            *data++ = ' ';
        }
    }
    if (*name != 0) {
        if ((attributes & FA_ATTRIBUTE_VOLUME) == 0) {
            name++;
        }
        for (; *name != 0; i++) {
            *data++ = *name++;
        }
    }
    for (; i < 11; i++) {
        *data++ = ' ';
    }
    return 0;
}

s32 FaPathReadShortName(s8* name, const u8* data, u8 attributes) {
    s32 i = 0;
    s32 last = -1;
    for (i = 0; i < 8; i++) {
        if ((name[i] = data[i]) != ' ') {
            last = i;
        }
    }
    name += ++last;
    last = 7;
    for (i = 8; i < 11; i++) {
        if (data[i] != ' ') {
            last = i;
        }
    }
    if (last > 7) {
        if ((attributes & FA_ATTRIBUTE_VOLUME) == 0) {
            *name = '.';
            name++;
        }
        for (i = 8; i <= last; i++) {
            *name++ = data[i];
        }
    }
    *name = 0;
    return 0;
}

void FaPathRestoreCase(const s8* shortName, s8* longName, u8 caseFlags) {
    s32 i = 0;
    s32 end = 0;
    for (i = 0; i < 8; i++) {
        if (shortName[i] == 0 || shortName[i] == '.') {
            break;
        }
        if ((caseFlags & FA_CASE_NAME) != 0 && shortName[i] >= 'A' && shortName[i] <= 'Z') {
            longName[i] = shortName[i] + LOWER_TO_UPPER;
        } else {
            longName[i] = shortName[i];
        }
    }
    if (shortName[i] == '.') {
        longName[i++] = '.';
    }
    for (end = i + 3; i < end; i++) {
        if (shortName[i] == 0) {
            break;
        }
        if ((caseFlags & FA_CASE_EXTENSION) != 0 && shortName[i] >= 'A' && shortName[i] <= 'Z') {
            longName[i] = shortName[i] + LOWER_TO_UPPER;
        } else {
            longName[i] = shortName[i];
        }
    }
    longName[i] = 0;
}

u32 FaPathGetShortLength(const s8* name) {
    s32 i = 0;
    u32 length = 0;
    for (; name[i] != 0; i++) {
        if (i == 8 && (*(name + i) != ' ' || *(name + i + 1) != ' ' || *(name + i + 2) != ' ')) {
            length++;
        }
        if (name[i] != ' ') {
            length++;
        }
    }
    return length;
}

// In the bytes of the narrow encoding
u32 FaPathGetLongLength(const u16* name) {
    s32 i = 0;
    s32 widths;
    u32 length = 0;
    s16 narrowWidth;
    s16 wideWidth;
    s8 narrow[2];
    while (name[i] != 0) {
        widths = gFaVolumeSet.charCode.fromUnicode(&name[i], narrow);
        FaUnpackWidths(widths, &narrowWidth, &wideWidth);
        length += narrowWidth;
        i += wideWidth >> 1;
    }
    return length;
}

s32 FaPathToNarrow(s8* dst, const u16* src) {
    s32 i;
    s32 widths;
    u32 length = 0;
    s16 narrowWidth;
    s16 wideWidth;
    u16 point[2];
    u16 space[2];
    if ((gFaVolumeSet.setting & FA_ENCODING_UNICODE) == FA_ENCODING_UNICODE) {
        point[0] = '.';
        point[1] = 0;
        space[0] = ' ';
        space[1] = 0;
        i = 0;
        while (src[i] != 0) {
            if (FaWideCompareN(&src[i], point, 1) == 0) {
                *dst = '.';
            } else if (FaWideCompareN(&src[i], space, 1) == 0) {
                *dst = ' ';
            } else {
                *dst = '_';
            }
            dst++;
            i++;
        }
    } else {
        i = 0;
        while (src[i] != 0) {
            widths = gFaVolumeSet.charCode.fromUnicode(&src[i], dst);
            FaUnpackWidths(widths, &narrowWidth, &wideWidth);
            dst = &dst[narrowWidth];
            i += wideWidth >> 1;
        }
    }
    *dst = 0;
    return length;
}

s32 FaPathToUnicode(u16* dst, const s8* src) {
    s32 i;
    s32 widths;
    s32 length;
    s16 narrowWidth;
    s16 wideWidth;
    widths = 1;
    length = 0;
    i = 0;
    while (src[i] != 0) {
        widths = gFaVolumeSet.charCode.toUnicode(&src[i], dst);
        FaUnpackWidths(widths, &narrowWidth, &wideWidth);
        dst += wideWidth >> 1;
        length++;
        i += narrowWidth;
    }
    *dst++ = 0;
    i++;
    i *= 2;
    return length;
}

// Gives TRUE if the entry needs a long name too. A short name that is not the whole name ends with `~1`.
u32 FaPathMakeShortName(s8* shortName, FaString* name) {
    s32 width;
    const s8* src;
    u32 needsLong = FALSE;
    u32 needsTail = FALSE;
    u16* length;
    u16 baseLength;
    u16 extensionLength;
    u16 lastWidth;
    u16 previousWidth;
    u16 point;
    u16 previousPoint;
    u16 i;
    u16 out;
    u16 tailEnd;
    u16 distance;
    s16 j;
    u16 c;
    u16 upper;
    src = FaStringGetPosition(name, FA_POSITION_MARK);
    if ((gFaVolumeSet.setting & FA_ENCODING_UNICODE) == 0) {
        while (*src == ' ' || *src == '.') {
            src++;
            needsTail = TRUE;
        }
        point = 0;
        previousPoint = 0;
        for (i = 0; src[i] != 0; i++) {
            if (src[i] == '.') {
                if (point != 0) {
                    previousPoint = point;
                }
                point = i;
            }
        }
        if (point != 0 && src[point + 1] == 0) {
            if (previousPoint != 0) {
                point = previousPoint;
            }
            needsTail = TRUE;
        }

        out = 0;
        i = 0;
        baseLength = 0;
        extensionLength = 0;
        length = &baseLength;
        lastWidth = 1;
        previousWidth = 1;
        for (; extensionLength < 3 && src[i] != 0; i++) {
            if ((baseLength != 8 && (point == 0 || i != point)) || length == &extensionLength) {
                if (src[i] != ' ' && src[i] != '.') {
                    width = gFaVolumeSet.charCode.getWidth((s8*)&src[i]);
                    if (width != 1) {
                        if ((i < point || point == 0) && (baseLength + width) > 8) {
                            needsTail = TRUE;
                        } else {
                            if (point != 0 && i > point && (extensionLength + width) > 3) {
                                needsTail = TRUE;
                                break;
                            }
                            if (length == &baseLength) {
                                previousWidth = lastWidth;
                                lastWidth = width;
                            }
                            for (; width != 0; out += 2, i += 2, width -= 2) {
                                c = ((u8)src[i] << 8) + (u8)src[i + 1];
                                if (NarrowToUpper(&src[i], &upper) != FALSE) {
                                    c = upper;
                                    needsLong = TRUE;
                                }
                                shortName[out] = (u8)(c >> 8);
                                shortName[out + 1] = (u8)c;
                                *length = *length + 2;
                            }
                            i--;
                        }
                    } else {
                        if (length == &baseLength) {
                            previousWidth = lastWidth;
                            lastWidth = 1;
                        }
                        if ((gFaVolumeSet.config & FA_CONFIG_ANY_CHARACTER) != 0 || IS_VALID(src[i], CAN_BE_SHORT)) {
                            shortName[out++] = FaToUpper(src[i]);
                            (*length)++;
                            if (src[i] >= 'a' && src[i] <= 'z') {
                                needsLong = TRUE;
                            }
                        } else {
                            shortName[out++] = '_';
                            (*length)++;
                            needsTail = TRUE;
                        }
                    }
                } else {
                    needsTail = TRUE;
                }
            } else {
                length = &extensionLength;
                if (src[i] != 0 && src[i] != '.') {
                    needsTail = TRUE;
                }
                if (point != 0) {
                    shortName[out++] = '.';
                    i = point;
                } else {
                    break;
                }
            }
        }
        if (extensionLength == 3 && src[i] != 0) {
            needsTail = TRUE;
        }
        shortName[out] = 0;

        if (needsTail != FALSE) {
            out = baseLength;
            if (out == 8) {
                if (lastWidth != 1) {
                    out = 8 - lastWidth;
                } else {
                    out = 8 - ((previousWidth == 1) ? 2 : (previousWidth + 1));
                }
            } else if (out == 7) {
                out -= previousWidth;
            }
            tailEnd = out + 2;
            if (tailEnd < baseLength) {
                distance = baseLength - tailEnd;
                for (j = -1; j < (extensionLength + 1); j++) {
                    shortName[baseLength + j] = shortName[baseLength + distance + j];
                }
            } else if (tailEnd > baseLength) {
                distance = tailEnd - baseLength;
                for (j = extensionLength + 1; j >= 0; j--) {
                    shortName[baseLength + distance + j] = shortName[baseLength + j];
                }
            }
            if (baseLength != 0) {
                if ((gFaVolumeSet.setting & FA_ENCODING_UNICODE) != FA_ENCODING_UNICODE) {
                    shortName[out++] = '~';
                    shortName[out++] = '1';
                } else {
                    shortName[out++] = '_';
                    shortName[out++] = '_';
                }
            }
            needsLong = TRUE;
        }
        if (FaStringGetEncoding(name) == FA_ENCODING_UNICODE) {
            needsLong = TRUE;
        }
    } else {
        for (; *src != 0 && !needsTail; src++) {
            if (*src != '.' && *src != ' ') {
                needsTail = TRUE;
            }
        }
        if (needsTail) {
            shortName[0] = 1;
            shortName[1] = 2;
            shortName[2] = '0';
            shortName[3] = '0';
            shortName[4] = '0';
            shortName[5] = '0';
            shortName[6] = '0';
            shortName[7] = '0';
            shortName[8] = 0;
        } else {
            *shortName = 0;
        }
        needsLong = TRUE;
    }
    return needsLong;
}

// Changes the number after the `~`, and moves the extension if it has more digits
s32 FaPathSetTail(s8* name, u32 number) {
    u32 digitCount;
    u32 mark;
    u32 point;
    u32 extension;
    u32 newPoint;
    u32 end;
    s8 digits[6];
    if (number == 0) {
        return 0;
    }
    for (mark = 1; name[mark] != '~'; mark++) {
    }
    for (point = mark + 1; name[point] != '.' && name[point] != 0; point++) {
    }
    extension = point + 1;
    if (name[point] == '.' && name[extension] != 0) {
        for (end = extension + 1; name[end] != 0; end++) {
        }
    } else {
        end = extension;
    }
    for (digitCount = 0; number != 0; digitCount++) {
        digits[digitCount] = (number % 10) + '0';
        number /= 10;
    }
    if ((mark + digitCount) >= extension) {
        newPoint = mark + digitCount + 1;
        if (newPoint > 8) {
            newPoint = 8;
        }
        name[newPoint + 4] = name[end];
        name[newPoint + 3] = name[extension + 2];
        name[newPoint + 2] = name[extension + 1];
        name[newPoint + 1] = name[extension];
        name[newPoint] = name[point];
    }
    if ((mark + digitCount) >= 8U) {
        mark = 7 - digitCount;
    }
    name[mark++] = '~';
    for (; digitCount != 0; digitCount--, mark++) {
        name[mark] = digits[digitCount - 1];
    }
    return 0;
}

void FaPathCopyPattern(s8* narrow, u16* unicode, FaString* pattern) {
    u16 all[2];
    if (FaStringGetEncoding(pattern) == FA_ENCODING_NARROW) {
        if (FaStrCompare(pattern->start, (s8*)"*.*") == 0) {
            FaStrCopy(narrow, (s8*)"*");
            return;
        }
        FaStrCopy(narrow, pattern->start);
        return;
    }
    if (FaStringCompare(pattern, (s8*)"*.*") == 0) {
        all[0] = '*';
        all[1] = 0;
        FaWideCopy(unicode, all);
    } else {
        FaWideCopy(unicode, (u16*)pattern->start);
    }
    if ((gFaVolumeSet.setting & FA_ENCODING_UNICODE) == FA_ENCODING_UNICODE) {
        gFaVolumeSet.setting &= ~(FA_ENCODING_NARROW | FA_ENCODING_UNICODE);
        gFaVolumeSet.setting |= FA_ENCODING_NARROW;
        FaPathToNarrow(narrow, unicode);
        gFaVolumeSet.setting &= ~(FA_ENCODING_NARROW | FA_ENCODING_UNICODE);
        gFaVolumeSet.setting |= FA_ENCODING_UNICODE;
        return;
    }
    FaPathToNarrow(narrow, unicode);
}

u32 FaPathHasIndex(FaString* name) {
    u32 result = FALSE;
    s8 mark[2] = {1, 2};
    if (FaStringCompareAt(name, mark, FA_POSITION_START, 0, 2) == 0) {
        result = TRUE;
    }
    return result;
}

#define HAS(text, offset) (FaStringCompareAt(name, (s8*)text, position, offset, 1) == 0)

u32 FaPathGetIndexLength(FaString* name, u32 position, u32 isPattern) {
    u32 length = 0;
    s16 i;
    s16 digit;
    u32 hasStar = FALSE;
    s8 mark[2] = {1, 2};
    const s8* narrow;
    u16* wide;
    if (FaStringCompareAt(name, mark, position, 0, 2) == 0 || (HAS("?", 0) && (HAS("?", 1) || HAS("*", 0))) ||
        HAS("*", 0)) {
        for (i = 2; i < 8 && IS_SEPARATOR(name, position, i) == FALSE && !HAS(" ", i) &&
             IS_NOT_END(name, position, i); i++) {
            if (FaStringGetEncoding(name) == FA_ENCODING_NARROW) {
                narrow = FaStringGetPosition(name, position);
                digit = narrow[i] - '0';
            } else {
                wide = (u16*)FaStringGetPosition(name, position);
                digit = wide[i] - '0';
            }
            if (digit < 0 || digit > 9) {
                if (!isPattern) {
                    break;
                }
                if (HAS("*", i) || HAS("?", i)) {
                    if (isPattern == TRUE && HAS("*", i)) {
                        hasStar = TRUE;
                    }
                } else {
                    break;
                }
            }
        }
        if (i == 8 || hasStar == TRUE) {
            if (HAS(" ", i) || IS_SEPARATOR(name, position, i) == FALSE || IS_END(name, position, i)) {
                length = i;
            }
        }
    }
    return length;
}

u32 FaPathGetIndex(FaString* name, u32* result) {
    u32 hasIndex = FALSE;
    s16 i;
    s16 digit;
    u32 index;
    s8 mark[2] = {1, 2};
    const s8* narrow;
    u16* wide;
    if (FaStringCompareAt(name, mark, FA_POSITION_START, 0, 2) == 0) {
        index = 0;
        for (i = 2; i < 8 || IS_NOT_END(name, FA_POSITION_START, i); i++) {
            if (FaStringGetEncoding(name) == FA_ENCODING_NARROW) {
                narrow = FaStringGetPosition(name, FA_POSITION_START);
                digit = narrow[i] - '0';
            } else {
                wide = (u16*)FaStringGetPosition(name, FA_POSITION_START);
                digit = wide[i] - '0';
            }
            if ((digit >= 0) && (digit <= 9)) {
                index *= 10;
                index += digit;
            } else {
                break;
            }
        }
        if (i == 8) {
            if (IS_SEPARATOR(name, FA_POSITION_START, i) == FALSE ||
                FaStringCompareAt(name, NULL, FA_POSITION_START, i, 1) == 0) {
                *result = index;
                hasIndex = TRUE;
            }
        }
    }
    return hasIndex;
}

s32 FaPathSetIndex(s8* name, u32 index) {
    u32 rest;
    u32 i;
    u32 divisor;
    u32 unit;
    for (i = 7, divisor = 10, unit = 1; i > 1 && index != 0; i--, divisor *= 10, unit *= 10) {
        rest = index % divisor;
        if (rest != 0) {
            index -= rest;
            rest = (rest / unit);
            *(name + i) += (s8)rest;
        }
    }
    return 0;
}
