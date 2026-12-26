#include "game/core/LuckyNumber.h"

// Each number from 0 to 99 once, out of order
const u8 gLuckyNumberTable[100] = {
    70, 37, 83, 20, 99, 22, 65, 31, 13, 32, 64, 16, 10, 72, 19, 68, 77, 40, 90, 43,
    23, 24, 14, 56, 5, 7, 48, 8, 55, 52, 91, 47, 66, 78, 85, 62, 86, 69, 15, 75,
    41, 73, 76, 49, 98, 94, 63, 12, 71, 35, 59, 38, 42, 97, 58, 67, 53, 36, 18, 61,
    87, 79, 89, 0, 39, 44, 6, 11, 21, 92, 29, 82, 54, 80, 57, 33, 84, 51, 81, 46,
    3, 28, 1, 30, 17, 50, 96, 34, 2, 45, 95, 26, 88, 4, 27, 9, 74, 93, 60, 25,
};

static const u32 FIRST_KEY = 66339863;
static const u32 SECOND_KEY = 93740587;
static const u32 THIRD_KEY = 22531951;
static const u32 FOURTH_KEY = 39631509;

static const int PART_LIMIT = 10000;
static const u32 HALF_LIMIT = 100000000;

static inline void Mix(u16& part0, u16& part1, u16& part2, u16& part3, u32 key, u32 nextKey) {
    u32 low = (static_cast<u64>(part0 + part1 * PART_LIMIT) * key + nextKey) % HALF_LIMIT;
    u32 high = (static_cast<u64>(part2 + part3 * PART_LIMIT) * nextKey + key) % HALF_LIMIT;
    part2 = low / PART_LIMIT;
    part1 = low % PART_LIMIT;
    part0 = high / PART_LIMIT;
    part3 = high % PART_LIMIT;
}

static inline int Replace(int value, const u8* table) {
    return table[value / 100] * 100 + table[value % 100];
}

void ScrambleLuckyNumber(u16* parts) {
    Mix(parts[0], parts[1], parts[2], parts[3], FIRST_KEY, SECOND_KEY);
    Mix(parts[0], parts[1], parts[2], parts[3], SECOND_KEY, THIRD_KEY);
    Mix(parts[0], parts[1], parts[2], parts[3], THIRD_KEY, FOURTH_KEY);
    Mix(parts[0], parts[1], parts[2], parts[3], FOURTH_KEY, FIRST_KEY);
}

u16 CalculateLuckyNumberCheck(const u16* parts, const u8* table) {
    u16 part0 = parts[0];
    u16 part1 = parts[1];
    u16 part2 = parts[2];
    u16 part3 = parts[3];
    Mix(part0, part1, part2, part3, FIRST_KEY, SECOND_KEY);
    Mix(part0, part1, part2, part3, SECOND_KEY, THIRD_KEY);
    Mix(part0, part1, part2, part3, THIRD_KEY, FOURTH_KEY);
    Mix(part0, part1, part2, part3, FOURTH_KEY, FIRST_KEY);

    u16 check = part0;
    check = (Replace(check, table) + part1) % PART_LIMIT;
    check = (Replace(check, table) + part2) % PART_LIMIT;
    check = (Replace(check, table) + part3) % PART_LIMIT;
    return Replace(check, table);
}
