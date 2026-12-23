#include "revolution/os/OSUtf.h"

#define SURROGATE_FIRST 0xD800
#define SURROGATE_HIGH_LAST 0xDBFF
#define SURROGATE_LOW_FIRST 0xDC00
#define SURROGATE_LAST 0xDFFF

static u8 UcsAnsiTable[64] = {
#include "assets/revolution/os/UcsAnsiTable.inc"
};

static u8 Ucs00[512] = {
#include "assets/revolution/os/Ucs00.inc"
};
static u8 Ucs03[512] = {
#include "assets/revolution/os/Ucs03.inc"
};
static u8 Ucs04[512] = {
#include "assets/revolution/os/Ucs04.inc"
};
static u8 Ucs20[512] = {
#include "assets/revolution/os/Ucs20.inc"
};
static u8 Ucs21[512] = {
#include "assets/revolution/os/Ucs21.inc"
};
static u8 Ucs22[512] = {
#include "assets/revolution/os/Ucs22.inc"
};
static u8 Ucs23[512] = {
#include "assets/revolution/os/Ucs23.inc"
};
static u8 Ucs25[512] = {
#include "assets/revolution/os/Ucs25.inc"
};
static u8 Ucs26[512] = {
#include "assets/revolution/os/Ucs26.inc"
};
static u8 Ucs30[512] = {
#include "assets/revolution/os/Ucs30.inc"
};
static u8 Ucs4E[512] = {
#include "assets/revolution/os/Ucs4E.inc"
};
static u8 Ucs4F[512] = {
#include "assets/revolution/os/Ucs4F.inc"
};
static u8 Ucs50[512] = {
#include "assets/revolution/os/Ucs50.inc"
};
static u8 Ucs51[512] = {
#include "assets/revolution/os/Ucs51.inc"
};
static u8 Ucs52[512] = {
#include "assets/revolution/os/Ucs52.inc"
};
static u8 Ucs53[512] = {
#include "assets/revolution/os/Ucs53.inc"
};
static u8 Ucs54[512] = {
#include "assets/revolution/os/Ucs54.inc"
};
static u8 Ucs55[512] = {
#include "assets/revolution/os/Ucs55.inc"
};
static u8 Ucs56[512] = {
#include "assets/revolution/os/Ucs56.inc"
};
static u8 Ucs57[512] = {
#include "assets/revolution/os/Ucs57.inc"
};
static u8 Ucs58[512] = {
#include "assets/revolution/os/Ucs58.inc"
};
static u8 Ucs59[512] = {
#include "assets/revolution/os/Ucs59.inc"
};
static u8 Ucs5A[512] = {
#include "assets/revolution/os/Ucs5A.inc"
};
static u8 Ucs5B[512] = {
#include "assets/revolution/os/Ucs5B.inc"
};
static u8 Ucs5C[512] = {
#include "assets/revolution/os/Ucs5C.inc"
};
static u8 Ucs5D[512] = {
#include "assets/revolution/os/Ucs5D.inc"
};
static u8 Ucs5E[512] = {
#include "assets/revolution/os/Ucs5E.inc"
};
static u8 Ucs5F[512] = {
#include "assets/revolution/os/Ucs5F.inc"
};
static u8 Ucs60[512] = {
#include "assets/revolution/os/Ucs60.inc"
};
static u8 Ucs61[512] = {
#include "assets/revolution/os/Ucs61.inc"
};
static u8 Ucs62[512] = {
#include "assets/revolution/os/Ucs62.inc"
};
static u8 Ucs63[512] = {
#include "assets/revolution/os/Ucs63.inc"
};
static u8 Ucs64[512] = {
#include "assets/revolution/os/Ucs64.inc"
};
static u8 Ucs65[512] = {
#include "assets/revolution/os/Ucs65.inc"
};
static u8 Ucs66[512] = {
#include "assets/revolution/os/Ucs66.inc"
};
static u8 Ucs67[512] = {
#include "assets/revolution/os/Ucs67.inc"
};
static u8 Ucs68[512] = {
#include "assets/revolution/os/Ucs68.inc"
};
static u8 Ucs69[512] = {
#include "assets/revolution/os/Ucs69.inc"
};
static u8 Ucs6A[512] = {
#include "assets/revolution/os/Ucs6A.inc"
};
static u8 Ucs6B[512] = {
#include "assets/revolution/os/Ucs6B.inc"
};
static u8 Ucs6C[512] = {
#include "assets/revolution/os/Ucs6C.inc"
};
static u8 Ucs6D[512] = {
#include "assets/revolution/os/Ucs6D.inc"
};
static u8 Ucs6E[512] = {
#include "assets/revolution/os/Ucs6E.inc"
};
static u8 Ucs6F[512] = {
#include "assets/revolution/os/Ucs6F.inc"
};
static u8 Ucs70[512] = {
#include "assets/revolution/os/Ucs70.inc"
};
static u8 Ucs71[512] = {
#include "assets/revolution/os/Ucs71.inc"
};
static u8 Ucs72[512] = {
#include "assets/revolution/os/Ucs72.inc"
};
static u8 Ucs73[512] = {
#include "assets/revolution/os/Ucs73.inc"
};
static u8 Ucs74[512] = {
#include "assets/revolution/os/Ucs74.inc"
};
static u8 Ucs75[512] = {
#include "assets/revolution/os/Ucs75.inc"
};
static u8 Ucs76[512] = {
#include "assets/revolution/os/Ucs76.inc"
};
static u8 Ucs77[512] = {
#include "assets/revolution/os/Ucs77.inc"
};
static u8 Ucs78[512] = {
#include "assets/revolution/os/Ucs78.inc"
};
static u8 Ucs79[512] = {
#include "assets/revolution/os/Ucs79.inc"
};
static u8 Ucs7A[512] = {
#include "assets/revolution/os/Ucs7A.inc"
};
static u8 Ucs7B[512] = {
#include "assets/revolution/os/Ucs7B.inc"
};
static u8 Ucs7C[512] = {
#include "assets/revolution/os/Ucs7C.inc"
};
static u8 Ucs7D[512] = {
#include "assets/revolution/os/Ucs7D.inc"
};
static u8 Ucs7E[512] = {
#include "assets/revolution/os/Ucs7E.inc"
};
static u8 Ucs7F[512] = {
#include "assets/revolution/os/Ucs7F.inc"
};
static u8 Ucs80[512] = {
#include "assets/revolution/os/Ucs80.inc"
};
static u8 Ucs81[512] = {
#include "assets/revolution/os/Ucs81.inc"
};
static u8 Ucs82[512] = {
#include "assets/revolution/os/Ucs82.inc"
};
static u8 Ucs83[512] = {
#include "assets/revolution/os/Ucs83.inc"
};
static u8 Ucs84[512] = {
#include "assets/revolution/os/Ucs84.inc"
};
static u8 Ucs85[512] = {
#include "assets/revolution/os/Ucs85.inc"
};
static u8 Ucs86[512] = {
#include "assets/revolution/os/Ucs86.inc"
};
static u8 Ucs87[512] = {
#include "assets/revolution/os/Ucs87.inc"
};
static u8 Ucs88[512] = {
#include "assets/revolution/os/Ucs88.inc"
};
static u8 Ucs89[512] = {
#include "assets/revolution/os/Ucs89.inc"
};
static u8 Ucs8A[512] = {
#include "assets/revolution/os/Ucs8A.inc"
};
static u8 Ucs8B[512] = {
#include "assets/revolution/os/Ucs8B.inc"
};
static u8 Ucs8C[512] = {
#include "assets/revolution/os/Ucs8C.inc"
};
static u8 Ucs8D[512] = {
#include "assets/revolution/os/Ucs8D.inc"
};
static u8 Ucs8E[512] = {
#include "assets/revolution/os/Ucs8E.inc"
};
static u8 Ucs8F[512] = {
#include "assets/revolution/os/Ucs8F.inc"
};
static u8 Ucs90[512] = {
#include "assets/revolution/os/Ucs90.inc"
};
static u8 Ucs91[512] = {
#include "assets/revolution/os/Ucs91.inc"
};
static u8 Ucs92[512] = {
#include "assets/revolution/os/Ucs92.inc"
};
static u8 Ucs93[512] = {
#include "assets/revolution/os/Ucs93.inc"
};
static u8 Ucs94[512] = {
#include "assets/revolution/os/Ucs94.inc"
};
static u8 Ucs95[512] = {
#include "assets/revolution/os/Ucs95.inc"
};
static u8 Ucs96[512] = {
#include "assets/revolution/os/Ucs96.inc"
};
static u8 Ucs97[512] = {
#include "assets/revolution/os/Ucs97.inc"
};
static u8 Ucs98[512] = {
#include "assets/revolution/os/Ucs98.inc"
};
static u8 Ucs99[512] = {
#include "assets/revolution/os/Ucs99.inc"
};
static u8 Ucs9A[512] = {
#include "assets/revolution/os/Ucs9A.inc"
};
static u8 Ucs9B[512] = {
#include "assets/revolution/os/Ucs9B.inc"
};
static u8 Ucs9C[512] = {
#include "assets/revolution/os/Ucs9C.inc"
};
static u8 Ucs9D[512] = {
#include "assets/revolution/os/Ucs9D.inc"
};
static u8 Ucs9E[512] = {
#include "assets/revolution/os/Ucs9E.inc"
};
static u8 Ucs9F[512] = {
#include "assets/revolution/os/Ucs9F.inc"
};
static u8 UcsFF[512] = {
#include "assets/revolution/os/UcsFF.inc"
};

