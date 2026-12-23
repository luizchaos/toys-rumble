#include "revolution/enc/ENCInternal.h"

// Codes per first byte in each part of the table of extra syllables. The second part starts at EXTRA_SECOND_PART.
#define ROW_SIZE 0x5E
#define EXTRA_ROW_SIZE_1 178
#define EXTRA_ROW_SIZE_2 84
#define EXTRA_SECOND_PART 0x1640

static void unicodeToUhc(u8* dest, u16 c);
static void findHangul(u8* dest, u16 c);
static void findHanja(u8* dest, u16 c);
static void findUhc(u8* dest, u16 c);

// Hangul and symbols
const u16 enc_tbl_kr_mbtowc1[] = {
#include "assets/revolution/enc/enc_tbl_kr_mbtowc1.typed.inc"
};

// Chinese characters
const u16 enc_tbl_kr_mbtowc2[] = {
#include "assets/revolution/enc/enc_tbl_kr_mbtowc2.typed.inc"
};

const u8 enc_tbl_kr_wctomb1[] = {
#include "assets/revolution/enc/enc_tbl_kr_wctomb1.inc"
};

const u8 enc_tbl_kr_wctomb2[] = {
#include "assets/revolution/enc/enc_tbl_kr_wctomb2.inc"
};

const u16 enc_offset_kr1[] = {
#include "assets/revolution/enc/enc_offset_kr1.typed.inc"
};

const u16 enc_offset_kr2[] = {
#include "assets/revolution/enc/enc_offset_kr2.typed.inc"
};

// Syllables that only the extended encoding (UHC) has, in Unicode order
const u16 enc_tbl_uhc_mbtowc[] = {
#include "assets/revolution/enc/enc_tbl_uhc_mbtowc.typed.inc"
};

// Where the syllables of each upper byte end, from 0xAC
const u16 enc_offset_uhc[] = {
#include "assets/revolution/enc/enc_offset_uhc.typed.inc"
};

TO_UNICODE(Uhc) {
    CONVERSION_LOCALS;
    ENCResult result;

    CHECK_PARAMETERS();
    if (!enc_tbl_kr_loaded && !enc_tbl_uhc_loaded) {
        return ENC_ERR_NO_MAP_RULE;
    }

    while (CAN_READ()) {
        u8 first = *src;

        CHECK_SPACE();
        CHECK_LINE_BREAK();

        {
            u16 c;

            if (first >= 0x81 && first <= 0xFD) {
                if (IS_CUT(2)) {
                    break;
                }

                {
                    u8 second = *++src;

                    if (first >= 0xA1 && first <= 0xC8 && second >= 0xA1 && second <= 0xFE) {
                        u32 index = 0;

                        index += (first - 0xA1) * ROW_SIZE;
                        index += second - 0xA1;
                        c = enc_tbl_kr_mbtowc1[index];
                    } else if (first >= 0xCA && second >= 0xA1 && second <= 0xFE) {
                        if (!enc_tbl_kr_loaded) {
                            FAIL(ENC_ERR_NO_MAP_RULE);
                        }
                        {
                            u32 index = 0;

                            index += (first - 0xCA) * ROW_SIZE;
                            index += second - 0xA1;
                            c = enc_tbl_kr_mbtowc2[index];
                        }
                    } else if ((second >= 0x41 && second <= 0x5A) || (second >= 0x61 && second <= 0x7A) ||
                               (second >= 0x81 && second <= 0xFE)) {
                        if (!enc_tbl_uhc_loaded) {
                            FAIL(ENC_ERR_NO_MAP_RULE);
                        }

                        if (first >= 0xA1 && second < 0xA1 && second + (first << 8) <= 0xC652) {
                            u32 index = 0;

                            index += EXTRA_SECOND_PART + (first - 0xA1) * EXTRA_ROW_SIZE_2;
                            if (second <= 0x5A) {
                                index += second - 0x41;
                            } else if (second <= 0x7A) {
                                index += second - 0x47;
                            } else {
                                index += second - 0x4D;
                            }
                            c = enc_tbl_uhc_mbtowc[index];
                        } else if (first < 0xA1) {
                            u32 index = 0;

                            index += (first - 0x81) * EXTRA_ROW_SIZE_1;
                            if (second <= 0x5A) {
                                index += second - 0x41;
                            } else if (second <= 0x7A) {
                                index += second - 0x47;
                            } else {
                                index += second - 0x4D;
                            }
                            c = enc_tbl_uhc_mbtowc[index];
                        } else {
                            c = 0;
                        }
                    } else {
                        FAIL(ENC_ERR_INVALID_FORMAT);
                    }
                    srcCount++;
                }
            } else {
                if (IS_ASCII(first)) {
                    c = first;
                } else if (first == 0x80) {
                    c = 0x20AC; // Euro sign
                } else {
                    FAIL(ENC_ERR_INVALID_FORMAT);
                }
            }

            if (!c) {
                FAIL(ENC_ERR_NO_MAP_RULE);
            }
            WRITE(c);
        }
    }

    RETURN_SIZES();
    return result;
}

