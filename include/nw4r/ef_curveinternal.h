#ifndef NW4R_EF_CURVEINTERNAL_H
#define NW4R_EF_CURVEINTERNAL_H

#include "nw4r/ef_effect.h"
#include "nw4r/ef_res.h"

namespace nw4r {
namespace ef {

#define CURVE_MAGIC_BAKED 0xAB // Without keys: it has the values of all the frames

// A key with numbers
struct CurveKey {
    enum Flag {
        RANDOM_RANGE = 1 << 0,
        RANDOM_TABLE = 1 << 1,
    };

    u16 frame;
    u8 flags;
    u8 unk3;
    u8 interpolations[8];
    union {
        float values[1];
        u8 bytes[1];
        u16 randomIndex;
    } data;
};

struct RandomRangeU8 {
    u8 base;
    u8 size;
};

struct RandomRangeF32 {
    float base;
    float size;
};

struct TextureKey {
    u8 wrap;
    u8 reverse;
    u16 nameIndex;
};

struct TextureCurveKey {
    u16 frame;
    u8 flags;
    u8 unk3[9];
    union {
        TextureKey key;
        u16 randomIndex;
    } data;
};

struct TextureCurveKeys {
    u16 count;
    u16 unk2;
    TextureCurveKey entries[1];
};

struct TextureRandomEntry {
    enum Mode {
        REVERSE_S = 1,
        REVERSE_T,
        REVERSE_ST,
    };

    TextureKey key;
    u8 mode;
    u8 unk5[3];
};

struct TextureRandomEntries {
    u16 count;
    u16 unk2;
    TextureRandomEntry entries[1];
};

struct TextureRandomTable {
    u16 count;
    u16 unk2;
    TextureKey keys[1];
};

// An emitter or a particle that a particle creates
struct ChildSetting {
    EmitterInheritSetting inherit;
    u16 nameIndex;
};

struct ChildCurveKey {
    u16 frame;
    u8 flags;
    u8 unk3[9];
    union {
        ChildSetting setting;
        u16 randomIndex;
    } data;
};

struct ChildCurveKeys {
    u16 count;
    u16 unk2;
    ChildCurveKey entries[1];
};

struct ChildRandomTable {
    u16 count;
    u16 unk2;
    ChildSetting entries[1];
};

inline void SplitCurve(const u8* curve, const CurveHeader** header, const u8** keys, const u8** ranges,
                       const u8** randomTable, const u8** names) {
    *header = reinterpret_cast<const CurveHeader*>(curve);
    *keys = curve + sizeof(CurveHeader);
    *ranges = *keys + (*header)->keyTableSize;
    *randomTable = *ranges + (*header)->rangeTableSize;
    *names = *randomTable + (*header)->randomTableSize;
}

inline u16 ReadCurveKeyFrame(const u16* keys, u32 stride, s32 index) {
    return *reinterpret_cast<const u16*>(reinterpret_cast<const u8*>(keys) + index * stride);
}

static inline float CalcFittingLoopTime(const CurveHeader* header, u8 flags, u32 tick, u32 life, u32& loop) {
    u32 period = header->frameCount - 1;
    float scale = header->loopCount * (static_cast<float>(static_cast<int>(period)) / (life - 1));
    u32 fitLoop = tick * scale / static_cast<int>(period);
    loop = fitLoop;
    float time = tick * scale - fitLoop * period;
    if (!(flags & CurveHeader::PROCESS_TURN)) {
        return time;
    }
    if (fitLoop % 2 == 0) {
        return time;
    }
    return static_cast<float>(static_cast<int>(period)) - time;
}

static inline float CalcTime(const CurveHeader* header, u32 tick, u32 life, u16& frame, u32& loop) {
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
            time = CalcFittingLoopTime(header, flags, tick, life, loop);
            frame = time;
        }
    }
    return time;
}

