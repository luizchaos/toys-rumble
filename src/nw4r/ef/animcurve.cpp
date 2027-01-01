#include "nw4r/ef.h"
#include "nw4r/ef_animcurve.h"
#include "nw4r/ef_curveinternal.h"

namespace nw4r {
namespace ef {

// The number of bits in each mask
static u8 sComponentCounts[256] = {
    0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4,
    1, 2, 2, 3, 2, 3, 3, 4, 2, 3, 3, 4, 3, 4, 4, 5,
    1, 2, 2, 3, 2, 3, 3, 4, 2, 3, 3, 4, 3, 4, 4, 5,
    2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6,
    1, 2, 2, 3, 2, 3, 3, 4, 2, 3, 3, 4, 3, 4, 4, 5,
    2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6,
    2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6,
    3, 4, 4, 5, 4, 5, 5, 6, 4, 5, 5, 6, 5, 6, 6, 7,
    1, 2, 2, 3, 2, 3, 3, 4, 2, 3, 3, 4, 3, 4, 4, 5,
    2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6,
    2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6,
    3, 4, 4, 5, 4, 5, 5, 6, 4, 5, 5, 6, 5, 6, 6, 7,
    2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6,
    3, 4, 4, 5, 4, 5, 5, 6, 4, 5, 5, 6, 5, 6, 6, 7,
    3, 4, 4, 5, 4, 5, 5, 6, 4, 5, 5, 6, 5, 6, 6, 7,
    4, 5, 5, 6, 5, 6, 6, 7, 5, 6, 6, 7, 6, 7, 7, 8,
};

// The highest bit in each mask
static u8 sLastComponents[256] = {
    0, 1, 2, 2, 4, 4, 4, 4, 8, 8, 8, 8, 8, 8, 8, 8,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32,
    32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32,
    64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
    64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
    64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
    64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
    128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128,
    128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128,
    128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128,
    128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128,
    128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128,
    128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128,
    128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128,
    128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128,
};

enum CurveInterpolation {
    CURVE_LINEAR,
    CURVE_SMOOTH, // The other bits have the slopes of the two sides
    CURVE_STEP,
    CURVE_INTERPOLATION_MASK = 3,
};

// The flags of a key, from its values
#define KEY_FLAGS(values) (*(reinterpret_cast<const u8*>(values) - 10))

float AnimCurveCalcTime(u8* curve, u32 tick, u32 life) {
    u16 frame;
    u32 loop;
    return CalcTime(reinterpret_cast<const CurveHeader*>(curve), tick, life, frame, loop);
}

u16 AnimCurveCalcFrameStep(u8* curve, u32 tick, u32 life) {
    u32 loop;
    bool isLast;
    return CalcFrameStep(reinterpret_cast<const CurveHeader*>(curve), tick, life, loop, isLast);
}

// The same as HashCurveSeed, with the sums in another order
inline u32 HashCurveSeedInOrder(u16 objectSeed, u16 curveSeed, u16 index, u32 loop) {
    CurveRandomSeed hash;
    hash.word = (u32)objectSeed * 0x3F81F635 + (u32)curveSeed * 0x30A74193 + (u32)index * 0x371097E7 +
                (u32)loop * 0x7B929 + 0x4BF53;
    hash.bytes[2] ^= hash.bytes[3];
    hash.bytes[1] ^= hash.bytes[2];
    hash.bytes[0] ^= hash.bytes[1];
    return hash.word;
}

// A number in a class, which changes the registers that the compiler chooses
struct ByteCurveValue {
    float value;