static u8* UcsSjisTable[256] = {
    Ucs00, NULL, NULL, Ucs03, Ucs04, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    Ucs20, Ucs21, Ucs22, Ucs23, NULL, Ucs25, Ucs26, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    Ucs30, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, Ucs4E, Ucs4F,
    Ucs50, Ucs51, Ucs52, Ucs53, Ucs54, Ucs55, Ucs56, Ucs57,
    Ucs58, Ucs59, Ucs5A, Ucs5B, Ucs5C, Ucs5D, Ucs5E, Ucs5F,
    Ucs60, Ucs61, Ucs62, Ucs63, Ucs64, Ucs65, Ucs66, Ucs67,
    Ucs68, Ucs69, Ucs6A, Ucs6B, Ucs6C, Ucs6D, Ucs6E, Ucs6F,
    Ucs70, Ucs71, Ucs72, Ucs73, Ucs74, Ucs75, Ucs76, Ucs77,
    Ucs78, Ucs79, Ucs7A, Ucs7B, Ucs7C, Ucs7D, Ucs7E, Ucs7F,
    Ucs80, Ucs81, Ucs82, Ucs83, Ucs84, Ucs85, Ucs86, Ucs87,
    Ucs88, Ucs89, Ucs8A, Ucs8B, Ucs8C, Ucs8D, Ucs8E, Ucs8F,
    Ucs90, Ucs91, Ucs92, Ucs93, Ucs94, Ucs95, Ucs96, Ucs97,
    Ucs98, Ucs99, Ucs9A, Ucs9B, Ucs9C, Ucs9D, Ucs9E, Ucs9F,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, UcsFF,
};