FROM_UNICODE(Uhc) {
    CONVERSION_LOCALS;
    ENCResult result;

    CHECK_PARAMETERS();
    if (!enc_tbl_kr_loaded && !enc_tbl_uhc_loaded) {
        return ENC_ERR_NO_MAP_RULE;
    }
    SKIP_UTF16_BOM();

    while (CAN_READ()) {
        u16 c = *src;

        CHECK_SPACE();
        CHECK_LINE_BREAK();

        {
            u8 bytes[2];

            unicodeToUhc(bytes, c);
            WRITE_BYTES(bytes);
        }
    }

    RETURN_SIZES();
    return result;
}

static void unicodeToUhc(u8* dest, u16 c) {
    if (IS_ASCII(c)) {
        dest[0] = c;
        dest[1] = 0;
        return;
    }

    // Hangul syllables
    if (c >= 0xAC00 && c <= 0xD7A3) {
        findHangul(dest, c);
        if (!dest[0] && !dest[1]) {
            findUhc(dest, c);
        }
        return;
    }

    // Chinese characters
    if ((c >= 0x4E00 && c <= 0x9FFF) || (c >= 0xF900 && c <= 0xFAFF)) {
        findHanja(dest, c);
        return;
    }

    // Not a surrogate or a private character
    if (c < 0xD800 || c >= 0xF900) {
        findHangul(dest, c);
        if (!dest[0] && !dest[1]) {
            findHanja(dest, c);
        }
        return;
    }

    dest[0] = dest[1] = 0;
}

static void findHangul(u8* dest, u16 c) {
    TABLE_LOCALS(enc_offset_kr1);

    SEARCH_TABLE(enc_tbl_kr_wctomb1);
}

static void findHanja(u8* dest, u16 c) {
    TABLE_LOCALS(enc_offset_kr2);

    if (!enc_tbl_kr_loaded) {
        dest[0] = dest[1] = 0;
        return;
    }

    SEARCH_TABLE(enc_tbl_kr_wctomb2);
}

// Writes the code of an entry of the table of extra syllables
static inline void writeExtraCode(u8* dest, u16 index) {
    u16 code = 0;
    u8 column = 0;

    if (index < (u32)EXTRA_SECOND_PART) {
        code += (index / EXTRA_ROW_SIZE_1 << 8) + 0x8141;
        column += index % EXTRA_ROW_SIZE_1;
    } else {
        code += ((index - EXTRA_SECOND_PART) / EXTRA_ROW_SIZE_2 << 8) + 0xA141;
        column += (index - EXTRA_SECOND_PART) % EXTRA_ROW_SIZE_2;
    }

    // The second byte skips what is between Z and a, and between z and 0x81
    if (column < 26) {
        code += column;
    } else if (column < 52) {
        code += column + 6;
    } else {
        code += column + 12;
    }

    dest[0] = ((u8*)&code)[0];
    dest[1] = ((u8*)&code)[1];
}

static void findUhc(u8* dest, u16 c) {
    u16 value = c;
    u8 row = *(u8*)&c - 0xAC & 0xFF;
    s32 first = row != 0 ? enc_offset_uhc[row - 1] : 0;
    s32 last = enc_offset_uhc[row] - 1;
    const u16* entry;

    if (!enc_tbl_uhc_loaded) {
        dest[0] = dest[1] = 0;
        return;
    }

    while (last - first > 1) {
        u16 middle = (first + last) / 2;
        u16 found = enc_tbl_uhc_mbtowc[middle];

        entry = enc_tbl_uhc_mbtowc + middle;
        if (*entry == value) {
            writeExtraCode(dest, middle);
            return;
        }
        if (found > value) {
            last = middle;
        } else if (found < value) {
            first = middle;
        }
    }

    entry = enc_tbl_uhc_mbtowc + first;
    if (*entry == value) {
        writeExtraCode(dest, first);
        return;
    }

    entry = enc_tbl_uhc_mbtowc + last;
    if (*entry == value) {
        writeExtraCode(dest, last);
        return;
    }

    dest[0] = dest[1] = 0;
}
