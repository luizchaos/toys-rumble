#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSTime.h"
#include "revolution/wpad/WPADInternal.h"
#include "string.h"

// The host picks 10 random bytes and proves with a 6-byte answer that it knows the tables. The extension checks it
// and both sides derive the same cipher from the 16 bytes. Third-party extensions use other tables

#define PAGE(n) ((n) * 256)
#define RANDOM_LENGTH 10
#define ANSWER_LENGTH 6
#define ANSWERS 7

// All tables are taken from the original executable

static u8 sAnswers[ANSWERS * ANSWER_LENGTH] = {
#include "assets/revolution/wpad/sAnswers.inc"
};

static u8 sTables[PAGE(9)] = {
#include "assets/revolution/wpad/sTables.inc"
};

static u8 sThirdPartyAnswers[ANSWERS * ANSWER_LENGTH] = {
#include "assets/revolution/wpad/sThirdPartyAnswers.inc"
};

static u8 sThirdPartyTables[PAGE(9)] = {
#include "assets/revolution/wpad/sThirdPartyTables.inc"
};

static u8 sSeed;
static u8 sMultiplier;
static u8 sIncrement;
static u8 sModulus;

static u8 Random(void) {
    sSeed = (u32)(sSeed * sMultiplier + sIncrement) % sModulus;
    return sSeed;
}

static u8 RotateRight(u8 value, u8 bits) {
    u8 shift = bits % 8;
    u8 result = (value >> shift) | (value << (8 - shift));

    return result;
}

static u8 RotateLeft(u8 value, u8 bits) {
    u8 shift = bits % 8;
    u8 result = (value << shift) | (value >> (8 - shift));

    return result;
}

#define SEED_RANDOM() \
    sSeed = (OSGetTick() >> 8) & 0xFF; \
    sMultiplier = (OSGetTick() >> 16) & 0x3F; \
    sIncrement = (OSGetTick() >> 24) & 0x4C; \
    sModulus = 0xFF

#define PRINT_RANDOM(answers, tables) \
    DEBUGPrint("ans : %d %d %d %d %d %d\n", (answers)[first], (answers)[first + 1], (answers)[first + 2], \
               (answers)[first + 3], (answers)[first + 4], (answers)[first + 5]); \
    DEBUGPrint("rand: %d %d %d %d %d %d %d %d %d %d\n", rnd[0], rnd[1], rnd[2], rnd[3], rnd[4], rnd[5], rnd[6], \
               rnd[7], rnd[8], rnd[9]); \
    DEBUGPrint("t0  : %d %d %d %d %d %d %d %d %d %d\n", (tables)[rnd[0]], (tables)[rnd[1]], (tables)[rnd[2]], \
               (tables)[rnd[3]], (tables)[rnd[4]], (tables)[rnd[5]], (tables)[rnd[6]], (tables)[rnd[7]], \
               (tables)[rnd[8]], (tables)[rnd[9]])

#define PRINT_KEY() \
    DEBUGPrint("key : %d %d %d %d %d %d \n", key[0], key[1], key[2], key[3], key[4], key[5])

#define MIX(tables, a, b) ((tables)[(a) + PAGE(index + 1)] ^ (tables)[(b) + PAGE(index + 2)])

#define DERIVE_CIPHER(tables) \
    add[0] = MIX(tables, key[4], rnd[3]); \
    add[1] = MIX(tables, key[2], rnd[5]); \
    add[2] = MIX(tables, key[5], rnd[7]); \
    add[3] = MIX(tables, key[0], rnd[2]); \
    add[4] = MIX(tables, key[1], rnd[4]); \
    add[5] = MIX(tables, key[3], rnd[9]); \
    add[6] = MIX(tables, rnd[0], rnd[6]); \
    add[7] = MIX(tables, rnd[1], rnd[8]); \
    xor[0] = MIX(tables, key[0], rnd[1]); \
    xor[1] = MIX(tables, key[5], rnd[4]); \
    xor[2] = MIX(tables, key[3], rnd[0]); \
    xor[3] = MIX(tables, key[2], rnd[9]); \
    xor[4] = MIX(tables, key[4], rnd[7]); \
    xor[5] = MIX(tables, key[1], rnd[8]); \
    xor[6] = MIX(tables, rnd[3], rnd[5]); \
    xor[7] = MIX(tables, rnd[2], rnd[6]); \
    DEBUGPrint("ft  : %d %d %d %d %d %d %d %d\n", add[0], add[1], add[2], add[3], add[4], add[5], add[6], add[7]); \
    DEBUGPrint("sb  : %d %d %d %d %d %d %d %d\n", xor[0], xor[1], xor[2], xor[3], xor[4], xor[5], xor[6], xor[7])

