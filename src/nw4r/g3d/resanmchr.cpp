#include "nw4r/g3d_resanm.h"

#pragma fp_contract on

namespace nw4r {
namespace g3d {

// One number of the animation for some frames, with a curve between each two. The frame and the slope of the two
// smaller formats are fixed point.

struct ResAnmChrKey32Data {
    union {
        u32 word; // Frame: 8 bits. Value: 12 bits. Slope: 12 bits.
        u8 frame;
    };
};

struct ResAnmChrKey48Data {
    s16 frame;
    u16 value;
    s16 slope;
};

struct ResAnmChrKey96Data {
    float frame;
    float value;
    float slope;
};

struct ResAnmChrKeys32Data {
    float scale;
    float offset;
    ResAnmChrKey32Data keys[1];
};

struct ResAnmChrKeys48Data {
    float scale;
    float offset;
    ResAnmChrKey48Data keys[1];
};

struct ResAnmChrKeys96Data {
    ResAnmChrKey96Data keys[1];
};

struct ResAnmChrKeysData {
    u16 count;
    u8 unused[2];
    float inverseLength; // Of the animation
    union {
        ResAnmChrKeys32Data keys32;
        ResAnmChrKeys48Data keys48;
        ResAnmChrKeys96Data keys96;
    };
};

// One number for each frame

struct ResAnmChrFrames8Data {
    float scale;
    float offset;
    u8 values[1];
};

struct ResAnmChrFrames16Data {
    float scale;
    float offset;
    u16 values[1];
};

struct ResAnmChrFrames32Data {
    float values[1];
};

struct ResAnmChrFramesData {
    union {
        ResAnmChrFrames8Data frames8;
        ResAnmChrFrames16Data frames16;
        ResAnmChrFrames32Data frames32;
    };
};

struct ResAnmChrCurveData {
    union {
        ResAnmChrKeysData keys;
        ResAnmChrFramesData frames;
    };
};

namespace fastcast {
namespace {

inline float U8_0ToF32(const u8* in) {
    float value;
    OSu8tof32(const_cast<u8*>(in), &value);
    return value;
}

inline float U16_0ToF32(const u16* in) {
    float value;
    OSu16tof32(const_cast<u16*>(in), &value);
    return value;
}

// clang-format off
inline float S7_8ToF32(register const s16* in) {
    register float value;
    asm { psq_l value, 0(in), 1, 7 }
    return value;
}

inline float S10_5ToF32(register const s16* in) {
    register float value;
    asm { psq_l value, 0(in), 1, 6 }
    return value;
}

inline s16 F32ToS10_5(register float value) {
    s16 result;
    register s16* out = &result;
    asm { psq_st value, 0(out), 1, 6 }
    return result;
}
// clang-format on

inline u8 F32ToU8_0(float value) {
    u8 result;
    OSf32tou8(&value, &result);
    return result;
}

} // namespace
} // namespace fastcast

namespace {

inline float HermiteInterpolation(float value0, float slope0, float value1, float slope1, float rate, float distance) {
    float rateLeft = rate - 1.0f;
    return value0 + rate * (rate * ((2.0f * rate - 3.0f) * (value0 - value1))) +
           distance * rateLeft * (rateLeft * slope0 + rate * slope1);
}

inline float GetMtx34Scale(const math::MTX34& matrix, int column) {
    return math::FSqrt((matrix.m[0][column] * matrix.m[0][column]) + (matrix.m[1][column] * matrix.m[1][column]) +
                       (matrix.m[2][column] * matrix.m[2][column]));
}

template <typename Data, typename Derived> class KeyBase {
public:
    KeyBase(const Data* data) : data_(data) {}

    void operator++(int) { data_++; }
    void operator--(int) { data_--; }
    Derived operator+(int count) { return Derived(data_ + count); }

protected:
    const Data* data_;
};

template <typename Data> class Key : public KeyBase<Data, Key<Data> > {};

template <> class Key<ResAnmChrKey32Data> : public KeyBase<ResAnmChrKey32Data, Key<ResAnmChrKey32Data> > {
public:
    Key(const ResAnmChrKey32Data* data) : KeyBase(data) {}

    u8 GetFrame() const { return data_->frame; }
    float GetFrameF32() const { return fastcast::U8_0ToF32(&data_->frame); }
    float GetValue(const ResAnmChrKeysData* keys) const {
        u16 value = (data_->word & 0x00FFF000) >> 12;
        return keys->keys32.scale * fastcast::U16_0ToF32(&value) + keys->keys32.offset;
    }
    float GetSlope() const {
        s16 slope = static_cast<s32>((data_->word & 0x00000FFF) << 20) >> 20;
        return fastcast::S10_5ToF32(&slope);
    }
};

template <> class Key<ResAnmChrKey48Data> : public KeyBase<ResAnmChrKey48Data, Key<ResAnmChrKey48Data> > {
public:
    Key(const ResAnmChrKey48Data* data) : KeyBase(data) {}

    s16 GetFrame() const { return data_->frame; }
    float GetFrameF32() const { return fastcast::S10_5ToF32(&data_->frame); }
    float GetValue(const ResAnmChrKeysData* keys) const {
        return keys->keys48.scale * fastcast::U16_0ToF32(&data_->value) + keys->keys48.offset;
    }
    float GetSlope() const { return fastcast::S7_8ToF32(&data_->slope); }
};

template <> class Key<ResAnmChrKey96Data> : public KeyBase<ResAnmChrKey96Data, Key<ResAnmChrKey96Data> > {
public:
    Key(const ResAnmChrKey96Data* data) : KeyBase(data) {}

    float GetFrame() const { return data_->frame; }
    float GetFrameF32() const { return data_->frame; }
    float GetValue(const ResAnmChrKeysData*) const { return data_->value; }
    float GetSlope() const { return data_->slope; }
};

// What the functions below need to know of each format
template <typename Data> struct Format {};

template <> struct Format<ResAnmChrKeys32Data> {
    typedef ResAnmChrKey32Data KeyData;
    typedef u8 Frame;

    static Key<KeyData> GetKey(const ResAnmChrKeysData* keys, int index) {
        return Key<KeyData>(&keys->keys32.keys[index]);
    }
    static Frame ToFrame(float frame) { return fastcast::F32ToU8_0(frame); }
};

template <> struct Format<ResAnmChrKeys48Data> {
    typedef ResAnmChrKey48Data KeyData;
    typedef s16 Frame;

    static Key<KeyData> GetKey(const ResAnmChrKeysData* keys, int index) {
        return Key<KeyData>(&keys->keys48.keys[index]);
    }
    static Frame ToFrame(float frame) { return fastcast::F32ToS10_5(frame); }
};

template <> struct Format<ResAnmChrKeys96Data> {
    typedef ResAnmChrKey96Data KeyData;
    typedef float Frame;

    static Key<KeyData> GetKey(const ResAnmChrKeysData* keys, int index) {
        return Key<KeyData>(&keys->keys96.keys[index]);
    }
    static Frame ToFrame(float frame) { return frame; }
};

template <> struct Format<ResAnmChrFrames8Data> {
    static float GetAt(const ResAnmChrFramesData* frames, u16 index) {
        const ResAnmChrFrames8Data& data = frames->frames8;
        return data.values[index] * data.scale + data.offset;
    }
};

template <> struct Format<ResAnmChrFrames16Data> {
    static float GetAt(const ResAnmChrFramesData* frames, u16 index) {
        const ResAnmChrFrames16Data& data = frames->frames16;
        return data.values[index] * data.scale + data.offset;
    }
};

template <> struct Format<ResAnmChrFrames32Data> {
    static float GetAt(const ResAnmChrFramesData* frames, u16 index) {
        const ResAnmChrFrames32Data& data = frames->frames32;
        return data.values[index];
    }
};

template <typename T> float CalcKeys(const ResAnmChrKeysData* keys, float frame) {
    Key<T::KeyData> first = T::GetKey(keys, 0);
    Key<T::KeyData> last = T::GetKey(keys, keys->count - 1);
    if (frame <= first.GetFrameF32()) {
        return first.GetValue(keys);
    }
    if (last.GetFrameF32() <= frame) {
        return last.GetValue(keys);
    }

    // Starts to look from where the key would be if all of them had the same distance
    float elapsed = frame - first.GetFrameF32();
    float count = math::U16ToF32(keys->count);
    float position = elapsed * count * keys->inverseLength;
    u16 index = math::F32ToU16(position);
    Key<T::KeyData> left = T::GetKey(keys, index);
    const T::Frame target = T::ToFrame(frame);
    if (target < left.GetFrame()) {
        do {
            left--;
        } while (target < left.GetFrame());
    } else {
        do {
            left++;
        } while (left.GetFrame() <= target);
        left--;
    }

    if (frame == left.GetFrameF32()) {
        return left.GetValue(keys);
    } else {
        Key<T::KeyData> right = left + 1;
        float value0 = left.GetValue(keys);
        float slope0 = left.GetSlope();
        float value1 = right.GetValue(keys);
        float slope1 = right.GetSlope();
        float frame0 = left.GetFrameF32();
        float frame1 = right.GetFrameF32();
        float distance = frame - frame0;
        float length = frame1 - frame0;
        float inverseLength = math::FInv(length);
        return HermiteInterpolation(value0, slope0, value1, slope1, distance * inverseLength, distance);
    }
}

template <typename T> float CalcFrames(const ResAnmChrFramesData* frames, u16 frameCount, float frame) {
    u16 index = math::F32ToU16(frame);
    if (frame <= 0.0f) {
        return T::GetAt(frames, 0);
    }
    if (frameCount <= index) {
        return T::GetAt(frames, frameCount);
    }
    float rate = frame - static_cast<float>(index);
    float value0 = T::GetAt(frames, index);
    if (rate == 0.0f) {
        return value0;
    }
    float value1 = T::GetAt(frames, index + 1);
    return rate * (value1 - value0) + value0;
}

typedef ResAnmChrNodeData::Value Value;

template <typename T>
float CalcKeysResult(const ResAnmChrNodeData* node, const Value* value, float frame, bool isConstant) {
    if (isConstant) {
        return value->constant;
    }
    const ResAnmChrCurveData* curve =
        static_cast<const ResAnmChrCurveData*>(detail::AddOffset(node, value->curveOffset));
    return CalcKeys<Format<T> >(&curve->keys, frame);
}

inline float CalcResult32(const ResAnmChrNodeData* node, const Value* value, float frame, bool isConstant) {
    return CalcKeysResult<ResAnmChrKeys32Data>(node, value, frame, isConstant);
}

inline float CalcResult48(const ResAnmChrNodeData* node, const Value* value, float frame, bool isConstant) {
    return CalcKeysResult<ResAnmChrKeys48Data>(node, value, frame, isConstant);
}

inline float CalcResult96(const ResAnmChrNodeData* node, const Value* value, float frame, bool isConstant) {
    return CalcKeysResult<ResAnmChrKeys96Data>(node, value, frame, isConstant);
}

template <typename T>
float CalcFramesResult(const ResAnmChrNodeData* node, const Value* value, u16 frameCount, float frame,
                       bool isConstant) {
    if (isConstant) {
        return value->constant;
    }
    const ResAnmChrCurveData* curve =
        static_cast<const ResAnmChrCurveData*>(detail::AddOffset(node, value->curveOffset));
    return CalcFrames<Format<T> >(&curve->frames, frameCount, frame);
}

inline float CalcResultFrm8(const ResAnmChrNodeData* node, const Value* value, u16 frameCount, float frame,
                            bool isConstant) {
    return CalcFramesResult<ResAnmChrFrames8Data>(node, value, frameCount, frame, isConstant);
}

inline float CalcResultFrm16(const ResAnmChrNodeData* node, const Value* value, u16 frameCount, float frame,
                             bool isConstant) {
    return CalcFramesResult<ResAnmChrFrames16Data>(node, value, frameCount, frame, isConstant);
}

inline float CalcResultFrm32(const ResAnmChrNodeData* node, const Value* value, u16 frameCount, float frame,
                             bool isConstant) {
    return CalcFramesResult<ResAnmChrFrames32Data>(node, value, frameCount, frame, isConstant);
}

// These return the values of the next part

const Value* GetAnmScale(math::VEC3* result, const ResAnmChrNodeData* node, const Value* value, float frame) {
    u32 flags = node->flags;
    float x, y, z;
    switch (flags & ResAnmChrNodeData::SCALE_FORMAT_MASK) {
    case 0:
        x = value++->constant;
        if (flags & ResAnmChrNodeData::FLAG_SCALE_UNIFORM) {
            y = x;
            z = x;
        } else {
            y = value++->constant;
            z = value++->constant;
        }
        break;
    case ResAnmChrNodeData::SCALE_FORMAT_KEY32:
        x = CalcResult32(node, value++, frame, flags & ResAnmChrNodeData::FLAG_SCALE_X_CONST);
        if (flags & ResAnmChrNodeData::FLAG_SCALE_UNIFORM) {
            y = x;
            z = x;
        } else {
            y = CalcResult32(node, value++, frame, flags & ResAnmChrNodeData::FLAG_SCALE_Y_CONST);
            z = CalcResult32(node, value++, frame, flags & ResAnmChrNodeData::FLAG_SCALE_Z_CONST);
        }
        break;
    case ResAnmChrNodeData::SCALE_FORMAT_KEY48:
        x = CalcResult48(node, value++, frame, flags & ResAnmChrNodeData::FLAG_SCALE_X_CONST);
        if (flags & ResAnmChrNodeData::FLAG_SCALE_UNIFORM) {
            y = x;
            z = x;
        } else {
            y = CalcResult48(node, value++, frame, flags & ResAnmChrNodeData::FLAG_SCALE_Y_CONST);
            z = CalcResult48(node, value++, frame, flags & ResAnmChrNodeData::FLAG_SCALE_Z_CONST);
        }
        break;
    case ResAnmChrNodeData::SCALE_FORMAT_KEY96:
        x = CalcResult96(node, value++, frame, flags & ResAnmChrNodeData::FLAG_SCALE_X_CONST);
        if (flags & ResAnmChrNodeData::FLAG_SCALE_UNIFORM) {
            y = x;
            z = x;
        } else {
            y = CalcResult96(node, value++, frame, flags & ResAnmChrNodeData::FLAG_SCALE_Y_CONST);
            z = CalcResult96(node, value++, frame, flags & ResAnmChrNodeData::FLAG_SCALE_Z_CONST);
        }
        break;
    default:
        x = 0.0f;
        y = 0.0f;
        z = 0.0f;
        break;
    }
    result->x = x;
    result->y = y;
    result->z = z;
    return value;
}

const Value* GetAnmRotation(math::MTX34* result, math::VEC3* angles, const ResAnmChrInfoData& info,
                            const ResAnmChrNodeData* node, const Value* value, float frame) {
    u32 flags = node->flags;
    float x, y, z;
    switch (flags & ResAnmChrNodeData::ROT_FORMAT_MASK) {
    case 0:
        x = value++->constant;
        y = value++->constant;
        z = value++->constant;
        break;
    case ResAnmChrNodeData::ROT_FORMAT_KEY32:
        x = CalcResult32(node, value++, frame, flags & ResAnmChrNodeData::FLAG_ROT_X_CONST);
        y = CalcResult32(node, value++, frame, flags & ResAnmChrNodeData::FLAG_ROT_Y_CONST);
        z = CalcResult32(node, value++, frame, flags & ResAnmChrNodeData::FLAG_ROT_Z_CONST);
        break;
    case ResAnmChrNodeData::ROT_FORMAT_KEY48:
        x = CalcResult48(node, value++, frame, flags & ResAnmChrNodeData::FLAG_ROT_X_CONST);
        y = CalcResult48(node, value++, frame, flags & ResAnmChrNodeData::FLAG_ROT_Y_CONST);
        z = CalcResult48(node, value++, frame, flags & ResAnmChrNodeData::FLAG_ROT_Z_CONST);
        break;
    case ResAnmChrNodeData::ROT_FORMAT_KEY96:
        x = CalcResult96(node, value++, frame, flags & ResAnmChrNodeData::FLAG_ROT_X_CONST);
        y = CalcResult96(node, value++, frame, flags & ResAnmChrNodeData::FLAG_ROT_Y_CONST);
        z = CalcResult96(node, value++, frame, flags & ResAnmChrNodeData::FLAG_ROT_Z_CONST);
        break;
    case ResAnmChrNodeData::ROT_FORMAT_FRAME8:
        x = CalcResultFrm8(node, value++, info.frameCount, frame, flags & ResAnmChrNodeData::FLAG_ROT_X_CONST);
        y = CalcResultFrm8(node, value++, info.frameCount, frame, flags & ResAnmChrNodeData::FLAG_ROT_Y_CONST);
        z = CalcResultFrm8(node, value++, info.frameCount, frame, flags & ResAnmChrNodeData::FLAG_ROT_Z_CONST);
        break;
    case ResAnmChrNodeData::ROT_FORMAT_FRAME16:
        x = CalcResultFrm16(node, value++, info.frameCount, frame, flags & ResAnmChrNodeData::FLAG_ROT_X_CONST);
        y = CalcResultFrm16(node, value++, info.frameCount, frame, flags & ResAnmChrNodeData::FLAG_ROT_Y_CONST);
        z = CalcResultFrm16(node, value++, info.frameCount, frame, flags & ResAnmChrNodeData::FLAG_ROT_Z_CONST);
        break;
    case ResAnmChrNodeData::ROT_FORMAT_FRAME32:
        x = CalcResultFrm32(node, value++, info.frameCount, frame, flags & ResAnmChrNodeData::FLAG_ROT_X_CONST);
        y = CalcResultFrm32(node, value++, info.frameCount, frame, flags & ResAnmChrNodeData::FLAG_ROT_Y_CONST);
        z = CalcResultFrm32(node, value++, info.frameCount, frame, flags & ResAnmChrNodeData::FLAG_ROT_Z_CONST);
        break;
    default:
        x = 0.0f;
        y = 0.0f;
        z = 0.0f;
        break;
    }
    math::MTX34RotXYZDeg(result, x, y, z);
    angles->x = x;
    angles->y = y;
    angles->z = z;
    return value;
}

const Value* GetAnmTranslation(math::VEC3* result, const ResAnmChrNodeData* node, const Value* value, float frame) {
    u32 flags = node->flags;
    float x, y, z;
    switch (flags & ResAnmChrNodeData::TRANS_FORMAT_MASK) {
    case 0:
        x = value++->constant;
        y = value++->constant;
        z = value++->constant;
        break;
    case ResAnmChrNodeData::TRANS_FORMAT_KEY32:
        x = CalcResult32(node, value++, frame, flags & ResAnmChrNodeData::FLAG_TRANS_X_CONST);
        y = CalcResult32(node, value++, frame, flags & ResAnmChrNodeData::FLAG_TRANS_Y_CONST);
        z = CalcResult32(node, value++, frame, flags & ResAnmChrNodeData::FLAG_TRANS_Z_CONST);
        break;
    case ResAnmChrNodeData::TRANS_FORMAT_KEY48:
        x = CalcResult48(node, value++, frame, flags & ResAnmChrNodeData::FLAG_TRANS_X_CONST);
        y = CalcResult48(node, value++, frame, flags & ResAnmChrNodeData::FLAG_TRANS_Y_CONST);
        z = CalcResult48(node, value++, frame, flags & ResAnmChrNodeData::FLAG_TRANS_Z_CONST);
        break;
    case ResAnmChrNodeData::TRANS_FORMAT_KEY96:
        x = CalcResult96(node, value++, frame, flags & ResAnmChrNodeData::FLAG_TRANS_X_CONST);
        y = CalcResult96(node, value++, frame, flags & ResAnmChrNodeData::FLAG_TRANS_Y_CONST);
        z = CalcResult96(node, value++, frame, flags & ResAnmChrNodeData::FLAG_TRANS_Z_CONST);
        break;
    default:
        x = 0.0f;
        y = 0.0f;
        z = 0.0f;
        break;
    }
    result->x = x;
    result->y = y;
    result->z = z;
    return value;
}

// One function for each group of parts that a node can have: scale, rotation and translation
void GetAnmResultNone(ChrAnmResult* result, const ResAnmChrInfoData& info, const ResAnmChrNodeData* node, float frame);
void GetAnmResultS(ChrAnmResult* result, const ResAnmChrInfoData& info, const ResAnmChrNodeData* node, float frame);
void GetAnmResultR(ChrAnmResult* result, const ResAnmChrInfoData& info, const ResAnmChrNodeData* node, float frame);
void GetAnmResultSR(ChrAnmResult* result, const ResAnmChrInfoData& info, const ResAnmChrNodeData* node, float frame);
void GetAnmResultT(ChrAnmResult* result, const ResAnmChrInfoData& info, const ResAnmChrNodeData* node, float frame);
void GetAnmResultST(ChrAnmResult* result, const ResAnmChrInfoData& info, const ResAnmChrNodeData* node, float frame);
void GetAnmResultRT(ChrAnmResult* result, const ResAnmChrInfoData& info, const ResAnmChrNodeData* node, float frame);
void GetAnmResultSRT(ChrAnmResult* result, const ResAnmChrInfoData& info, const ResAnmChrNodeData* node, float frame);

typedef void (*GetAnmResultFunction)(ChrAnmResult* result, const ResAnmChrInfoData& info,
                                     const ResAnmChrNodeData* node, float frame);

const GetAnmResultFunction GET_ANM_RESULT_FUNCTIONS[] = {
    GetAnmResultNone, GetAnmResultS, GetAnmResultR, GetAnmResultSR,
    GetAnmResultT, GetAnmResultST, GetAnmResultRT, GetAnmResultSRT,
};

void GetAnmResultNone(ChrAnmResult* result, const ResAnmChrInfoData& info, const ResAnmChrNodeData* node, float frame) {
    result->scale.x = 1.0f;
    result->scale.y = 1.0f;
    result->scale.z = 1.0f;
    math::MTX34Identity(&result->transform);
}

void GetAnmResultT(ChrAnmResult* result, const ResAnmChrInfoData& info, const ResAnmChrNodeData* node, float frame) {
    const Value* value = node->values;
    math::VEC3 translation;
    result->scale.x = 1.0f;
    result->scale.y = 1.0f;
    result->scale.z = 1.0f;
    math::MTX34Identity(&result->transform);
    GetAnmTranslation(&translation, node, value, frame);
    result->transform.m[0][3] = translation.x;
    result->transform.m[1][3] = translation.y;
    result->transform.m[2][3] = translation.z;
}

void GetAnmResultR(ChrAnmResult* result, const ResAnmChrInfoData& info, const ResAnmChrNodeData* node, float frame) {
    const Value* value = node->values;
    result->scale.x = 1.0f;
    result->scale.y = 1.0f;
    result->scale.z = 1.0f;
    GetAnmRotation(&result->transform, &result->rotation, info, node, value, frame);
    result->flags |= ChrAnmResult::FLAG_ROT_RAW_FMT;
    result->transform.m[0][3] = 0.0f;
    result->transform.m[1][3] = 0.0f;
    result->transform.m[2][3] = 0.0f;
}

void GetAnmResultS(ChrAnmResult* result, const ResAnmChrInfoData& info, const ResAnmChrNodeData* node, float frame) {
    const Value* value = node->values;
    GetAnmScale(&result->scale, node, value, frame);
    math::MTX34Identity(&result->transform);
}

void GetAnmResultRT(ChrAnmResult* result, const ResAnmChrInfoData& info, const ResAnmChrNodeData* node, float frame) {
    const Value* value = node->values;
    math::VEC3 translation;
    result->scale.x = 1.0f;
    result->scale.y = 1.0f;
    result->scale.z = 1.0f;
    value = GetAnmRotation(&result->transform, &result->rotation, info, node, value, frame);
    result->flags |= ChrAnmResult::FLAG_ROT_RAW_FMT;
    GetAnmTranslation(&translation, node, value, frame);
    result->transform.m[0][3] = translation.x;
    result->transform.m[1][3] = translation.y;
    result->transform.m[2][3] = translation.z;
}

void GetAnmResultSR(ChrAnmResult* result, const ResAnmChrInfoData& info, const ResAnmChrNodeData* node, float frame) {
    const Value* value = node->values;
    value = GetAnmScale(&result->scale, node, value, frame);
    GetAnmRotation(&result->transform, &result->rotation, info, node, value, frame);
    result->flags |= ChrAnmResult::FLAG_ROT_RAW_FMT;
    result->transform.m[0][3] = 0.0f;
    result->transform.m[1][3] = 0.0f;
    result->transform.m[2][3] = 0.0f;
}

void GetAnmResultST(ChrAnmResult* result, const ResAnmChrInfoData& info, const ResAnmChrNodeData* node, float frame) {
    const Value* value = node->values;
    math::VEC3 translation;
    value = GetAnmScale(&result->scale, node, value, frame);
    math::MTX34Identity(&result->transform);
    GetAnmTranslation(&translation, node, value, frame);
    result->transform.m[0][3] = translation.x;
    result->transform.m[1][3] = translation.y;
    result->transform.m[2][3] = translation.z;
}

void GetAnmResultSRT(ChrAnmResult* result, const ResAnmChrInfoData& info, const ResAnmChrNodeData* node, float frame) {
    const Value* value = node->values;
    math::VEC3 translation;
    value = GetAnmScale(&result->scale, node, value, frame);
    value = GetAnmRotation(&result->transform, &result->rotation, info, node, value, frame);
    value = GetAnmTranslation(&translation, node, value, frame);
    result->flags |= ChrAnmResult::FLAG_ROT_RAW_FMT;
    result->transform.m[0][3] = translation.x;
    result->transform.m[1][3] = translation.y;
    result->transform.m[2][3] = translation.z;
}

} // namespace

void ResAnmChr::GetAnmResult(ChrAnmResult* result, u32 index, float frame) const {
    const ResAnmChrNodeData* node = GetNodeAnm(index);
    u32 flags = node->flags;
    result->flags =
        flags &
        (ChrAnmResult::FLAG_ANM_EXISTS | ChrAnmResult::FLAG_MTX_IDENT | ChrAnmResult::FLAG_ROT_TRANS_ZERO |
         ChrAnmResult::FLAG_SCALE_ONE | ChrAnmResult::FLAG_SCALE_UNIFORM | ChrAnmResult::FLAG_ROT_ZERO |
         ChrAnmResult::FLAG_TRANS_ZERO | ChrAnmResult::FLAG_PATCH_SCALE | ChrAnmResult::FLAG_PATCH_ROT |
         ChrAnmResult::FLAG_PATCH_TRANS | ChrAnmResult::FLAG_SSC_APPLY | ChrAnmResult::FLAG_SSC_PARENT |
         ChrAnmResult::FLAG_XSI_SCALING);
    u32 parts = (flags & ResAnmChrNodeData::FLAG_HAS_MASK) >> ResAnmChrNodeData::FLAG_HAS_SHIFT;
    GET_ANM_RESULT_FUNCTIONS[parts](result, ref().info, node, frame);
}

void ChrAnmResult::GetScale(math::VEC3* result) const {
    if (flags & FLAG_SCALE_ONE) {
        result->x = 1.0f;
        result->y = 1.0f;
        result->z = 1.0f;
    } else {
        result->x = scale.x;
        result->y = scale.y;
        result->z = scale.z;
    }
}

bool ChrAnmResult::GetRotateDeg(math::VEC3* result) const {
    if (flags & FLAG_ROT_ZERO) {
        result->x = 0.0f;
        result->y = 0.0f;
        result->z = 0.0f;
        return true;
    }
    if (flags & FLAG_ROT_RAW_FMT) {
        result->x = rotation.x;
        result->y = rotation.y;
        result->z = rotation.z;
        return true;
    }
    float cosine = math::FSqrt(-(transform.m[2][0] * transform.m[2][0] - 1.0f));
    if (cosine == 0.0f) {
        // With 90 degrees in Y, the other two axes are the same
        result->x = math::Atan2Deg(transform.m[0][2] + transform.m[1][1], transform.m[1][2] + transform.m[0][1]);
        result->y = math::FSelect(transform.m[2][0], -90, 90);
        result->z = math::Atan2Deg(transform.m[0][2] + transform.m[1][1], transform.m[1][2] - transform.m[0][1]);
    } else {
        result->x = math::Atan2Deg(transform.m[2][1], transform.m[2][2]);
        result->y = math::Atan2Deg(-transform.m[2][0], cosine);
        result->z = math::Atan2Deg(transform.m[1][0], transform.m[0][0]);
    }
    return false;
}

void ChrAnmResult::GetTranslate(math::VEC3* result) const {
    if (flags & FLAG_TRANS_ZERO) {
        result->x = 0.0f;
        result->y = 0.0f;
        result->z = 0.0f;
    } else {
        result->x = transform.m[0][3];
        result->y = transform.m[1][3];
        result->z = transform.m[2][3];
    }
}

void ChrAnmResult::GetRotTrans(math::MTX34* result) const {
    if (flags & FLAG_ROT_ZERO) {
        if (flags & FLAG_TRANS_ZERO) {
            math::MTX34Identity(result);
        } else {
            math::MTX34Identity(result);
            result->m[0][3] = transform.m[0][3];
            result->m[1][3] = transform.m[1][3];
            result->m[2][3] = transform.m[2][3];
        }
    } else if (flags & FLAG_TRANS_ZERO) {
        math::MTX34Copy(result, &transform);
        result->m[0][3] = 0.0f;
        result->m[1][3] = 0.0f;
        result->m[2][3] = 0.0f;
    } else {
        math::MTX34Copy(result, &transform);
    }
}

void ChrAnmResult::GetMtx(math::MTX34* result) const {
    GetRotTrans(result);
    if (!(flags & FLAG_SCALE_ONE)) {
        math::MTX34Scale(result, result, &scale);
    }
}

void ChrAnmResult::SetScale(const math::VEC3* value) {
    if (value->x == 1.0f && value->y == 1.0f && value->z == 1.0f) {
        flags |= FLAG_SCALE_ONE | FLAG_SCALE_UNIFORM;
        if (flags & FLAG_ROT_TRANS_ZERO) {
            flags |= FLAG_MTX_IDENT;
        }
    } else {
        flags &= ~(FLAG_MTX_IDENT | FLAG_SCALE_ONE | FLAG_SCALE_UNIFORM);
        if (value->x == value->y && value->y == value->z) {
            flags |= FLAG_SCALE_UNIFORM;
        }
    }
    scale = *value;
}

void ChrAnmResult::SetRotateDeg(const math::VEC3* value) {
    if (value->x == 0.0f && value->y == 0.0f && value->z == 0.0f) {
        u32 newFlags = FLAG_ROT_ZERO;
        if (flags & FLAG_TRANS_ZERO) {
            newFlags |= FLAG_ROT_TRANS_ZERO;
            if (flags & FLAG_SCALE_ONE) {
                newFlags |= FLAG_MTX_IDENT;
            }
        }
        flags |= newFlags;
        transform[0][0] = 1.0f;
        transform[0][1] = 0.0f;
        transform[0][2] = 0.0f;
        transform[1][0] = 0.0f;
        transform[1][1] = 1.0f;
        transform[1][2] = 0.0f;
        transform[2][0] = 0.0f;
        transform[2][1] = 0.0f;
        transform[2][2] = 1.0f;
    } else {
        math::VEC3 translation(transform.m[0][3], transform.m[1][3], transform.m[2][3]);
        math::MTX34RotXYZDeg(&transform, value->x, value->y, value->z);
        transform.m[0][3] = translation.x;
        transform.m[1][3] = translation.y;
        transform.m[2][3] = translation.z;
        rotation = *value;
        flags &= ~(FLAG_ROT_ZERO | FLAG_MTX_IDENT | FLAG_ROT_TRANS_ZERO);
    }
    flags |= FLAG_ROT_RAW_FMT;
}

void ChrAnmResult::SetTranslate(const math::VEC3* value) {
    if (value->x == 0.0f && value->y == 0.0f && value->z == 0.0f) {
        u32 newFlags = FLAG_TRANS_ZERO;
        if (flags & FLAG_ROT_ZERO) {
            newFlags |= FLAG_ROT_TRANS_ZERO;
            if (flags & FLAG_SCALE_ONE) {
                newFlags |= FLAG_MTX_IDENT;
            }
        }
        flags |= newFlags;
    } else {
        flags &= ~(FLAG_TRANS_ZERO | FLAG_MTX_IDENT | FLAG_ROT_TRANS_ZERO);
    }
    transform.m[0][3] = value->x;
    transform.m[1][3] = value->y;
    transform.m[2][3] = value->z;
}

void ChrAnmResult::SetRotTrans(const math::MTX34* value) {
    bool isRotationZero = value->m[0][0] == 1.0f && value->m[0][1] == 0.0f && value->m[0][2] == 0.0f &&
                          value->m[1][0] == 0.0f && value->m[1][1] == 1.0f && value->m[1][2] == 0.0f &&
                          value->m[2][0] == 0.0f && value->m[2][1] == 0.0f && value->m[2][2] == 1.0f;
    bool isTranslationZero = value->m[0][3] == 0.0f && value->m[1][3] == 0.0f && value->m[2][3] == 0.0f;
    if (isRotationZero) {
        if (isTranslationZero) {
            flags |= FLAG_ROT_TRANS_ZERO | FLAG_ROT_ZERO | FLAG_TRANS_ZERO;
            if (flags & FLAG_SCALE_ONE) {
                flags |= FLAG_MTX_IDENT;
            }
        } else {
            flags |= FLAG_ROT_ZERO;
            flags &= ~(FLAG_MTX_IDENT | FLAG_ROT_TRANS_ZERO | FLAG_TRANS_ZERO);
        }
    } else if (isTranslationZero) {
        flags |= FLAG_TRANS_ZERO;
        flags &= ~(FLAG_MTX_IDENT | FLAG_ROT_TRANS_ZERO | FLAG_ROT_ZERO);
    } else {
        flags &= ~(FLAG_MTX_IDENT | FLAG_ROT_TRANS_ZERO | FLAG_ROT_ZERO | FLAG_TRANS_ZERO);
    }
    math::MTX34Copy(&transform, value);
    flags &= ~FLAG_ROT_RAW_FMT;
}

void ChrAnmResult::SetMtx(const math::MTX34* value) {
    math::VEC3 newScale(GetMtx34Scale(*value, 0), GetMtx34Scale(*value, 1), GetMtx34Scale(*value, 2));
    SetScale(&newScale);
    if (flags & FLAG_SCALE_ONE) {
        math::MTX34Copy(&transform, value);
    } else {
        math::VEC3 inverse(math::FInv(newScale.x), math::FInv(newScale.y), math::FInv(newScale.z));
        math::MTX34Scale(&transform, value, &inverse);
    }
    flags &= ~FLAG_ROT_RAW_FMT;
}

} // namespace g3d
} // namespace nw4r