    ByteCurveValue(float value) : value(value) {}
    ByteCurveValue(const ByteCurveValue& other) : value(other.value) {}
    operator float() const { return value; }
};

inline u8 InterpolateByteCurveInternal(u32 t, u8 start, u8 end, u16 type) {
    u8 from = start;
    u8 to = end;
    if (from == to) {
        return static_cast<u8>(start);
    }
    switch (type & CURVE_INTERPOLATION_MASK) {
    case CURVE_LINEAR:
        return (u8)(from + ((t * (to - from)) >> 16));
    case CURVE_SMOOTH: {
        float x = (float)t;
        x = x / 65536.0f;
        if (type == CURVE_SMOOTH) {
            float base = (float)from;
            ByteCurveValue weight = 3.0f - 2.0f * x;
            return base + x * (x * (weight.value * (float)(int)(to - from)));
        } else {
            float endSlope = ((type >> 2) & 1) == 0 ? 0.0f : 1.5f;
            float startSlope = ((type >> 3) & 1) == 0 ? 0.0f : 1.5f;
            float base = (float)from;
            ByteCurveValue change = x * (float)(int)(to - from);
            ByteCurveValue cubic = x * (x * (startSlope + endSlope - 2.0f));
            ByteCurveValue square = x * (3.0f + (-2.0f * startSlope - endSlope));
            float result = base + change * (startSlope + (cubic + square));
            if (result < 0.0f) {
                return 0;
            }
            if (result > 255.0f) {
                return 255;
            }
            return result;
        }
    }
    case CURVE_STEP:
        return static_cast<u8>(start);
    default:
        return 0;
    }
}

inline u8 InterpolateByteCurve(u32 t, u8 start, u8 end, u16 type) {
    return InterpolateByteCurveInternal(t, start, end, type);
}

inline void FindByteCurveKeys(u32* index, BOOL* isExact, u16* leftFrame, u16* rightFrame,
                              s32 frame, float time, const u16* keys, u32 stride, s32 lowest, s32 high) {
    s32 low = lowest;
    s32 middle = (low + high) / 2;
    BOOL isAtFrame = FAbs((float)frame - time) < 1.1920929e-07f;
    u16 first = ReadCurveKeyFrame(keys, stride, low);
    *leftFrame = first;
    if (frame < first) {
        *index = low;
        *isExact = true;
        return;
    }
    if (frame == first) {
        *index = low;
        if (low == high) {
            *isExact = true;
            return;
        }
        *isExact = isAtFrame;
        if (!isAtFrame) {
            *rightFrame = ReadCurveKeyFrame(keys, stride, low + 1);
        }
        return;
    }

    u16 last = ReadCurveKeyFrame(keys, stride, high);
    *rightFrame = last;
    if (last <= frame) {
        *index = high;
        *isExact = true;
        return;
    }

    s32 current = ReadCurveKeyFrame(keys, stride, middle);
    while (low < middle) {
        if (frame == current) {
            *index = middle;
            *isExact = isAtFrame;
            if (isAtFrame) {
                return;
            }
            *leftFrame = current;
            *rightFrame = ReadCurveKeyFrame(keys, stride, *index + 1);
            return;
        } else if (current < frame) {
            low = middle;
            *leftFrame = current;
        } else {
            high = middle;
            *rightFrame = current;
        }
        middle = (low + high) / 2;
        current = ReadCurveKeyFrame(keys, stride, middle);
    }
    *index = low;
    *isExact = false;
}

static inline u16 GetByteCurveType(const u8* values, const u8* type, u16& start) {
    start = *values;
    return *type;
}

inline u16 GetRandomByteCurveType(s32 value, const u8* type, u32& start) {
    start = static_cast<u32>(value);
    return *type;
}

static inline u8 GetByteCurveEnd(const u8* startValues, const u8* endValues, const u8* typeValues, u16& start,
                                 u8& type) {
    start = *startValues;
    type = *typeValues;
    type = static_cast<u8>(type);
    return *endValues;
}

// The assignments of some variables to themselves, in these functions, only keep the registers of the original

void AnimCurveExecuteU8(u8* curve, u8* target, u32 tick, u16 seed, u32 life) {
    u32 rangeSize;
    u32 flags;
    u32 fitPeriod;
    u8 components;
    u8 lastBit;
    u32 stride;
    const u8* keys;
    const u8* ranges;
    const u8* randomTable;
    u32 leftLoop;
    u32 rightLoop;
    const u8* keyData;
    u32 index;
    u16 leftFrame;
    u16 rightFrame;
    if (curve[0] == CURVE_MAGIC_BAKED) {
        AnimCurveExecuteBakedU8(curve, target, tick, life);
        return;
    }

    components = curve[3];
    const CurveHeader* header;
    const u8* names;
    float time;
    u16 frame;
    BOOL isExact;
    lastBit = sLastComponents[components];
    u32 count = sComponentCounts[components];
    if (count == 0) {
        return;
    }
    stride = (count + 0xD) & ~1;
    SplitCurve(curve, &header, &keys, &ranges, &randomTable, &names);
    rangeSize = count * 2;

    u16 frameCount = header->frameCount;
    leftLoop = 0;
    if (frameCount <= 1) {
        time = 0.0f;
        leftLoop = tick;
        frame = 0;
    } else {
        flags = header->processFlags;
        if (!(flags & CurveHeader::PROCESS_INFINITE_LOOP) && header->loopCount <= 1) {
            if (!(flags & CurveHeader::PROCESS_FIT)) {
                frame = tick;
                if (tick >= frameCount - 1) {
                    frame = frameCount - 1;
                }
                time = frame;
            } else {
                if (life == 1) {
                    time = frameCount - 1;
                } else {
                    time = tick * (static_cast<float>(frameCount - 1) / (life - 1));
                    if (time > static_cast<float>(frameCount - 1)) {
                        time = static_cast<float>(frameCount - 1);
                    }
                }
                frame = time;
            }
        } else if (!(flags & CurveHeader::PROCESS_FIT)) {
            u32 period = frameCount - 1;
            leftLoop = tick / period;
            if (!(flags & CurveHeader::PROCESS_TURN)) {
                if (!(flags & CurveHeader::PROCESS_INFINITE_LOOP) && leftLoop >= header->loopCount) {
                    frame = period;
                    leftLoop = static_cast<u8>(header->loopCount - 1);
                } else {
                    frame = tick - leftLoop * period;
                }
            } else {
                if (!(flags & CurveHeader::PROCESS_INFINITE_LOOP) && leftLoop >= header->loopCount) {
                    if (header->loopCount % 2 == 0) {
                        frame = 0;
                    } else {
                        frame = period;
                    }
                    leftLoop = static_cast<u8>(header->loopCount - 1);
                } else if (leftLoop % 2 == 0) {
                    frame = tick - leftLoop * period;
                } else {
                    frame = period * (leftLoop + 1) - tick;
                }
            }
            time = frame;
        } else if (tick >= life - 1) {
            if (!(flags & CurveHeader::PROCESS_TURN) || header->loopCount % 2 != 0) {
                frame = static_cast<u16>(frameCount - 1);
            } else {
                frame = 0;
            }
            time = frame;
            leftLoop = static_cast<u8>(header->loopCount - 1);
        } else {
            fitPeriod = header->frameCount - 1;
            float scale = header->loopCount * (static_cast<float>(static_cast<int>(fitPeriod)) / (life - 1));
            u32 fitLoop = tick * scale / static_cast<int>(fitPeriod);
            leftLoop = fitLoop;
            float fitTime = tick * scale - fitLoop * fitPeriod;
            if (!(flags & CurveHeader::PROCESS_TURN)) {
                time = fitTime;
            } else if (fitLoop % 2 == 0) {
                time = fitTime;
            } else {
                time = static_cast<float>(static_cast<int>(fitPeriod)) - fitTime;
            }
            frame = time;
        }
    }
    rightLoop = leftLoop;

    keyData = keys + 4;
    FindByteCurveKeys(&index, &isExact, &leftFrame, &rightFrame, frame, time, (const u16*)keyData, stride, 0,
                      ((const CurveTable*)keys)->count - 1);
    if (isExact) {
        const u8* values = keyData + index * stride + 12;
        if (KEY_FLAGS(values) == 0) {
            for (u16 bit = 1; bit <= lastBit; bit = (u16)(bit << 1)) {
                if ((components & bit) != 0) {
                    *target = *values++;
                }
                target++;
            }
            return;
        }

        u16 randomIndex = *(const u16*)values;
        u32 hash = HashCurveSeedInOrder(seed, header->randomSeed, randomIndex, leftLoop);
        u8 scale;
        u8 base;
        const RandomRangeU8* range;
        if ((KEY_FLAGS(values) & CurveKey::RANDOM_TABLE) == 0) {
            const u8* address = ranges + randomIndex * rangeSize;
            address = static_cast<const u8*>(address);
            range = reinterpret_cast<const RandomRangeU8*>(address + 4);
        } else {
            const u8* address = randomTable + rangeSize * ((hash >> 16) % *(const u16*)randomTable);
            address = static_cast<const u8*>(address);
            range = reinterpret_cast<const RandomRangeU8*>(address + 4);
            hash = NextCurveSeed(hash);
        }
        for (u16 bit = 1; bit <= lastBit; bit = (u16)(bit << 1)) {
            if ((components & bit) != 0) {
                base = range->base;
                scale = range->size;
                range++;
                s32 value = base + scale * (s16)(hash >> 16) / 32768;
                if (value < 0) {
                    value = 0;
                }
                if (value > 255) {
                    value = 255;
                }
                *target = value;
            }
            if (!(header->processFlags & CurveHeader::PROCESS_SYNC)) {
                hash = NextCurveSeed(hash);
            }
            target++;
        }
        return;
    }

    AdvanceCurveLoops(header, (const CurveTable*)keys, index, &leftLoop, &rightLoop);
    const u8* leftValues;
    u32 t = (u32)(65536.0f * (time - (float)leftFrame)) / (rightFrame - leftFrame);
    const CurveKey* leftKey = (const CurveKey*)(keyData + index * stride);
    leftValues = leftKey->data.bytes;
    const CurveKey* rightKey = (const CurveKey*)(keyData + (index + 1) * stride);
    const u8* rightValues = rightKey->data.bytes;
    const u8* types = leftKey->interpolations;
    BOOL isLeftRandom = KEY_FLAGS(leftValues) != 0;
    BOOL isRightRandom = KEY_FLAGS(rightValues) != 0;

    if (!isLeftRandom && !isRightRandom) {
        for (u16 bit = 1; bit <= lastBit; bit = (u16)(bit << 1)) {
            if ((components & bit) != 0) {
                u16 start;
                u8 end;
                u8 type;
                end = GetByteCurveEnd(leftValues, rightValues, types, start, type);
                *target = InterpolateByteCurve(t, start, end, type);
                leftValues++;
                rightValues++;
            }
            types++;
            target++;
        }
        return;
    }

    if (isLeftRandom && !isRightRandom) {
        u16 leftIndex = *(const u16*)leftValues;
        u32 leftHash = HashCurveSeedInOrder(seed, header->randomSeed, leftIndex, leftLoop);
        const RandomRangeU8* leftRange;
        if ((KEY_FLAGS(leftValues) & CurveKey::RANDOM_TABLE) == 0) {
            leftRange = (const RandomRangeU8*)(ranges + leftIndex * rangeSize + 4);
        } else {
            leftRange =
                (const RandomRangeU8*)(randomTable + rangeSize * ((leftHash >> 16) % *(const u16*)randomTable) + 4);
            leftHash = NextCurveSeed(leftHash);
        }
        for (u16 bit = 1; bit <= lastBit; bit = (u16)(bit << 1)) {
            if ((components & bit) != 0) {
                u8 scaleLeft;
                u8 baseLeft = leftRange->base;
                scaleLeft = leftRange->size;
                leftRange++;
                s32 leftValue = baseLeft + scaleLeft * (s16)(leftHash >> 16) / 32768;
                if (leftValue < 0) {
                    leftValue = 0;
                }
                if (leftValue > 255) {
                    leftValue = 255;
                }
                u32 start;
                u16 type = GetRandomByteCurveType(leftValue, types, start);
                *target = InterpolateByteCurve(t, static_cast<u8>(static_cast<u64>(static_cast<u32>(start))),
                                               *rightValues, type);
                rightValues++;
            }
            if (!(header->processFlags & CurveHeader::PROCESS_SYNC)) {
                leftHash = NextCurveSeed(leftHash);
            }
            types++;
            target++;
        }
        return;
    }

    if (!isLeftRandom && isRightRandom) {
        u16 rightIndex = *(const u16*)rightValues;
        u32 rightHash = HashCurveSeedInOrder(seed, header->randomSeed, rightIndex, rightLoop);
        const RandomRangeU8* rightRange;
        if ((KEY_FLAGS(rightValues) & CurveKey::RANDOM_TABLE) == 0) {
            rightRange = (const RandomRangeU8*)(ranges + rightIndex * rangeSize + 4);
        } else {
            rightRange =
                (const RandomRangeU8*)(randomTable + rangeSize * ((rightHash >> 16) % *(const u16*)randomTable) + 4);
            rightHash = NextCurveSeed(rightHash);
        }
        for (u16 bit = 1; bit <= lastBit; bit = (u16)(bit << 1)) {
            if ((components & bit) != 0) {
                u8 scaleRight;
                u8 baseRight = rightRange->base;
                scaleRight = rightRange->size;
                rightRange++;
                s32 rightValue = baseRight + scaleRight * (s16)(rightHash >> 16) / 32768;
                if (rightValue < 0) {
                    rightValue = 0;
                }
                if (rightValue > 255) {
                    rightValue = 255;
                }
                u16 start;
                u16 type;
                type = GetByteCurveType(leftValues, types, start);
                *target = InterpolateByteCurve(t, start,
                                               static_cast<u8>(static_cast<u64>(static_cast<u32>(rightValue))), type);
                leftValues++;
            }
            if (!(header->processFlags & CurveHeader::PROCESS_SYNC)) {
                rightHash = NextCurveSeed(rightHash);
            }
            types++;
            target++;
        }
        return;
    }

    u16 leftIndex;
    u32 leftHash;
    u16 rightIndex;
    u32 rightHash;
    const RandomRangeU8* rightRange;
    const RandomRangeU8* leftRange;
    leftIndex = *(const u16*)leftValues;
    leftHash = HashCurveSeedInOrder(seed, header->randomSeed, leftIndex, leftLoop);
    if ((KEY_FLAGS(leftValues) & CurveKey::RANDOM_TABLE) == 0) {
        const u8* address = ranges + leftIndex * rangeSize;
        address = static_cast<const u8*>(address);
        leftRange = reinterpret_cast<const RandomRangeU8*>(address + 4);
    } else {
        const u8* address = randomTable + rangeSize * ((leftHash >> 16) % *(const u16*)randomTable);
        address = static_cast<const u8*>(address);
        leftRange = reinterpret_cast<const RandomRangeU8*>(address + 4);
        leftHash = NextCurveSeed(leftHash);
    }
    rightIndex = *(const u16*)rightValues;
    rightHash = HashCurveSeedInOrder(seed, header->randomSeed, rightIndex, rightLoop);
    if ((KEY_FLAGS(rightValues) & CurveKey::RANDOM_TABLE) == 0) {
        const u8* address = ranges + rightIndex * rangeSize;
        address = static_cast<const u8*>(address);
        rightRange = reinterpret_cast<const RandomRangeU8*>(address + 4);
    } else {
        rightRange =
            (const RandomRangeU8*)(randomTable + rangeSize * ((rightHash >> 16) % *(const u16*)randomTable) + 4);
        rightHash = NextCurveSeed(rightHash);
    }

    s32 leftValue;
    for (u16 bit = 1; bit <= lastBit; bit = (u16)(bit << 1)) {
        if ((components & bit) != 0) {
            u8 scaleLeft;
            u8 baseLeft = leftRange->base;
            scaleLeft = leftRange->size;
            leftRange++;
            leftValue = baseLeft + scaleLeft * (s16)(leftHash >> 16) / 32768;
            if (leftValue < 0) {
                leftValue = 0;
            }
            if (leftValue > 255) {
                leftValue = 255;
            }
            u8 scaleRight;
            u8 baseRight;
            u32 isSync;
            isSync = header->processFlags & CurveHeader::PROCESS_SYNC;
            if (isSync == 0) {
                leftHash = NextCurveSeed(leftHash);
            }
            baseRight = rightRange->base;
            scaleRight = rightRange->size;
            rightRange++;
            s32 rightValue = baseRight + scaleRight * (s16)(rightHash >> 16) / 32768;
            if (rightValue < 0) {
                rightValue = 0;
            }
            if (rightValue > 255) {
                rightValue = 255;
            }
            if (isSync == 0) {
                rightHash = NextCurveSeed(rightHash);
            }
            u32 start;
            u16 type = GetRandomByteCurveType(leftValue, types, start);
            *target = InterpolateByteCurve(t, static_cast<u8>(static_cast<u64>(static_cast<u32>(start))),
                                           static_cast<u8>(static_cast<u64>(static_cast<u32>(rightValue))), type);
        } else if (!(header->processFlags & CurveHeader::PROCESS_SYNC)) {
            leftHash = NextCurveSeed(leftHash);
            rightHash = NextCurveSeed(rightHash);
        }
        types++;
        target++;
    }
}

static inline float CalcFittingFloatTime(const CurveHeader* header, u8 flags, u32 tick, u32 life, u32& loop, u32&
                                         elapsed, u32& fitLoopCount, u32& fitPeriod, u32 frameCount) {
    fitPeriod = frameCount - 1;
    fitLoopCount = header->loopCount;
    fitLoopCount = static_cast<u32>(fitLoopCount);
    float scale = fitLoopCount * (static_cast<float>(static_cast<int>(fitPeriod)) / (life - 1));
    u32 fitLoop = tick * scale / static_cast<int>(fitPeriod);
    loop = fitLoop;
    elapsed = fitLoop;
    elapsed *= fitPeriod;
    float time = tick * scale - elapsed;
    if (!(flags & CurveHeader::PROCESS_TURN)) {
        return time;
    }
    if (fitLoop % 2 == 0) {
        return time;
    }
    return static_cast<float>(static_cast<int>(fitPeriod)) - time;
}

static inline float CalcFloatCurveTime(const CurveHeader* header, u32 tick, u32 life, u16& frame, u32& loop, u32&
                                       elapsed, u32& fitLoopCount, u32& fitPeriod, u32& frameCount) {
    frameCount = header->frameCount;
    loop = 0;
    float time;
    if (frameCount <= 1) {
        time = 0.0f;
        loop = tick;
        frame = 0;
    } else {
        u32 flags = header->processFlags;
        if (!(flags & CurveHeader::PROCESS_INFINITE_LOOP) && header->loopCount <= 1) {
            if (!(flags & CurveHeader::PROCESS_FIT)) {
                frame = tick;
                if (tick >= frameCount - 1) {
                    frame = frameCount - 1;
                }
                time = frame;
            } else {
                if (life == 1) {
                    time = static_cast<s32>(frameCount - 1);
                } else {
                    time = tick * (static_cast<float>(static_cast<s32>(frameCount - 1)) / (life - 1));
                    if (time > static_cast<float>(static_cast<s32>(frameCount - 1))) {
                        time = static_cast<float>(static_cast<s32>(frameCount - 1));
                    }
                }
                frame = time;
            }
        } else if (!(flags & CurveHeader::PROCESS_FIT)) {
            u32 period = frameCount - 1;
            loop = tick / period;
            if (!(flags & CurveHeader::PROCESS_TURN)) {
                if (!(flags & CurveHeader::PROCESS_INFINITE_LOOP) && loop >= header->loopCount) {
                    frame = period;
                    loop = static_cast<u8>(header->loopCount - 1);
                } else {
                    frame = tick - loop * period;
                }
            } else {
                if (!(flags & CurveHeader::PROCESS_INFINITE_LOOP) && loop >= header->loopCount) {
                    if (header->loopCount % 2 == 0) {
                        frame = 0;
                    } else {
                        frame = period;
                    }
                    loop = static_cast<u8>(header->loopCount - 1);
                } else if (loop % 2 == 0) {
                    frame = tick - loop * period;
                } else {
                    frame = period * (loop + 1) - tick;
                }
            }
            time = frame;
        } else if (tick >= life - 1) {
            if (!(flags & CurveHeader::PROCESS_TURN) || header->loopCount % 2 != 0) {
                frame = static_cast<u16>(frameCount - 1);
            } else {
                frame = 0;
            }
            time = frame;
            loop = static_cast<u8>(header->loopCount - 1);
        } else {
            time = CalcFittingFloatTime(header, flags, tick, life, loop, elapsed, fitLoopCount, fitPeriod, frameCount);
            frame = time;
        }
    }
    return time;
}

struct FloatCurveKeyMatch {
    BOOL value;
    operator BOOL() const { return value; }
};

// The last part of HashCurveSeed
static inline u32 HashCurveSeedIndex(u32 seeds, u16 index, u32 loop) {
    CurveRandomSeed hash;
    hash.word = (u32)loop * 0x7B929 + ((u32)index * 0x371097E7 + seeds) + 0x4BF53;
    hash.bytes[2] ^= hash.bytes[3];
    hash.bytes[1] ^= hash.bytes[2];
    hash.bytes[0] ^= hash.bytes[1];
    return hash.word;
}

static inline void FindFloatCurveKeys(u32* index, FloatCurveKeyMatch* isExact, u16* leftFrame, u16* rightFrame,
                                      s32 frame, float time, const u16* keys, u32 stride, s32& low, s32 high) {
    low = 0;
    s32 middle = (low + high) / 2;
    BOOL isAtFrame = FAbs((float)frame - time) < 1.1920929e-07f;
    u16 first = ReadCurveKeyFrame(keys, stride, low);
    *leftFrame = first;
    if (frame < first) {
        *index = low;
        isExact->value = true;
        return;
    }
    if (frame == first) {
        *index = low;
        if (low == high) {
            isExact->value = true;
            return;
        }
        isExact->value = isAtFrame;
        if (!isAtFrame) {
            *rightFrame = ReadCurveKeyFrame(keys, stride, low + 1);
        }
        return;
    }

    u16 last = ReadCurveKeyFrame(keys, stride, high);
    *rightFrame = last;
    if (last <= frame) {
        *index = high;
        isExact->value = true;
        return;
    }

    s32 current = ReadCurveKeyFrame(keys, stride, middle);
    while (low < middle) {
        if (frame == current) {
            *index = middle;
            isExact->value = isAtFrame;
            if (isAtFrame) {
                return;
            }
            *leftFrame = current;
            *rightFrame = ReadCurveKeyFrame(keys, stride, *index + 1);
            return;
        } else if (current < frame) {
            low = middle;
            *leftFrame = current;
        } else {
            high = middle;
            *rightFrame = current;
        }
        middle = (low + high) / 2;
        current = ReadCurveKeyFrame(keys, stride, middle);
    }
    *index = low;
    isExact->value = false;
}

// A number in a class, which changes the registers that the compiler chooses
struct FloatCurveValue {
    float value;