const u8* OSUTF8to32(const u8* utf8, u32* utf32) {
    u32 code;
    u32 follow;
    u32 i;
    u32 next;

    code = *utf8;
    if (code != 0) {
        utf8++;
    }

    if ((code & 0x80) == 0) {
        follow = 0;
    } else if ((code & 0xE0) == 0xC0) {
        code &= 0x1F;
        follow = 1;
    } else if ((code & 0xF0) == 0xE0) {
        code &= 0x0F;
        follow = 2;
    } else if ((code & 0xF8) == 0xF0) {
        code &= 0x07;
        follow = 3;
    } else {
        return NULL;
    }

    for (i = 0; i < follow; i++) {
        next = *utf8++;
        code <<= 6;
        if ((next & 0xC0) != 0x80) {
            return NULL;
        }
        code |= next & 0x3F;
    }

    if (code <= 0x7F) {
        if (follow != 0) {
            return NULL;
        }
    } else if (code <= 0x7FF) {
        if (follow != 1) {
            return NULL;
        }
    } else if (code <= 0xFFFF) {
        if (follow != 2) {
            return NULL;
        }
    }

    if (SURROGATE_FIRST <= code && code <= SURROGATE_LAST) {
        return NULL;
    }

    *utf32 = code;
    return utf8;
}

const u16* OSUTF16to32(const u16* utf16, u32* utf32) {
    u16 first;
    u16 second;
    u32 code;

    first = *utf16;
    if (first != 0) {
        utf16++;
    }

    if (first < SURROGATE_FIRST || SURROGATE_LAST < first) {
        code = first;
    } else if (first <= SURROGATE_HIGH_LAST) {
        second = *utf16++;
        if (SURROGATE_LOW_FIRST <= second && second <= SURROGATE_LAST) {
            code = ((first & 0x3FF) << 10) | (second & 0x3FF);
            code += 0x10000;
        } else {
            return NULL;
        }
    } else {
        return NULL;
    }

    *utf32 = code;
    return utf16;
}

u8 OSUTF32toANSI(u32 utf32) {
    int i;

    if (utf32 > 0xFF) {
        return 0;
    }
    if (utf32 < 0x80 || 0x9F < utf32) {
        return utf32;
    }
    if (0x152 <= utf32 && utf32 <= 0x2122) {
        for (i = 0; i < 32; i++) {
            if (utf32 == ((u16*)UcsAnsiTable)[i]) {
                return i + 0x80;
            }
        }
    }
    return 0;
}

u16 OSUTF32toSJIS(u32 utf32) {
    u16* page;

    if (utf32 >= 0x10000) {
        return 0;
    }

    page = (u16*)UcsSjisTable[(utf32 >> 8) & 0xFF];
    if (page != NULL) {
        return page[utf32 & 0xFF];
    }
    return 0;
}
