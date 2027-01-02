#ifndef NW4R_EF_BASE_H
#define NW4R_EF_BASE_H

#include "nw4r/math.h"
#include "nw4r/ut_list.h"
#include "types.h"

// What all the parts of the particle library share

#define EF_PI 3.1415927f
#define EF_EPSILON 1.192092895e-7f
#define EF_FLOAT_MIN 1.175494350e-38f
#define EF_NAN (-(0.0f / 0.0f))

// A full turn, with some tolerance
#define EF_TURN_MIN 1.917476e-4f
#define EF_TURN_MAX (2 * 3.1414969f)

// 256 steps for each turn
#define EF_INDEX_TO_RADIANS(index) ((index) * (EF_PI / 128.0f))
#define EF_RADIANS_TO_INDEX(radians) ((radians) * (128.0f / EF_PI))

namespace nw4r {
namespace ef {

const int MAX_OBJECTS = 1024; // Of each type
const u32 FORM_PARAMETER_COUNT = 6;

enum Axis {
    AXIS_X,
    AXIS_Y,
    AXIS_Z,
    AXIS_COUNT,
};

enum ColorLayer {
    COLOR_LAYER_0,
    COLOR_LAYER_1,
    COLOR_LAYER_COUNT,
};

enum ColorIndex {
    COLOR_PRIMARY,
    COLOR_SECONDARY,
    COLOR_COUNT,
};

enum TextureLayer {
    TEXTURE_LAYER_1,
    TEXTURE_LAYER_2,
    TEXTURE_LAYER_INDIRECT,
    TEXTURE_LAYER_COUNT,
};

enum EvaluateStatus {
    EVALUATE_WAIT,
    EVALUATE_DONE,
    EVALUATE_STOP,
    EVALUATE_SKIP,
};

typedef u32 ForEachParam;
typedef void (*ForEachFunc)(void* object, ForEachParam param);

inline double FAbs(double x) {
    return __fabs(x);
}

inline float FAbs(float x) {
    return FAbs(static_cast<double>(x));
}

template <typename T> inline T Max(T a, T b) {
    return (a > b) ? a : b;
}

template <typename T> inline const T& Min(const T& a, const T& b) {
    return (b < a) ? b : a;
}

inline u8 RadiansToIndex(float radians) {
    radians = math::FCeil(radians / EF_PI * 128.0f - 0.5f);
    return static_cast<int>(radians) % 256;
}

u16 UtlistToArray(const ut::List* list, void** array, int capacity);

math::VEC3& Rotation2VecY(const math::VEC3& rotation, math::VEC3* result); // Where the Y axis points
void GetDirMtxY(math::MTX34* result, const math::VEC3& direction);         // The Y axis points to `direction`

void MtxGetRotationMtx(const math::MTX34& matrix, math::MTX34* result);
void MtxSetColVec(math::MTX34* matrix, int column, const math::VEC3* v);
math::VEC3* MtxColVec(const math::MTX34* matrix, int column, math::VEC3* result);
void MtxGetRotation(const math::MTX34& matrix, math::VEC3* rotation);
void MtxGetTranslate(const math::MTX34& matrix, math::VEC3* translation);
void MtxGetScale(const math::MTX34& matrix, math::VEC3* scale);

bool Normalize(math::VEC3* result, const math::VEC3* v); // False when it is zero
void _PSSinCosRad(float* sinCos, float angle);           // `sinCos` has the two results
void PSSinCosRad(float* sin, float* cos, float angle);
void PSMTX34RotXYZRad(math::MTX34* result, float x, float y, float z);

// These use a small number in place of the zeros
math::MTX34* MTX34ScaleNonZero(math::MTX34* result, const math::MTX34* matrix, const math::VEC3* scale);
math::MTX34* MTX34ScaleNonZero(math::MTX34* result, const math::VEC3* scale, const math::MTX34* matrix);
math::MTX34* MTX34ScaleInv(math::MTX34* result, const math::MTX34* matrix, const math::VEC3* scale);
float MTXColLen(const math::MTX34* matrix, int column);

class Random {
public:
    void Srand(u32 seed) { seed_ = seed; }