    FloatCurveValue(float value) : value(value) {}
    operator float() const { return value; }
};

static inline float InterpolateFloatCurve(float t, float start, float end, u8 type) {
    if (start == end) {
        return start;
    }
    switch (type & CURVE_INTERPOLATION_MASK) {
    case CURVE_LINEAR:
        return start + t * (end - start);
    case CURVE_SMOOTH:
        if (type == CURVE_SMOOTH) {
            FloatCurveValue weight = 3.0f - 2.0f * t;
            return start + t * (t * (weight.value * (end - start)));
        } else {
            float startSlope = ((type >> 3) & 1) == 0 ? 0.0f : 1.5f;
            float endSlope = ((type >> 2) & 1) == 0 ? 0.0f : 1.5f;
            FloatCurveValue change = t * (end - start);
            FloatCurveValue cubic = t * (t * (startSlope + endSlope - 2.0f));
            FloatCurveValue square = t * (3.0f + (-2.0f * startSlope - endSlope));
            return start + change * (startSlope + (cubic + square));
        }
    case CURVE_STEP:
        return start;
    default:
        return 0.0f;
    }
}

static inline const float* GetFloatCurveValues(const float* values, u8 flags, BOOL& isRandom) {
    isRandom = flags != 0;
    return values;
}

void AnimCurveExecuteF32(u8* curve, float* target, u32 currentTick, u16 seed, u32 life) {
    u32 elapsed;
    u32 fitLoopCount;
    u32 fitPeriod;
    u32 frameCount;
    u8 components;
    const CurveHeader* header;
    const u8* keys;
    const u8* ranges;
    const u8* randomTable;
    u32 tick;
    const u8* names;
    float time;
    s32 low;
    u32 rangeSize;
    u32 stride;
    const u8* keyData;
    u32 index;
    u32 leftLoop;
    u32 rightLoop;
    u8 lastBit;
    u32 count;
    u16 leftFrame;
    u16 rightFrame;
    u16 frame;
    FloatCurveKeyMatch isExact;
    tick = reinterpret_cast<u32>(reinterpret_cast<void*>(currentTick));
    if (curve[0] == CURVE_MAGIC_BAKED) {
        AnimCurveExecuteBakedF32(curve, target, tick, life);
        return;
    }

    components = curve[3];
    SplitCurve(curve, &header, &keys, &ranges, &randomTable, &names);
    time = CalcFloatCurveTime(header, tick, life, frame, leftLoop, elapsed, fitLoopCount, fitPeriod, frameCount);
    rightLoop = leftLoop;
    lastBit = sLastComponents[components];
    count = sComponentCounts[components];
    if (count == 0) {
        return;
    }
    stride = count * 4 + 0xC;
    rangeSize = count * 8;

    keyData = keys + 4;
    FindFloatCurveKeys(&index, &isExact, &leftFrame, &rightFrame, frame, time, (const u16*)keyData, stride, low,
                       ((const CurveTable*)keys)->count - 1);
    if (isExact) {
        const CurveKey* key = (const CurveKey*)(keyData + index * stride);
        const float* values = key->data.values;
        if (key->flags == 0) {
            for (u16 bit = 1; bit <= lastBit; bit = (u16)(bit << 1)) {
                if ((components & bit) != 0) {
                    *target = *values++;
                }
                target++;
            }
            return;
        }

        u16 randomIndex = *(const u16*)values;
        u32 hash = HashCurveSeed(seed, header->randomSeed, randomIndex, leftLoop);
        const RandomRangeF32* range;
        if ((key->flags & CurveKey::RANDOM_TABLE) == 0) {
            const void* address;
            address = ranges + randomIndex * rangeSize;
            address = static_cast<const void*>(address);
            range = reinterpret_cast<const RandomRangeF32*>(static_cast<const u8*>(address) + 4);
        } else {
            const void* address;
            address = randomTable + rangeSize * ((hash >> 16) % *(const u16*)randomTable);
            address = static_cast<const void*>(address);
            range = reinterpret_cast<const RandomRangeF32*>(static_cast<const u8*>(address) + 4);
            hash = NextCurveSeed(hash);
        }
        for (u16 bit = 1; bit <= lastBit; bit = (u16)(bit << 1)) {
            if ((components & bit) != 0) {
                float scale;
                float base = range->base;
                scale = range->size;
                range++;
                *target = base + scale * (float)(hash >> 16);
                if (!(header->processFlags & CurveHeader::PROCESS_SYNC)) {
                    hash = NextCurveSeed(hash);
                }
            }
            target++;
        }
        return;
    }

    AdvanceCurveLoops(header, (const CurveTable*)keys, index, &leftLoop, &rightLoop);
    u8 leftFlags;
    u8 rightFlags;
    FloatCurveValue t((time - (float)leftFrame) / (float)(rightFrame - leftFrame));
    const CurveKey* leftKey = (const CurveKey*)(keyData + index * stride);
    const float* leftValues = leftKey->data.values;
    const CurveKey* rightKey = (const CurveKey*)(keyData + (index + 1) * stride);
    const float* rightValues = rightKey->data.values;
    const u8* types = leftKey->interpolations;
    leftFlags = leftKey->flags;
    rightFlags = KEY_FLAGS(rightValues);
    BOOL isLeftRandom = leftFlags != 0;
    BOOL isRightRandom;
    rightValues = GetFloatCurveValues(rightValues, rightFlags, isRightRandom);

    if (!isLeftRandom && !isRightRandom) {
        for (u16 bit = 1; bit <= lastBit; bit = (u16)(bit << 1)) {
            if ((components & bit) != 0) {
                *target = InterpolateFloatCurve(t, *leftValues, *rightValues, *types);
                leftValues++;
                rightValues++;
            }
            types++;
            target++;
        }
        return;
    }

    if (isLeftRandom && !isRightRandom) {
        u16 randomIndex = *(const u16*)leftValues;
        u32 hash = HashCurveSeed(seed, header->randomSeed, randomIndex, leftLoop);
        u16 type;
        const RandomRangeF32* range;
        if ((leftFlags & CurveKey::RANDOM_TABLE) == 0) {
            const void* address;
            address = ranges + randomIndex * rangeSize;
            address = static_cast<const void*>(address);
            range = reinterpret_cast<const RandomRangeF32*>(static_cast<const u8*>(address) + 4);
        } else {
            const void* address;
            address = randomTable + rangeSize * ((hash >> 16) % *(const u16*)randomTable);
            address = static_cast<const void*>(address);
            range = reinterpret_cast<const RandomRangeF32*>(static_cast<const u8*>(address) + 4);
            hash = NextCurveSeed(hash);
        }
        for (u16 bit = 1; bit <= lastBit; bit = (u16)(bit << 1)) {
            if ((components & bit) != 0) {
                float scale;
                float base = range->base;
                scale = range->size;
                range++;
                float value = base + scale * (float)(hash >> 16);
                if (!(header->processFlags & CurveHeader::PROCESS_SYNC)) {
                    hash = NextCurveSeed(hash);
                }
                type = *types;
                type = static_cast<u16>(type);
                *target = InterpolateFloatCurve(t, value, *rightValues, type);
                rightValues++;
            }
            types++;
            target++;
        }
        return;
    }

    if (!isLeftRandom && isRightRandom) {
        u16 randomIndex = *(const u16*)rightValues;
        u32 hash = HashCurveSeed(seed, header->randomSeed, randomIndex, rightLoop);
        const RandomRangeF32* range;
        if ((rightFlags & CurveKey::RANDOM_TABLE) == 0) {
            const void* address;
            address = ranges + randomIndex * rangeSize;
            address = static_cast<const void*>(address);
            range = reinterpret_cast<const RandomRangeF32*>(static_cast<const u8*>(address) + 4);
        } else {
            const void* address;
            address = randomTable + rangeSize * ((hash >> 16) % *(const u16*)randomTable);
            address = static_cast<const void*>(address);
            range = reinterpret_cast<const RandomRangeF32*>(static_cast<const u8*>(address) + 4);
            hash = NextCurveSeed(hash);
        }
        for (u16 bit = 1; bit <= lastBit; bit = (u16)(bit << 1)) {
            if ((components & bit) != 0) {
                float scale;
                float base = range->base;
                scale = range->size;
                range++;
                float value = base + scale * (float)(hash >> 16);
                if (!(header->processFlags & CurveHeader::PROCESS_SYNC)) {
                    hash = NextCurveSeed(hash);
                }
                *target = InterpolateFloatCurve(t, *leftValues, value, *types);
                leftValues++;
            }
            types++;
            target++;
        }
        return;
    }

    u32 seeds;
    u16 leftIndex;
    u32 leftHash;
    u32 rightIndex;
    u32 rightHash;
    const RandomRangeF32* rightRange;
    const RandomRangeF32* leftRange;
    seeds = (u32)seed * 0x3F81F635 + (u32)header->randomSeed * 0x30A74193;
    leftIndex = *(const u16*)leftValues;
    leftHash = HashCurveSeedIndex(seeds, leftIndex, leftLoop);
    if ((leftFlags & CurveKey::RANDOM_TABLE) == 0) {
        const void* address;
        address = ranges + leftIndex * rangeSize;
        address = static_cast<const void*>(address);
        leftRange = reinterpret_cast<const RandomRangeF32*>(static_cast<const u8*>(address) + 4);
    } else {
        const void* address;
        address = randomTable + rangeSize * ((leftHash >> 16) % *(const u16*)randomTable);
        address = static_cast<const void*>(address);
        leftRange = reinterpret_cast<const RandomRangeF32*>(static_cast<const u8*>(address) + 4);
        leftHash = NextCurveSeed(leftHash);
    }
    rightIndex = *(const u16*)rightValues;
    rightHash = HashCurveSeedIndex(seeds, rightIndex, rightLoop);
    if ((rightFlags & CurveKey::RANDOM_TABLE) == 0) {
        const void* address;
        address = ranges + rightIndex * rangeSize;
        address = static_cast<const void*>(address);
        rightRange = reinterpret_cast<const RandomRangeF32*>(static_cast<const u8*>(address) + 4);
    } else {
        const void* address;
        address = randomTable + rangeSize * ((rightHash >> 16) % *(const u16*)randomTable);
        address = static_cast<const void*>(address);
        rightRange = reinterpret_cast<const RandomRangeF32*>(static_cast<const u8*>(address) + 4);
        rightHash = NextCurveSeed(rightHash);
    }

    for (u16 bit = 1; bit <= lastBit; bit = (u16)(bit << 1)) {
        if ((components & bit) != 0) {
            float scaleLeft;
            float baseLeft = leftRange->base;
            scaleLeft = leftRange->size;
            leftRange++;
            float scaleRight;
            float baseRight;
            float rightValue;
            float leftValue = baseLeft + scaleLeft * (float)(leftHash >> 16);
            if (!(header->processFlags & CurveHeader::PROCESS_SYNC)) {
                leftHash = NextCurveSeed(leftHash);
            }
            baseRight = rightRange->base;
            scaleRight = rightRange->size;
            rightRange++;
            rightValue = baseRight + scaleRight * (float)(rightHash >> 16);
            if (!(header->processFlags & CurveHeader::PROCESS_SYNC)) {
                rightHash = NextCurveSeed(rightHash);
            }
            *target = InterpolateFloatCurve(t, leftValue, rightValue, *types);
        }
        types++;
        target++;
    }
}

static inline float CalcRotationFittingTime(const CurveHeader* header, u8 flags, u32 tick, u32 life, u32& loop, u32&
                                            fitPeriod, u32& elapsed, u32& fitLoopCount) {
    fitPeriod = header->frameCount - 1;
    fitLoopCount = header->loopCount;
    fitLoopCount = static_cast<u32>(fitLoopCount);
    float scale = fitLoopCount * (static_cast<float>(static_cast<int>(fitPeriod)) / (life - 1));
    u32 fitLoop = tick * scale / static_cast<int>(fitPeriod);
    loop = fitLoop;
    elapsed = fitLoop;
    elapsed *= fitPeriod;
    float time = tick * scale - elapsed;
    if (!(flags & CurveHeader::PROCESS_TURN)) {
        return time;
    }
    if (fitLoop % 2 == 0) {
        return time;
    }
    return static_cast<float>(static_cast<int>(fitPeriod)) - time;
}

static inline float CalcRotationCurveTime(const CurveHeader* header, u32 tick, u32 life, u16& frame, u32& loop, u32&
                                          fitPeriod, u32& elapsed, u32& fitLoopCount) {
    u16 frameCount = header->frameCount;
    loop = 0;
    float time;
    if (frameCount <= 1) {
        time = 0.0f;
        loop = tick;
        frame = 0;
    } else {
        u8 flags = header->processFlags;
        if (!(flags & CurveHeader::PROCESS_INFINITE_LOOP) && header->loopCount <= 1) {
            if (!(flags & CurveHeader::PROCESS_FIT)) {
                frame = tick;
                if (tick >= frameCount - 1) {
                    frame = frameCount - 1;
                }
                time = frame;
            } else {
                if (life == 1) {
                    time = frameCount - 1;
                } else {
                    time = tick * (static_cast<float>(frameCount - 1) / (life - 1));
                    if (time > static_cast<float>(frameCount - 1)) {
                        time = static_cast<float>(frameCount - 1);
                    }
                }
                frame = time;
            }
        } else if (!(flags & CurveHeader::PROCESS_FIT)) {
            u32 period = frameCount - 1;
            loop = tick / period;
            if (!(flags & CurveHeader::PROCESS_TURN)) {
                if (!(flags & CurveHeader::PROCESS_INFINITE_LOOP) && loop >= header->loopCount) {
                    frame = period;
                    loop = static_cast<u8>(header->loopCount - 1);
                } else {
                    frame = tick - loop * period;
                }
            } else {
                if (!(flags & CurveHeader::PROCESS_INFINITE_LOOP) && loop >= header->loopCount) {
                    if (header->loopCount % 2 == 0) {
                        frame = 0;
                    } else {
                        frame = period;
                    }
                    loop = static_cast<u8>(header->loopCount - 1);
                } else if (loop % 2 == 0) {
                    frame = tick - loop * period;
                } else {
                    frame = period * (loop + 1) - tick;
                }
            }
            time = frame;
        } else if (tick >= life - 1) {
            if (!(flags & CurveHeader::PROCESS_TURN) || header->loopCount % 2 != 0) {
                frame = static_cast<u16>(frameCount - 1);
            } else {
                frame = 0;
            }
            time = frame;
            loop = static_cast<u8>(header->loopCount - 1);
        } else {
            time = CalcRotationFittingTime(header, flags, tick, life, loop, fitPeriod, elapsed, fitLoopCount);
            frame = time;
        }
    }
    return time;
}

// A number in a class, which changes the registers that the compiler chooses
struct RotationCurveValue {
    float value;

