#ifndef NW4R_SND_VOICE_H
#define NW4R_SND_VOICE_H

#include <new>

#include "nw4r/snd.h"
#include "revolution/ax.h"

// The parts of a voice of the sound library

namespace nw4r {
namespace snd {
namespace detail {

// Changes the frequencies of a voice, like a wall between the listener and the sound
class BiquadFilterCallback {
public:
    struct BiquadCoef {
        u16 b0;
        u16 b1;
        u16 b2;
        u16 a1;
        u16 a2;
    };

    virtual ~BiquadFilterCallback() {}
    virtual void GetCoef(int type, float value, BiquadCoef* result) const = 0; // `value` from 0 to 1
};

// The filters of the library, with tables. The low frequencies pass.
class BiquadFilterLpf : public BiquadFilterCallback {
public:
    virtual void GetCoef(int type, float value, BiquadCoef* result) const;

private:
    static const int TABLE_SIZE = 112;
    static const BiquadCoef sTable[TABLE_SIZE];
};

// The high frequencies pass
class BiquadFilterHpf : public BiquadFilterCallback {
public:
    virtual void GetCoef(int type, float value, BiquadCoef* result) const;

private:
    static const int TABLE_SIZE = 97;
    static const BiquadCoef sTable[TABLE_SIZE];
};

// The frequencies around one pass, in Hz
class BiquadFilterBpf512 : public BiquadFilterCallback {
public:
    virtual void GetCoef(int type, float value, BiquadCoef* result) const;

private:
    static const int TABLE_SIZE = 122;
    static const BiquadCoef sTable[TABLE_SIZE];
};

class BiquadFilterBpf1024 : public BiquadFilterCallback {
public:
    virtual void GetCoef(int type, float value, BiquadCoef* result) const;

private:
    static const int TABLE_SIZE = 93;
    static const BiquadCoef sTable[TABLE_SIZE];
};

class BiquadFilterBpf2048 : public BiquadFilterCallback {
public:
    virtual void GetCoef(int type, float value, BiquadCoef* result) const;

private:
    static const int TABLE_SIZE = 93;
    static const BiquadCoef sTable[TABLE_SIZE];
};

// The volume of a note from its start to its end, in decibels. The settings go from 0 to 127.
class EnvGenerator {
public:
    enum Status {
        STATUS_ATTACK,
        STATUS_HOLD,
        STATUS_DECAY,
        STATUS_SUSTAIN,
        STATUS_RELEASE,
    };

    EnvGenerator();

    void Init(float decibels = VOLUME_INIT);
    void Reset(float decibels = VOLUME_INIT);
    float GetValue() const;
    void Update(int milliseconds);

    Status GetStatus() const { return status_; }
    void SetStatus(Status status) { status_ = status; }

    void SetAttack(int attack);
    void SetHold(int hold);
    void SetDecay(int decay);
    void SetSustain(int sustain);
    void SetRelease(int release);

private:
    static const int TABLE_SIZE = 128;
    static const volatile float VOLUME_INIT;

    float CalcRelease(int release);
    s16 CalcDecibelSquare(int scale);

    Status status_;
    float value_; // In tenths
    float decay_;
    float release_;
    float attack_;
    u8 sustain_;
    u16 hold_;
    u16 holdCounter_;

    static const s16 sDecibelTable[TABLE_SIZE];
};

struct LfoParam {
    LfoParam() { Init(); }

    void Init();

    float depth;
    float speed;
    u32 delay;
    u8 range;
    u8 padding[3];
};

// A slow wave for the volume, the pitch or the pan of a note
class Lfo {
public:
    Lfo() : delayCounter_(0), counter_(0.0f) {}

    LfoParam& GetParam() { return param_; }
    void SetParam(const LfoParam& param) { param_ = param; }

    void Reset();
    void Update(int milliseconds);
    float GetValue() const;

private:
    static const int TABLE_SIZE = 32; // A quarter of the wave

    static s8 GetSinIdx(int index);

    LfoParam param_;
    u32 delayCounter_;
    float counter_;
};

// Blocks of the same size in a list of free ones
class PoolImpl {
public:
    PoolImpl() : next_(NULL) {}

protected:
    u32 CreateImpl(void* memory, u32 size, u32 blockSize); // Returns how many blocks
    void DestroyImpl(void* memory, u32 size);
    int CountImpl() const;
    void* AllocImpl();
    void FreeImpl(void* block);

private:
    PoolImpl* next_;
};

// A pool that constructs and destroys the objects
template <typename T> class InstancePool : private PoolImpl {
public:
    u32 Create(void* memory, u32 size) { return CreateImpl(memory, size, sizeof(T)); }
    void Destroy(void* memory, u32 size) { DestroyImpl(memory, size); }
    int Count() const { return CountImpl(); }

    T* Alloc() {
        void* memory = AllocImpl();
        if (memory == NULL) {
            return NULL;
        }
        return new (memory) T;
    }
    void Free(T* object) {
        if (object != NULL) {
            object->~T();
            FreeImpl(object);
        }
    }
};

template <typename T> class MemoryPool : private PoolImpl {
public:
    u32 Create(void* memory, u32 size) { return CreateImpl(memory, size, sizeof(T)); }
    void Destroy(void* memory, u32 size) { DestroyImpl(memory, size); }
    int Count() const { return CountImpl(); }

    T* Alloc() { return static_cast<T*>(AllocImpl()); }
    void Free(T* object) { FreeImpl(object); }
};

// Decodes the next sample of a sound
s16 DecodeDspAdpcm(AXPBADPCM* state, u8 bits);

} // namespace detail
} // namespace snd
} // namespace nw4r

#endif