    int Rand() {
        Next();
        return static_cast<int>(seed_ >> 16);
    }

    // From 0 to 1, without the 1
    float RandFloat() {
        Next();
        return static_cast<float>(seed_ >> 16) / 0x10000;
    }

private:
    void Next() { seed_ = seed_ * 0x343FD + 0x269EC3; }

    u32 seed_;
};

// An object of the memory manager
class LinkedObject {
public:
    ut::Link memoryLink;
    u32 id;
};

inline u16 UtlistSize(const ut::List* list) {
    return list->count;
}

// The objects in use, and the ones that nobody uses and wait for the collection
class ActivityList {
public:
    ActivityList() { SetOffset(0); }
    explicit ActivityList(u16 offset) { SetOffset(offset); }

    void SetOffset(u16 offset) {
        ut::List_Init(&active, offset);
        ut::List_Init(&closing, offset);
        activeCount = 0;
    }

    void Initialize() {
        active.first = NULL;
        active.count = 0;
        active.last = NULL;
        closing.first = NULL;
        closing.count = 0;
        closing.last = NULL;
        activeCount = 0;
    }

    u32 GetActiveCount() const { return activeCount; }

    void ToActive(void* object) {
        ut::List_Append(&active, object);
        activeCount++;
    }

    void ToClosing(void* object) {
        ut::List_Remove(&active, object);
        ut::List_Append(&closing, object);
    }

    void ToWait(void*) { activeCount--; }
    void ToFree(void* object) { ut::List_Remove(&closing, object); }

    ut::List active;
    ut::List closing;
    u16 activeCount;
};

// An object that lives until nobody has a reference to it
class ReferencedObject : public LinkedObject {
public:
    enum LifeStatus {
        LIFE_CLOSED,
        LIFE_ACTIVE,
        LIFE_WAIT, // Destroyed, but with references
        LIFE_CLOSING,
    };

    LifeStatus lifeStatus;
    u32 referenceCount;
    ut::Link activityLink;

    virtual void SendClosing() {}
    virtual void DestroyFunc() {}

    void ChangeLifeStatus(LifeStatus status) { lifeStatus = status; }
    LifeStatus GetLifeStatus() const { return lifeStatus; }

    bool Initialize() {
        referenceCount = 0;
        lifeStatus = LIFE_ACTIVE;
        return true;
    }

    void Destroy() {
        DestroyFunc();
        lifeStatus = LIFE_WAIT;
        if (referenceCount == 0) {
            SendClosing();
        }
    }

    u32 Ref() { return referenceCount++; }

    u32 UnRef() {
        if (--referenceCount == 0 && lifeStatus == LIFE_WAIT) {
            SendClosing();
        }
        return referenceCount;
    }
};

// A pointer to an object that the library can delete at any time
class HandleBase {
public:
    HandleBase();
    HandleBase(const HandleBase& other);
    HandleBase(LinkedObject* object);

    HandleBase& operator=(const HandleBase& other);
    HandleBase& operator=(LinkedObject* object);

    bool IsValid() const;
    LinkedObject* GetPtr() const;

private:
    u32 id_;
    LinkedObject* object_;
};

template <typename T> class Handle : public HandleBase {
public:
    Handle() {}

    Handle& operator=(T* object) {
        HandleBase::operator=(object);
        return *this;
    }

    T* GetPtr() const { return static_cast<T*>(HandleBase::GetPtr()); }

    ReferencedObject::LifeStatus GetLifeStatus() const {
        T* object = GetPtr();
        return object == NULL ? ReferencedObject::LIFE_CLOSED : object->GetLifeStatus();
    }
    // Also when it was destroyed, and waits for the references
    bool IsAlive() const {
        ReferencedObject::LifeStatus status = GetLifeStatus();
        return status == ReferencedObject::LIFE_ACTIVE || status == ReferencedObject::LIFE_WAIT;
    }
};

} // namespace ef
} // namespace nw4r

#endif