    RotationCurveValue(float value) : value(value) {}
    RotationCurveValue(const RotationCurveValue& other) : value(other.value) {}
    operator float() const { return value; }
};

static inline RotationCurveValue CalcRotationBlendTime(float time, u16 left, u16 right) {
    return RotationCurveValue((time - (float)left) / (float)(right - left));
}

static inline float InterpolateRotationCurve(float t, float start, float end, u8 type) {
    if (start == end) {
        return start;
    }
    switch (type & CURVE_INTERPOLATION_MASK) {
    case CURVE_LINEAR:
        return start + t * (end - start);
    case CURVE_SMOOTH:
        if (type == CURVE_SMOOTH) {
            RotationCurveValue weight = 3.0f - 2.0f * t;
            return start + t * (t * (weight.value * (end - start)));
        } else {
            float startSlope = ((type >> 3) & 1) == 0 ? 0.0f : 1.5f;
            float endSlope = ((type >> 2) & 1) == 0 ? 0.0f : 1.5f;
            RotationCurveValue change = t * (end - start);
            RotationCurveValue cubic = t * (t * (startSlope + endSlope - 2.0f));
            RotationCurveValue square = t * (3.0f + (-2.0f * startSlope - endSlope));
            return start + change * (startSlope + (cubic + square));
        }
    case CURVE_STEP:
        return start;
    default:
        return 0.0f;
    }
}

void AnimCurveExecuteRotate(u8* curveData, float* target, u32 currentTick, u16 seed, u32 life) {
    u8* curve = reinterpret_cast<u8*>(reinterpret_cast<u32>(curveData));
    u32 elapsed;
    u32 fitLoopCount;
    u32 fitPeriod;
    u8 components;
    const u8* keys;
    const u8* ranges;
    const u8* randomTable;
    u32 rangeSize;
    u32 stride;
    const u8* keyData;
    u32 leftLoop;
    u32 rightLoop;
    u8 lastBit;
    u32 valuesSize;
    u32 index;
    u16 leftFrame;
    u16 rightFrame;
    u32 tick = currentTick;
    components = curve[3];
    const CurveHeader* header;
    const u8* names;
    float time;
    u16 frame;
    BOOL isExact;
    SplitCurve(curve, &header, &keys, &ranges, &randomTable, &names);
    time = CalcRotationCurveTime(header, tick, life, frame, leftLoop, fitPeriod, elapsed, fitLoopCount);
    rightLoop = leftLoop;
    lastBit = sLastComponents[components];
    u32 count = sComponentCounts[components];
    if (count == 0) {
        return;
    }
    stride = count * 4 + 0xC;
    valuesSize = count * 8;
    rangeSize = valuesSize + 4; // In the end, if the rotation can go in the two directions

    keyData = keys + 4;
    FindCurveKeys(&index, &isExact, &leftFrame, &rightFrame, frame, time, (const u16*)keyData, stride, 0,
                  ((const CurveTable*)keys)->count - 1);
    if (isExact) {
        const CurveKey* key = (const CurveKey*)(keyData + index * stride);
        const float* values = key->data.values;
        if (KEY_FLAGS(values) == 0) {
            for (u16 bit = 1; bit <= lastBit; bit = (u16)(bit << 1)) {
                if ((components & bit) != 0) {
                    *target = *values++;
                }
                target++;
            }
            return;
        }

        u16 randomIndex = *(const u16*)values;
        u32 hash = HashCurveSeedInOrder(seed, header->randomSeed, randomIndex, leftLoop);
        const RandomRangeF32* range;
        if ((KEY_FLAGS(values) & CurveKey::RANDOM_TABLE) == 0) {
            const u8* address = ranges + randomIndex * rangeSize;
            address = static_cast<const u8*>(address);
            range = reinterpret_cast<const RandomRangeF32*>(address + 4);
        } else {
            const u8* address = randomTable + rangeSize * ((hash >> 16) % *(const u16*)randomTable);
            address = static_cast<const u8*>(address);
            range = reinterpret_cast<const RandomRangeF32*>(address + 4);
            hash = NextCurveSeed(hash);
        }
        BOOL isNegative = false;
        if (*reinterpret_cast<const u8*>(reinterpret_cast<u32>(range) + valuesSize) != 0) {
            if ((hash & 0x10000) == 0) {
                isNegative = true;
            }
            hash = NextCurveSeed(hash);
        }
        for (u16 bit = 1; bit <= lastBit; bit = (u16)(bit << 1)) {
            if ((components & bit) != 0) {
                float scale;
                float base = range->base;
                scale = range->size;
                range++;
                float value = base + scale * (float)(hash >> 16);
                if (isNegative) {
                    value = -value;
                }
                *target = value;
            }
            target++;
            if (!(header->processFlags & CurveHeader::PROCESS_SYNC)) {
                hash = NextCurveSeed(hash);
            }
        }
        return;
    }

    AdvanceCurveLoops(header, (const CurveTable*)keys, index, &leftLoop, &rightLoop);
    u8 leftFlags;
    u8 rightFlags;
    RotationCurveValue t = CalcRotationBlendTime(time, leftFrame, rightFrame);
    const CurveKey* leftKey = (const CurveKey*)(keyData + index * stride);
    const float* leftValues = leftKey->data.values;
    const CurveKey* rightKey = (const CurveKey*)(keyData + (index + 1) * stride);
    const float* rightValues = rightKey->data.values;
    const u8* types = leftKey->interpolations;
    leftFlags = leftKey->flags;
    rightFlags = KEY_FLAGS(rightValues);
    bool isLeftRandom = leftFlags != 0;
    BOOL isRightRandom = rightFlags != 0;

    if (!isLeftRandom && !isRightRandom) {
        for (u16 bit = 1; bit <= lastBit; bit = (u16)(bit << 1)) {
            if ((components & bit) != 0) {
                *target = InterpolateRotationCurve(t.value, *leftValues, *rightValues, *types);
                leftValues++;
                rightValues++;
            }
            types++;
            target++;
        }
        return;
    }

    if (isLeftRandom && !isRightRandom) {
        u16 leftIndex = *(const u16*)leftValues;
        u32 leftHash = HashCurveSeedInOrder(seed, header->randomSeed, leftIndex, leftLoop);
        const RandomRangeF32* leftRange;
        if ((leftFlags & CurveKey::RANDOM_TABLE) == 0) {
            const u8* address = ranges + leftIndex * rangeSize;
            address = static_cast<const u8*>(address);
            leftRange = reinterpret_cast<const RandomRangeF32*>(address + 4);
        } else {
            const u8* address = randomTable + rangeSize * ((leftHash >> 16) % *(const u16*)randomTable);
            address = static_cast<const u8*>(address);
            leftRange = reinterpret_cast<const RandomRangeF32*>(address + 4);
            leftHash = NextCurveSeed(leftHash);
        }
        BOOL isLeftNegative = false;
        if (*reinterpret_cast<const u8*>(reinterpret_cast<u32>(leftRange) + valuesSize) != 0) {
            if ((leftHash & 0x10000) == 0) {
                isLeftNegative = true;
            }
            leftHash = NextCurveSeed(leftHash);
        }
        for (u16 bit = 1; bit <= lastBit; bit = (u16)(bit << 1)) {
            if ((components & bit) != 0) {
                float scaleLeft;
                float baseLeft = leftRange->base;
                scaleLeft = leftRange->size;
                leftRange++;
                float leftValue = baseLeft + scaleLeft * (float)(leftHash >> 16);
                if (isLeftNegative) {
                    leftValue = -leftValue;
                }
                *target = InterpolateRotationCurve(t.value, leftValue, *rightValues, *types);
                rightValues++;
            }
            types++;
            target++;
            if (!(header->processFlags & CurveHeader::PROCESS_SYNC)) {
                leftHash = NextCurveSeed(leftHash);
            }
        }
        return;
    }

    if (!isLeftRandom && isRightRandom) {
        u16 rightIndex = *(const u16*)rightValues;
        u32 rightHash = HashCurveSeedInOrder(seed, header->randomSeed, rightIndex, rightLoop);
        const RandomRangeF32* rightRange;
        if ((rightFlags & CurveKey::RANDOM_TABLE) == 0) {
            const u8* address = ranges + rightIndex * rangeSize;
            address = static_cast<const u8*>(address);
            rightRange = reinterpret_cast<const RandomRangeF32*>(address + 4);
        } else {
            const u8* address = randomTable + rangeSize * ((rightHash >> 16) % *(const u16*)randomTable);
            address = static_cast<const u8*>(address);
            rightRange = reinterpret_cast<const RandomRangeF32*>(address + 4);
            rightHash = NextCurveSeed(rightHash);
        }
        BOOL isRightNegative = false;
        if (*reinterpret_cast<const u8*>(reinterpret_cast<u32>(rightRange) + valuesSize) != 0) {
            if ((rightHash & 0x10000) == 0) {
                isRightNegative = true;
            }
            rightHash = NextCurveSeed(rightHash);
        }
        for (u16 bit = 1; bit <= lastBit; bit = (u16)(bit << 1)) {
            if ((components & bit) != 0) {
                float scaleRight;
                float baseRight = rightRange->base;
                scaleRight = rightRange->size;
                rightRange++;
                float rightValue = baseRight + scaleRight * (float)(rightHash >> 16);
                if (isRightNegative) {
                    rightValue = -rightValue;
                }
                *target = InterpolateRotationCurve(t.value, *leftValues, rightValue, *types);
                leftValues++;
            }
            types++;
            target++;
            if (!(header->processFlags & CurveHeader::PROCESS_SYNC)) {
                rightHash = NextCurveSeed(rightHash);
            }
        }
        return;
    }

    u16 leftIndex = *(const u16*)leftValues;
    u32 leftHash = HashCurveSeedInOrder(seed, header->randomSeed, leftIndex, leftLoop);
    const RandomRangeF32* leftRange;
    if ((leftFlags & CurveKey::RANDOM_TABLE) == 0) {
        const u8* address = ranges + leftIndex * rangeSize;
        address = static_cast<const u8*>(address);
        leftRange = reinterpret_cast<const RandomRangeF32*>(address + 4);
    } else {
        const u8* address = randomTable + rangeSize * ((leftHash >> 16) % *(const u16*)randomTable);
        address = static_cast<const u8*>(address);
        leftRange = reinterpret_cast<const RandomRangeF32*>(address + 4);
        leftHash = NextCurveSeed(leftHash);
    }
    u16 rightIndex = *(const u16*)rightValues;
    u32 rightHash = HashCurveSeedInOrder(seed, header->randomSeed, rightIndex, rightLoop);
    const RandomRangeF32* rightRange;
    if ((rightFlags & CurveKey::RANDOM_TABLE) == 0) {
        const u8* address = ranges + rightIndex * rangeSize;
        address = static_cast<const u8*>(address);
        rightRange = reinterpret_cast<const RandomRangeF32*>(address + 4);
    } else {
        const u8* address = randomTable + rangeSize * ((rightHash >> 16) % *(const u16*)randomTable);
        address = static_cast<const u8*>(address);
        rightRange = reinterpret_cast<const RandomRangeF32*>(address + 4);
        rightHash = NextCurveSeed(rightHash);
    }
    BOOL isLeftNegative = false;
    if (*reinterpret_cast<const u8*>(reinterpret_cast<u32>(leftRange) + valuesSize) != 0) {
        if ((leftHash & 0x10000) == 0) {
            isLeftNegative = true;
        }
        leftHash = NextCurveSeed(leftHash);
    }
    BOOL isRightNegative = false;
    if (*reinterpret_cast<const u8*>(reinterpret_cast<u32>(rightRange) + valuesSize) != 0) {
        if ((rightHash & 0x10000) == 0) {
            isRightNegative = true;
        }
        rightHash = NextCurveSeed(rightHash);
    }

    for (u16 bit = 1; bit <= lastBit; bit = (u16)(bit << 1)) {
        if ((components & bit) != 0) {
            float scaleLeft;
            float baseLeft;
            float scaleRight;
            float baseRight;
            float rightValue;
            float leftValue;
            baseLeft = leftRange->base;
            scaleLeft = leftRange->size;
            leftRange++;
            leftValue = baseLeft + scaleLeft * (float)(leftHash >> 16);
            if (isLeftNegative) {
                leftValue = -leftValue;
            }
            baseRight = rightRange->base;
            scaleRight = rightRange->size;
            rightRange++;
            rightValue = baseRight + scaleRight * (float)(rightHash >> 16);
            if (isRightNegative) {
                rightValue = -rightValue;
            }
            *target = InterpolateRotationCurve(t.value, leftValue, rightValue, *types);
        }
        types++;
        target++;
        if (!(header->processFlags & CurveHeader::PROCESS_SYNC)) {
            leftHash = NextCurveSeed(leftHash);
            rightHash = NextCurveSeed(rightHash);
        }
    }
}

void AnimCurveExecuteTexture(u8* curveData, Particle* particle, u32 tick, u16 seed, u32 life) {
    u8* curve = reinterpret_cast<u8*>(reinterpret_cast<u32>(curveData));
    u32 loop;
    s32 index;
    TextureKey value;
    u16 frame;
    u32 layer;
    TextureData** texture;
    const CurveHeader* header = reinterpret_cast<const CurveHeader*>(curve);
    const u8* keys = curve + sizeof(CurveHeader);
    const u8* ranges = keys + header->keyTableSize;
    const u8* randomTable = ranges + header->rangeTableSize;
    const u8* names = randomTable + header->randomTableSize;
    do {
        u32 flags = header->processFlags;
        u32 fitPeriod;
        u32 isInfinite = flags & CurveHeader::PROCESS_INFINITE_LOOP;
        loop = 0;
        if (!isInfinite && header->loopCount <= 1) {
            if (!(flags & CurveHeader::PROCESS_FIT)) {
                if (tick >= header->frameCount) {
                    frame = header->frameCount;
                    break;
                }
                frame = tick;
                break;
            }
            frame = header->frameCount * tick / life;
            break;
        }
        if (!(flags & CurveHeader::PROCESS_FIT)) {
            u32 frameCount = header->frameCount;
            if (frameCount <= 1 || !(flags & CurveHeader::PROCESS_TURN)) {
                loop = tick / frameCount;
                if (!isInfinite && loop >= header->loopCount) {
                    loop = static_cast<u8>(header->loopCount - 1);
                    frame = frameCount;
                    break;
                }
                frame = tick - loop * frameCount;
                break;
            }
            u32 period = frameCount - 1;
            loop = tick / period;
            if (!isInfinite && loop >= header->loopCount) {
                u16 lastFrame;
                if (header->loopCount % 2 == 0) {
                    lastFrame = 0;
                } else {
                    lastFrame = static_cast<u16>(period);
                }
                loop = static_cast<u8>(header->loopCount - 1);
                frame = lastFrame;
                break;
            }
            if (loop % 2 == 0) {
                frame = tick - loop * period;
                break;
            }
            frame = period * (loop + 1) - tick;
            break;
        }
        if (tick >= life) {
            u16 lastFrame;
            if (!(flags & CurveHeader::PROCESS_TURN) || header->loopCount % 2 != 0) {
                lastFrame = header->frameCount;
            } else {
                lastFrame = 0;
            }
            loop = static_cast<u8>(header->loopCount - 1);
            frame = lastFrame;
            break;
        }
        u32 frameCount = header->frameCount;
        if (frameCount <= 1 || !(flags & CurveHeader::PROCESS_TURN)) {
            float scale = header->loopCount * (static_cast<float>(frameCount) / static_cast<float>(life));
            loop = tick * scale / frameCount;
            frame = tick * scale - loop * frameCount;
            break;
        }
        u8 loopCount;
        fitPeriod = frameCount - 1;
        loopCount = header->loopCount;
        float scale = (1.0f + static_cast<float>(static_cast<int>(fitPeriod)) * loopCount) / life;
        u32 position = tick * scale;
        loop = position / fitPeriod;
        if (loop >= loopCount) {
            u16 lastFrame;
            if (loopCount % 2 == 0) {
                lastFrame = 0;
            } else {
                lastFrame = static_cast<u16>(fitPeriod);
            }
            loop = static_cast<u8>(loopCount - 1);
            frame = lastFrame;
            break;
        }
        if (loop % 2 == 0) {
            frame = position - loop * fitPeriod;
            break;
        }
        frame = fitPeriod * (loop + 1) - position;
        break;
    } while (false);

    switch (header->target) {
    case 'h':
        texture = &particle->parameter.textures[0];
        layer = 0;
        break;
    case 'l':
        texture = &particle->parameter.textures[1];
        layer = 1;
        break;
    case 'p':
        texture = &particle->parameter.textures[2];
        layer = 2;
        break;
    default:
        return;
    }

    const TextureCurveKey* entries = ((const TextureCurveKeys*)keys)->entries;
    FindCurveKeyIndex(&index, frame, &entries->frame, sizeof(TextureCurveKey), 0,
                      ((const TextureCurveKeys*)keys)->count - 1, false);
    const TextureCurveKey* entry = &entries[index];
    if (entry->flags == 0) {
        CopyTextureKey(&value, &entry->data.key);
    } else {
        u16 randomIndex = entry->data.randomIndex;
        u32 hash = HashCurveSeed(seed, header->randomSeed, randomIndex, loop);
        if ((entry->flags & CurveKey::RANDOM_TABLE) == 0) {
            const TextureRandomEntry* random = &((const TextureRandomEntries*)ranges)->entries[randomIndex];
            CopyTextureKey(&value, &random->key);
            switch (random->mode) {
            case TextureRandomEntry::REVERSE_S:
                value.reverse = (value.reverse & 2) | ((hash >> 16) & 1);
                break;
            case TextureRandomEntry::REVERSE_T:
                value.reverse = (value.reverse & 1) | ((hash >> 16) & 2);
                break;
            case TextureRandomEntry::REVERSE_ST:
                value.reverse = (hash >> 16) & 3;
                break;
            }
        } else {
            const TextureRandomTable* table = (const TextureRandomTable*)randomTable;
            CopyTextureKey(&value, &table->keys[(hash >> 16) % table->count]);
        }
    }

    *texture = reinterpret_cast<TextureData*>(((const CurveNameTable*)names)->pointers[value.nameIndex]);
    particle->parameter.textureWrap &= (u16) ~(0xF << (layer * 4));
    particle->parameter.textureWrap |= (u16)((value.wrap & 0xF) << (layer * 4));
    particle->parameter.textureReverse &= (u8) ~(3 << (layer * 2));
    particle->parameter.textureReverse |= (u8)((value.reverse & 3) << (layer * 2));
}

void CreateCurveChild(const ChildCurveKey* key, u16 seed, const CurveHeader* header, const CurveNameTable* names,
                      const ChildRandomTable* random, Particle* particle, u32 loop) {
    const ChildSetting* setting;
    if (key->flags == 0) {
        setting = &key->data.setting;
    } else {
        u32 hash = HashCurveSeed(seed, header->randomSeed, key->data.randomIndex, loop);
        if (key->flags & CurveKey::RANDOM_TABLE) {
            if (random->count == 0) {
                return;
            }
            setting = &random->entries[(hash >> 16) % random->count];
        }
    }

    EmitterResource* resource = reinterpret_cast<EmitterResource*>(names->pointers[setting->nameIndex]);
    if (resource == NULL) {
        return;
    }
    if (setting->inherit.type == 0) {
        particle->manager->emitter->effect->system->creationQueue.AddParticleCreation(
            &setting->inherit, particle, resource, particle->remainingCalcs, NULL, NULL);
    } else {
        particle->manager->emitter->effect->system->creationQueue.AddEmitterCreation(
            &setting->inherit, particle, resource, particle->remainingCalcs, NULL, NULL);
    }
}

static inline void CalcChildFrame(const CurveHeader* header, u32 tick, u32 life, u32& loop, bool& isLast, u16& frame) {
    u32 flags = header->processFlags;
    loop = 0;
    isLast = false;
    if (!(flags & CurveHeader::PROCESS_INFINITE_LOOP) && header->loopCount <= 1) {
        if (!(flags & CurveHeader::PROCESS_FIT)) {
            if (tick >= header->frameCount) {
                frame = header->frameCount;
                return;
            }
            frame = tick;
            return;
        }
        frame = header->frameCount * tick / life;
        return;
    }

    if (!(flags & CurveHeader::PROCESS_FIT)) {
        u32 frameCount = header->frameCount;
        if (frameCount <= 1 || !(flags & CurveHeader::PROCESS_TURN)) {
            loop = tick / frameCount;
            if (!(flags & CurveHeader::PROCESS_INFINITE_LOOP) && loop >= header->loopCount) {
                loop = static_cast<u8>(header->loopCount - 1);
                frame = frameCount;
                return;
            }
            frame = tick - loop * frameCount;
            return;
        }
        u8 loopCount;
        u32 period = frameCount - 1;
        loop = tick / period;
        if (!(flags & CurveHeader::PROCESS_INFINITE_LOOP) && loop >= (loopCount = header->loopCount)) {
            u16 lastFrame;
            if (loopCount % 2 == 0) {
                if (loop == loopCount && tick - loop * period == 0) {
                    isLast = true;
                }
                lastFrame = 0;
            } else {
                lastFrame = static_cast<u16>(period);
            }
            loop = static_cast<u8>(loopCount - 1);
            frame = lastFrame;
            return;
        }
        if (loop % 2 == 0) {
            frame = tick - loop * period;
            return;
        }
        frame = (period * (loop + 1) - 1) - (tick - 1);
        return;
    }

    if (tick >= life) {
        u16 lastFrame;
        if (!(flags & CurveHeader::PROCESS_TURN) || header->loopCount % 2 != 0) {
            lastFrame = header->frameCount;
        } else {
            lastFrame = 0;
        }
        loop = static_cast<u8>(header->loopCount - 1);
        frame = lastFrame;
        return;
    }

    u32 frameCount = header->frameCount;
    if (frameCount <= 1 || !(flags & CurveHeader::PROCESS_TURN)) {
        float scale = header->loopCount * (static_cast<float>(frameCount) / static_cast<float>(life));
        loop = tick * scale / frameCount;
        frame = tick * scale - loop * frameCount;
        return;
    }
    u8 loopCount;
    u32 period = frameCount - 1;
    loopCount = header->loopCount;
    float scale = (1.0f + static_cast<float>(static_cast<int>(period)) * loopCount) / life;
    u32 position = tick * scale;
    loop = position / period;
    if (loop >= loopCount) {
        u16 lastFrame;
        if (loopCount % 2 == 0) {
            if (tick == life - 1) {
                isLast = true;
            }
            lastFrame = 0;
        } else {
            lastFrame = static_cast<u16>(period);
        }
        loop = static_cast<u8>(loopCount - 1);
        frame = lastFrame;
        return;
    }
    if (loop % 2 == 0) {
        frame = position - loop * period;
        return;
    }
    frame = period * (loop + 1) - position;
    return;
}

static inline void FindChildCurveKeyIndex(s32* index, s32 frame, const u16* keys, u32 stride, s32& low, s32 high,
                                          int first) {
    low = 0;
    s32 middle = (low + high) / 2;
    if (frame < ReadCurveKeyFrame(keys, stride, low) ||
        (frame == ReadCurveKeyFrame(keys, stride, low) && first)) {
        *index = low;
        return;
    }
    if (ReadCurveKeyFrame(keys, stride, high) < frame ||
        (frame == ReadCurveKeyFrame(keys, stride, high) && !first)) {
        *index = high;
        return;
    }

    s32 current = ReadCurveKeyFrame(keys, stride, middle);
    while (low < middle) {
        if (frame == current) {
            if (first) {
                high = middle;
            } else {
                low = middle;
            }
        } else if (current < frame) {
            low = middle;
        } else {
            high = middle;
        }
        middle = (low + high) / 2;
        current = ReadCurveKeyFrame(keys, stride, middle);
    }
    *index = low;
}

#define CREATE_CHILD(entry)                                                                                            \
    CreateCurveChild(entry, seed, header, reinterpret_cast<const CurveNameTable*>(names),                              \
                     reinterpret_cast<const ChildRandomTable*>(randomTable), particle, loop)

// Creates the children of all the keys between this tick and the next one
void AnimCurveExecuteChild(u8* curveData, Particle* particle, u32 tick, u16 seed, u32 life) {
    u8* curve = reinterpret_cast<u8*>(reinterpret_cast<u32>(curveData));
    const CurveHeader* header;
    const u8* keys;
    const u8* ranges;
    const u8* randomTable;
    const u8* names;
    u16 frame;
    u32 loop;
    u16 nextFrame;
    u32 nextLoop;
    s32 index;
    bool isLast;
    bool isNextLast;
    const ChildCurveKey* entry;
    SplitCurve(curve, &header, &keys, &ranges, &randomTable, &names);
    CalcChildFrame(const_cast<CurveHeader*>(header), tick, life, loop, isLast, frame);
    float unusedTime = static_cast<float>(tick);
    CalcChildFrame(const_cast<CurveHeader*>(header), tick + 1, life, nextLoop, isNextLast, nextFrame);

    s32 searchStart;
    u32 secondFrame = nextFrame;
    const ChildCurveKey* entries = ((const ChildCurveKeys*)keys)->entries;
    u32 middleLoop;
    if (loop == nextLoop) {
        if (frame == secondFrame) {
            if (!isLast) {
                return;
            }
            nextLoop = loop + 1;
            nextFrame = 1;
        }
        if (frame < nextFrame) {
            FindChildCurveKeyIndex(&index, frame, &entries->frame, sizeof(ChildCurveKey), searchStart,
                                   ((const ChildCurveKeys*)keys)->count - 1, true);
            for (entry = &entries[index]; index < ((const ChildCurveKeys*)keys)->count; entry++, index++) {
                if (entry->frame >= frame) {
                    if (nextFrame <= entry->frame) {
                        return;
                    }
                    CREATE_CHILD(entry);
                }
            }
        } else {
            FindChildCurveKeyIndex(&index, frame, &entries->frame, sizeof(ChildCurveKey), searchStart,
                                   ((const ChildCurveKeys*)keys)->count - 1, false);
            for (entry = &entries[index]; index >= 0; entry--, index--) {
                if (frame >= entry->frame) {
                    if (entry->frame <= nextFrame) {
                        return;
                    }
                    CREATE_CHILD(entry);
                }
            }
        }
        return;
    }

    if ((header->processFlags & CurveHeader::PROCESS_TURN) != 0) {
        if ((loop & 1) == 0) {
            FindChildCurveKeyIndex(&index, frame, &entries->frame, sizeof(ChildCurveKey), searchStart,
                                   ((const ChildCurveKeys*)keys)->count - 1, true);
            for (entry = &entries[index]; index < ((const ChildCurveKeys*)keys)->count; entry++, index++) {
                if (entry->frame >= frame) {
                    if (entry->frame == header->frameCount - 1) {
                        break;
                    }
                    CREATE_CHILD(entry);
                }
            }
        } else {
            FindChildCurveKeyIndex(&index, frame, &entries->frame, sizeof(ChildCurveKey), searchStart,
                                   ((const ChildCurveKeys*)keys)->count - 1, false);
            for (entry = &entries[index]; index >= 0; entry--, index--) {
                if (frame >= entry->frame) {
                    if (entry->frame == 0) {
                        break;
                    }
                    CREATE_CHILD(entry);
                }
            }
        }
        for (middleLoop = loop + 1; middleLoop < nextLoop; middleLoop++) {
            if ((loop & 1) == 0) {
                index = 0;
                for (entry = entries; index < ((const ChildCurveKeys*)keys)->count; entry++, index++) {
                    if (entry->frame == header->frameCount - 1) {
                        break;
                    }
                    CREATE_CHILD(entry);
                }
            } else {
                index = ((const ChildCurveKeys*)keys)->count - 1;
                for (entry = &entries[index]; index >= 0; entry--, index--) {
                    if (entry->frame == 0) {
                        break;
                    }
                    CREATE_CHILD(entry);
                }
            }
        }
        if ((nextLoop & 1) == 0) {
            index = 0;
            for (entry = entries; index < ((const ChildCurveKeys*)keys)->count; entry++, index++) {
                if (nextFrame <= entry->frame) {
                    return;
                }
                CREATE_CHILD(entry);
            }
        } else {
            index = ((const ChildCurveKeys*)keys)->count - 1;
            for (entry = &entries[index]; index >= 0; entry--, index--) {
                if (nextFrame >= entry->frame) {
                    return;
                }
                CREATE_CHILD(entry);
            }
        }
        return;
    }

    FindChildCurveKeyIndex(&index, frame, &entries->frame, sizeof(ChildCurveKey), searchStart,
                           ((const ChildCurveKeys*)keys)->count - 1, true);
    for (entry = &entries[index]; index < ((const ChildCurveKeys*)keys)->count; entry++, index++) {
        if (entry->frame >= frame) {
            CREATE_CHILD(entry);
        }
    }
    for (middleLoop = loop + 1; middleLoop < nextLoop; middleLoop++) {
        index = 0;
        for (entry = entries; index < ((const ChildCurveKeys*)keys)->count; entry++, index++) {
            CREATE_CHILD(entry);
        }
    }
    index = 0;
    for (entry = entries; index < ((const ChildCurveKeys*)keys)->count; entry++, index++) {
        if (nextFrame <= entry->frame) {
            return;
        }
        CREATE_CHILD(entry);
    }
}

void AnimCurveExecuteBakedU8(u8* curve, u8* target, u32 tick, u32 life) {
    u8 components = curve[3];
    u8 lastBit = sLastComponents[components];
    u32 count = sComponentCounts[components];
    if (count != 0) {
        const CurveHeader* header;
        const u8* keys;
        const u8* ranges;
        const u8* randomTable;
        const u8* names;
        u16 frame;
        SplitCurve(curve, &header, &keys, &ranges, &randomTable, &names);

        u32 loop;
        u32 isInfinite;
        u32 frameCount = header->frameCount;
        if (frameCount <= 1) {
            frame = 0;
        } else {
            u32 flags = header->processFlags;
            isInfinite = flags & CurveHeader::PROCESS_INFINITE_LOOP;
            if (isInfinite == 0 && header->loopCount <= 1) {
                if (!(flags & CurveHeader::PROCESS_FIT)) {
                    if (tick >= frameCount - 1) {
                        frame = frameCount - 1;
                    } else {
                        frame = tick;
                    }
                } else if (life == 1) {
                    frame = frameCount - 1;
                } else {
                    s32 last = frameCount - 1;
                    float time = static_cast<float>(tick) * (static_cast<float>(last) / static_cast<float>(life - 1));
                    if (time > static_cast<float>(last)) {
                        time = static_cast<float>(last);
                    }
                    frame = time;
                }
            } else if (!(flags & CurveHeader::PROCESS_FIT)) {
                u32 period = frameCount - 1;
                loop = tick / period;
                if (!(flags & CurveHeader::PROCESS_TURN)) {
                    if (isInfinite == 0 && loop >= header->loopCount) {
                        frame = period;
                    } else {
                        frame = tick - loop * period;
                    }
                } else if (isInfinite == 0 && loop >= header->loopCount) {
                    if (header->loopCount % 2 == 0) {
                        frame = 0;
                    } else {
                        frame = period;
                    }
                } else if ((loop & 1) == 0) {
                    frame = tick - loop * period;
                } else {
                    frame = period * (loop + 1) - tick;
                }
            } else {
                if (tick >= life - 1) {
                    if (!(flags & CurveHeader::PROCESS_TURN) || header->loopCount % 2 != 0) {
                        frame = frameCount - 1;
                    } else {
                        frame = 0;
                    }
                } else {
                    s32 period = frameCount - 1;
                    float scale = static_cast<float>(header->loopCount) *
                                  (static_cast<float>(period) / static_cast<float>(life - 1));
                    loop = static_cast<u32>(static_cast<float>(tick) * scale / static_cast<float>(period));
                    float time = static_cast<float>(tick) * scale - static_cast<float>(loop * period);
                    if (!(flags & CurveHeader::PROCESS_TURN)) {
                        frame = time;
                    } else if ((loop & 1) == 0) {
                        frame = time;
                    } else {
                        frame = static_cast<float>(period) - time;
                    }
                }
            }
        }

        const u8* source = reinterpret_cast<const u8*>(keys) + count * frame;
        for (u16 bit = 1; bit <= lastBit; bit = static_cast<u16>(bit << 1)) {
            if (components & bit) {
                *target = *source++;
            }
            target++;
        }
    }
}

void AnimCurveExecuteBakedF32(u8* curve, float* target, u32 tick, u32 life) {
    u8 components = curve[3];
    u8 lastBit = sLastComponents[components];
    u32 count = sComponentCounts[components];
    if (count != 0) {
        const CurveHeader* header;
        const u8* keys;
        const u8* ranges;
        const u8* randomTable;
        const u8* names;
        u16 frame;
        SplitCurve(curve, &header, &keys, &ranges, &randomTable, &names);

        u32 loop;
        u32 isInfinite;
        u32 frameCount = header->frameCount;
        if (frameCount <= 1) {
            frame = 0;
        } else {
            u32 flags = header->processFlags;
            isInfinite = flags & CurveHeader::PROCESS_INFINITE_LOOP;
            if (isInfinite == 0 && header->loopCount <= 1) {
                if (!(flags & CurveHeader::PROCESS_FIT)) {
                    if (tick >= frameCount - 1) {
                        frame = frameCount - 1;
                    } else {
                        frame = tick;
                    }
                } else if (life == 1) {
                    frame = frameCount - 1;
                } else {
                    s32 last = frameCount - 1;
                    float time = static_cast<float>(tick) * (static_cast<float>(last) / static_cast<float>(life - 1));
                    if (time > static_cast<float>(last)) {
                        time = static_cast<float>(last);
                    }
                    frame = time;
                }
            } else if (!(flags & CurveHeader::PROCESS_FIT)) {
                u32 period = frameCount - 1;
                loop = tick / period;
                if (!(flags & CurveHeader::PROCESS_TURN)) {
                    if (isInfinite == 0 && loop >= header->loopCount) {
                        frame = period;
                    } else {
                        frame = tick - loop * period;
                    }
                } else if (isInfinite == 0 && loop >= header->loopCount) {
                    if (header->loopCount % 2 == 0) {
                        frame = 0;
                    } else {
                        frame = period;
                    }
                } else if ((loop & 1) == 0) {
                    frame = tick - loop * period;
                } else {
                    frame = period * (loop + 1) - tick;
                }
            } else {
                if (tick >= life - 1) {
                    if (!(flags & CurveHeader::PROCESS_TURN) || header->loopCount % 2 != 0) {
                        frame = frameCount - 1;
                    } else {
                        frame = 0;
                    }
                } else {
                    s32 period = frameCount - 1;
                    float scale = static_cast<float>(header->loopCount) *
                                  (static_cast<float>(period) / static_cast<float>(life - 1));
                    loop = static_cast<u32>(static_cast<float>(tick) * scale / static_cast<float>(period));
                    float time = static_cast<float>(tick) * scale - static_cast<float>(loop * period);
                    if (!(flags & CurveHeader::PROCESS_TURN)) {
                        frame = time;
                    } else if ((loop & 1) == 0) {
                        frame = time;
                    } else {
                        frame = static_cast<float>(period) - time;
                    }
                }
            }
        }

        const float* source = reinterpret_cast<const float*>(keys) + count * frame;
        for (u16 bit = 1; bit <= lastBit; bit = static_cast<u16>(bit << 1)) {
            if (components & bit) {
                *target = *source++;
            }
            target++;
        }
    }
}

} // namespace ef
} // namespace nw4r
