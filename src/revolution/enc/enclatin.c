#include "revolution/enc/ENCInternal.h"

// Entry of a hash table from Unicode to an encoding of one byte. The hash is the lower 7 bits of the character, and
// `next` is where to look next, or the entry itself at the end of a chain.
typedef struct LatinEntry {
    u16 unicode;
    u8 code;
    u8 next;
} LatinEntry;

static u8 findLatin(const LatinEntry* table, u16 c);

// From each encoding to Unicode, starting at 0x80
const u16 latin1_unicode_array[] = {
#include "assets/revolution/enc/latin1_unicode_array.typed.inc"
};

const u16 latin2_unicode_array[] = {
#include "assets/revolution/enc/latin2_unicode_array.typed.inc"
};

const u16 latin3_unicode_array[] = {
#include "assets/revolution/enc/latin3_unicode_array.typed.inc"
};

const u16 greek_unicode_array[] = {
#include "assets/revolution/enc/greek_unicode_array.typed.inc"
};

const u16 latin6_unicode_array[] = {
#include "assets/revolution/enc/latin6_unicode_array.typed.inc"
};

const u16 latin9_unicode_array[] = {
#include "assets/revolution/enc/latin9_unicode_array.typed.inc"
};

const u16 win1250_unicode_array[] = {
#include "assets/revolution/enc/win1250_unicode_array.typed.inc"
};

const u16 win1253_unicode_array[] = {
#include "assets/revolution/enc/win1253_unicode_array.typed.inc"
};

const u16 macroman_unicode_array[] = {
#include "assets/revolution/enc/macroman_unicode_array.typed.inc"
};

const u16 macgreek_unicode_array[] = {
#include "assets/revolution/enc/macgreek_unicode_array.typed.inc"
};

const u16 macce_unicode_array[] = {
#include "assets/revolution/enc/macce_unicode_array.typed.inc"
};

const u16 ibm850_unicode_array[] = {
#include "assets/revolution/enc/ibm850_unicode_array.typed.inc"
};

const u16 ibm852_unicode_array[] = {
#include "assets/revolution/enc/ibm852_unicode_array.typed.inc"
};

const LatinEntry unicode_latin1_array[] = {
#include "assets/revolution/enc/unicode_latin1_array.typed.inc"
};

const LatinEntry unicode_latin2_array[] = {
#include "assets/revolution/enc/unicode_latin2_array.typed.inc"
};

const LatinEntry unicode_latin3_array[] = {
#include "assets/revolution/enc/unicode_latin3_array.typed.inc"
};

const LatinEntry unicode_greek_array[] = {
#include "assets/revolution/enc/unicode_greek_array.typed.inc"
};

const LatinEntry unicode_latin6_array[] = {
#include "assets/revolution/enc/unicode_latin6_array.typed.inc"
};

const LatinEntry unicode_latin9_array[] = {
#include "assets/revolution/enc/unicode_latin9_array.typed.inc"
};

const LatinEntry unicode_win1252_array[] = {
#include "assets/revolution/enc/unicode_win1252_array.typed.inc"
};

// Returns 0 if the character is not in the table
static u8 findLatin(const LatinEntry* table, u16 c) {
    u8 i = c % 128;

    while (c != table[i].unicode) {
        if (i == table[i].next) {
            return 0;
        }
        i = table[i].next;
    }
    return table[i].code;
}

ENCResult ENCiConvertStringLatinToUnicode(u16* dest, s32* destSize, const u8* src, s32* srcSize, ENCBreakType breakType,
                                          const u16* table) {
    CONVERSION_LOCALS;
    ENCResult result;

    CHECK_PARAMETERS();

    while (CAN_READ()) {
        u8 code = *src;
        u16 c = 0;

        CHECK_SPACE();
        CHECK_LINE_BREAK();

        if (code >= 0x80) {
            c = table[code - 0x80];
        } else {
            c = code;
        }

        if (!c) {
            FAIL(ENC_ERR_NO_MAP_RULE);
        } else {
            WRITE(c);
        }
    }

    RETURN_SIZES();
    return result;
}