// Both parts of the key are sent backwards
#define STORE_KEY() \
    for (i = 0; i < RANDOM_LENGTH; i++) { \
        wpd->key[i] = rnd[RANDOM_LENGTH - 1 - i]; \
    } \
    for (i = 0; i < ANSWER_LENGTH; i++) { \
        wpd->key[RANDOM_LENGTH + i] = key[ANSWER_LENGTH - 1 - i]; \
    } \
    memcpy(wpd->cipherAdd, add, sizeof(wpd->cipherAdd)); \
    memcpy(wpd->cipherXor, xor, sizeof(wpd->cipherXor))

#define ANSWER(i, a, b, c, d) \
    (u8)((RotateRight((u8)(sAnswers[i] ^ sTables[rnd[a]]), sTables[rnd[b]]) - sTables[rnd[c]]) ^ \
         sTables[rnd[d]])

void WPADiCreateKey(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    u8 index;
    u8 first;
    u8 add[8];
    u8 xor[8];
    u8 rnd[RANDOM_LENGTH];
    u8 key[ANSWER_LENGTH];
    u8 i;
    BOOL enabled;

    SEED_RANDOM();
    index = Random() % ANSWERS;
    first = index * ANSWER_LENGTH;

    for (i = 0; i < RANDOM_LENGTH; i++) {
        rnd[i] = sTables[Random()];
    }
    PRINT_RANDOM(sAnswers, sTables);

    enabled = OSDisableInterrupts();

    key[0] = ANSWER(first, 5, 2, 9, 4);
    key[1] = ANSWER(first + 1, 1, 0, 5, 7);
    key[2] = ANSWER(first + 2, 6, 8, 2, 0);
    key[3] = ANSWER(first + 3, 4, 7, 3, 2);
    key[4] = ANSWER(first + 4, 1, 6, 3, 4);
    key[5] = ANSWER(first + 5, 7, 8, 5, 9);
    PRINT_KEY();

    DERIVE_CIPHER(sTables);
    STORE_KEY();

    OSRestoreInterrupts(enabled);
}

#undef ANSWER
#define ANSWER(i, a, b, c, d) \
    (u8)((RotateLeft((u8)(sThirdPartyAnswers[i] ^ sThirdPartyTables[rnd[a]]), sThirdPartyTables[rnd[b]]) + \
          sThirdPartyTables[rnd[c]]) ^ \
         sThirdPartyTables[rnd[d]])

void WPADiCreateKeyFor3rd(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    u8 index;
    u8 first;
    u8 add[8];
    u8 xor[8];
    u8 rnd[RANDOM_LENGTH];
    u8 key[ANSWER_LENGTH];
    u8 i;
    BOOL enabled;

    SEED_RANDOM();
    index = Random() % ANSWERS;
    first = index * ANSWER_LENGTH;

    for (i = 0; i < RANDOM_LENGTH; i++) {
        rnd[i] = sThirdPartyTables[Random()];
    }
    PRINT_RANDOM(sThirdPartyAnswers, sThirdPartyTables);

    enabled = OSDisableInterrupts();

    key[0] = ANSWER(first, 0, 1, 6, 7);
    key[1] = ANSWER(first + 1, 4, 2, 3, 1);
    key[2] = ANSWER(first + 2, 2, 8, 4, 5);
    key[3] = ANSWER(first + 3, 6, 9, 7, 0);
    key[4] = ANSWER(first + 4, 5, 4, 8, 1);
    key[5] = ANSWER(first + 5, 9, 3, 8, 5);
    PRINT_KEY();

    DERIVE_CIPHER(sThirdPartyTables);
    STORE_KEY();

    OSRestoreInterrupts(enabled);
}

void WPADiDecode(s32 chan, void* data, u16 length, u16 offset) {
    WPADControlBlock* wpd = _wpdcb[chan];
    u8* bytes;
    u8 index;
    u16 i;

    bytes = (u8*)data;
    for (i = 0; i < length; i++) {
        index = (u8)((offset + i) % 8);
        bytes[i] = (u8)(wpd->cipherAdd[index] + (bytes[i] ^ wpd->cipherXor[index]));
    }
}