static inline u16 CalcFrameStep(const CurveHeader* header, u32 tick, u32 life, u32& loop, bool& isLast) {
    u32 flags = header->processFlags;
    loop = 0;
    if (!(flags & CurveHeader::PROCESS_INFINITE_LOOP) && header->loopCount <= 1) {
        if (!(flags & CurveHeader::PROCESS_FIT)) {
            if (tick >= header->frameCount) {
                return header->frameCount;
            }
            return tick;
        }
        return header->frameCount * tick / life;
    }

    if (!(flags & CurveHeader::PROCESS_FIT)) {
        u32 frameCount = header->frameCount;
        if (frameCount <= 1 || !(flags & CurveHeader::PROCESS_TURN)) {
            loop = tick / frameCount;
            if (!(flags & CurveHeader::PROCESS_INFINITE_LOOP) && loop >= header->loopCount) {
                loop = static_cast<u8>(header->loopCount - 1);
                return frameCount;
            }
            return tick - loop * frameCount;
        }
        u32 period = frameCount - 1;
        loop = tick / period;
        if (!(flags & CurveHeader::PROCESS_INFINITE_LOOP) && loop >= header->loopCount) {
            u16 lastFrame;
            if (header->loopCount % 2 == 0) {
                if (loop == header->loopCount && tick - loop * period == 0) {
                    isLast = true;
                }
                lastFrame = 0;
            } else {
                lastFrame = static_cast<u16>(period);
            }
            loop = static_cast<u8>(header->loopCount - 1);
            return lastFrame;
        }
        if (loop % 2 == 0) {
            return tick - loop * period;
        }
        return period * (loop + 1) - tick;
    }

    if (tick >= life) {
        u16 lastFrame;
        if (!(flags & CurveHeader::PROCESS_TURN) || header->loopCount % 2 != 0) {
            lastFrame = header->frameCount;
        } else {
            lastFrame = 0;
        }
        loop = static_cast<u8>(header->loopCount - 1);
        return lastFrame;
    }

    u32 frameCount = header->frameCount;
    if (frameCount <= 1 || !(flags & CurveHeader::PROCESS_TURN)) {
        float scale = header->loopCount * (static_cast<float>(frameCount) / static_cast<float>(life));
        loop = tick * scale / frameCount;
        return tick * scale - loop * frameCount;
    }
    u32 period = frameCount - 1;
    u8 loopCount = header->loopCount;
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
        return lastFrame;
    }
    if (loop % 2 == 0) {
        return position - loop * period;
    }
    return period * (loop + 1) - position;
}

// The keys of the two sides can be in different loops, when the curve comes back
inline void AdvanceCurveLoops(const CurveHeader* header, const CurveTable* keys, u32 index, u32* leftLoop,
                              u32* rightLoop) {
    *rightLoop = *leftLoop;
    u8 flags = header->processFlags;
    if ((flags & CurveHeader::PROCESS_TURN) == 0) {
        return;
    }
    u32 isInfinite = flags & CurveHeader::PROCESS_INFINITE_LOOP;
    if (isInfinite == 0 && header->loopCount <= 1) {
        return;
    }

    u32 loop = *leftLoop;
    if ((loop & 1) == 0 && (s32)(index + 1) >= (s32)(keys->count - 1)) {
        if (isInfinite != 0 || loop < (u32)(header->loopCount - 1)) {
            (*rightLoop)++;
        }
    }
    u32 current = *leftLoop;
    if ((current & 1) != 0 && index == 0 && current != 0) {
        (*leftLoop)++;
    }
}

union CurveRandomSeed {
    u32 word;
    u8 bytes[4];
};

inline u32 NextCurveSeed(u32 seed) {
    return seed * 0x343FD + 0x269EC3;
}

// The same values always give the same result, so that a curve can run again
inline u32 HashCurveSeed(u16 objectSeed, u16 curveSeed, u16 index, u32 loop) {
    CurveRandomSeed hash;
    hash.word = (u32)loop * 0x7B929 + (u32)index * 0x371097E7 +
                ((u32)objectSeed * 0x3F81F635 + (u32)curveSeed * 0x30A74193) + 0x4BF53;
    hash.bytes[2] ^= hash.bytes[3];
    hash.bytes[1] ^= hash.bytes[2];
    hash.bytes[0] ^= hash.bytes[1];
    return hash.word;
}

inline void FindCurveKeys(u32* index, BOOL* isExact, u16* leftFrame, u16* rightFrame,
                          s32 frame, float time, const u16* keys, u32 stride, s32 low, s32 high) {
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

inline void CopyTextureKey(TextureKey* target, const TextureKey* source) {
    target->wrap = source->wrap;
    target->reverse = source->reverse;
    target->nameIndex = source->nameIndex;
}

inline void FindCurveKeyIndex(s32* index, s32 frame, const u16* keys, u32 stride, s32 low, s32 high,
                              int first) {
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

} // namespace ef
} // namespace nw4r

#endif