ENCResult ENCiConvertStringUnicodeToLatin(u8* dest, s32* destSize, const u16* src, s32* srcSize, ENCBreakType breakType,
                                          const LatinEntry* table) {
    CONVERSION_LOCALS;
    ENCResult result;

    CHECK_PARAMETERS();
    SKIP_UTF16_BOM();

    while (CAN_READ()) {
        u16 c = *src;
        u8 code = 0;

        CHECK_SPACE();
        CHECK_LINE_BREAK();

        if (IS_ASCII(c)) {
            code = c;
        } else {
            code = findLatin(table, c);
        }

        if (!code) {
            FAIL(ENC_ERR_NO_MAP_RULE);
        } else {
            WRITE(code);
        }
    }

    RETURN_SIZES();
    return result;
}

TO_UNICODE(Latin1) {
    return ENCiConvertStringLatinToUnicode(dest, destSize, src, srcSize, breakType, latin1_unicode_array);
}

FROM_UNICODE(Latin1) {
    return ENCiConvertStringUnicodeToLatin(dest, destSize, src, srcSize, breakType, unicode_latin1_array);
}

TO_UNICODE(Latin2) {
    return ENCiConvertStringLatinToUnicode(dest, destSize, src, srcSize, breakType, latin2_unicode_array);
}

FROM_UNICODE(Latin2) {
    return ENCiConvertStringUnicodeToLatin(dest, destSize, src, srcSize, breakType, unicode_latin2_array);
}

TO_UNICODE(Latin3) {
    return ENCiConvertStringLatinToUnicode(dest, destSize, src, srcSize, breakType, latin3_unicode_array);
}

FROM_UNICODE(Latin3) {
    return ENCiConvertStringUnicodeToLatin(dest, destSize, src, srcSize, breakType, unicode_latin3_array);
}

TO_UNICODE(Greek) {
    return ENCiConvertStringLatinToUnicode(dest, destSize, src, srcSize, breakType, greek_unicode_array);
}

FROM_UNICODE(Greek) {
    return ENCiConvertStringUnicodeToLatin(dest, destSize, src, srcSize, breakType, unicode_greek_array);
}

TO_UNICODE(Latin6) {
    return ENCiConvertStringLatinToUnicode(dest, destSize, src, srcSize, breakType, latin6_unicode_array);
}

FROM_UNICODE(Latin6) {
    return ENCiConvertStringUnicodeToLatin(dest, destSize, src, srcSize, breakType, unicode_latin6_array);
}

TO_UNICODE(Latin9) {
    return ENCiConvertStringLatinToUnicode(dest, destSize, src, srcSize, breakType, latin9_unicode_array);
}

FROM_UNICODE(Latin9) {
    return ENCiConvertStringUnicodeToLatin(dest, destSize, src, srcSize, breakType, unicode_latin9_array);
}

FROM_UNICODE(Win1252) {
    return ENCiConvertStringUnicodeToLatin(dest, destSize, src, srcSize, breakType, unicode_win1252_array);
}

TO_UNICODE(Win1250) {
    return ENCiConvertStringLatinToUnicode(dest, destSize, src, srcSize, breakType, win1250_unicode_array);
}

TO_UNICODE(Win1253) {
    return ENCiConvertStringLatinToUnicode(dest, destSize, src, srcSize, breakType, win1253_unicode_array);
}

TO_UNICODE(Macroman) {
    return ENCiConvertStringLatinToUnicode(dest, destSize, src, srcSize, breakType, macroman_unicode_array);
}

TO_UNICODE(Macgreek) {
    return ENCiConvertStringLatinToUnicode(dest, destSize, src, srcSize, breakType, macgreek_unicode_array);
}

TO_UNICODE(Macce) {
    return ENCiConvertStringLatinToUnicode(dest, destSize, src, srcSize, breakType, macce_unicode_array);
}

TO_UNICODE(Ibm850) {
    return ENCiConvertStringLatinToUnicode(dest, destSize, src, srcSize, breakType, ibm850_unicode_array);
}

TO_UNICODE(Ibm852) {
    return ENCiConvertStringLatinToUnicode(dest, destSize, src, srcSize, breakType, ibm852_unicode_array);
}
