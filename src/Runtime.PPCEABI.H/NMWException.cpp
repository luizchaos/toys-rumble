#include "Runtime/NMWException.h"
#include "Runtime/arrays.h"
#include "stdlib.h"
#include <exception>
#include <new>

namespace std {

static void defaultTerminate() {
    abort();
}

static terminate_handler sTerminate = defaultTerminate;

static void defaultUnexpected() {
    terminate();
}

static unexpected_handler sUnexpected = defaultUnexpected;

terminate_handler set_terminate(terminate_handler handler) {
    terminate_handler old = sTerminate;
    sTerminate = handler;
    return old;
}

void terminate() {
    sTerminate();
}

unexpected_handler set_unexpected(unexpected_handler handler) {
    unexpected_handler old = sUnexpected;
    sUnexpected = handler;
    return old;
}

void unexpected() {
    sUnexpected();
}

} // namespace std

// The names of the classes are "!class!offset!" for the class and for each one of its bases. In the pointers to them the
// first `!` is a `*`.
char __throw_catch_compare(const char* thrownType, const char* catchType, long* offset) {
    const char* thrown;
    const char* wanted;
    *offset = 0;
    if ((wanted = catchType) == 0) { // catch (...)
        return true;
    }
    thrown = thrownType;
    if (*wanted == 'P') { // A `void*` receives any pointer
        wanted++;
        if (*wanted == 'C') {
            wanted++;
        }
        if (*wanted == 'V') {
            wanted++;
        }
        if (*wanted == 'v') {
            if (*thrown == 'P' || *thrown == '*') {
                return true;
            }
        }
        wanted = catchType;
    }

    switch (*thrown) {
    case '*':
    case '!':
        if (*thrown++ != *wanted++) {
            return false;
        }
        for (;;) {
            if (*thrown == *wanted++) {
                if (*thrown++ == '!') {
                    long value;
                    for (value = 0; *thrown != '!';) {
                        value = value * 10 + *thrown++ - '0';
                    }
                    *offset = value;
                    return true;
                }
            } else { // Goes to the next base
                while (*thrown++ != '!') {
                }
                while (*thrown++ != '!') {
                }
                if (*thrown == 0) {
                    return false;
                }
                wanted = catchType + 1;
            }
        }
        return false;
    }

    // Each level can gain `const` and `volatile`, but not lose them
    while ((*thrown == 'P' || *thrown == 'R') && *thrown == *wanted) {
        thrown++;
        wanted++;
        if (*wanted == 'C') {
            if (*thrown == 'C') {
                thrown++;
            }
            wanted++;
        }
        if (*thrown == 'C') {
            return false;
        }
        if (*wanted == 'V') {
            if (*thrown == 'V') {
                thrown++;
            }
            wanted++;
        }
        if (*thrown == 'V') {
            return false;
        }
    }
    for (; *thrown == *wanted; thrown++, wanted++) {
        if (*thrown == 0) {
            return true;
        }
    }
    return false;
}

// Destroys the objects that are ready when the constructor of the next one throws an exception
class __partial_array_destructor {
private:
    void* mArray;
    size_t mSize;
    size_t mCount;
    ObjectFunc mDestructor;

public:
    size_t mReadyCount;

    __partial_array_destructor(void* array, size_t size, size_t count, ObjectFunc destructor) {
        mArray = array;
        mSize = size;
        mCount = count;
        mDestructor = destructor;
        mReadyCount = mCount;
    }

    ~__partial_array_destructor() {
        char* object;
        if (mReadyCount < mCount && mDestructor) {
            for (object = (char*)mArray + mSize * mReadyCount; mReadyCount > 0; mReadyCount--) {
                object -= mSize;
                DESTROY(mDestructor, object);
            }
        }
    }
};

// The size and the count go before the array
#define ARRAY_HEADER_SIZE 16

void* __construct_new_array(void* memory, ObjectFunc constructor, ObjectFunc destructor, size_t size, size_t count) {
    char* array;
    if ((array = (char*)memory) != 0) {
        size_t* header = (size_t*)array;
        header[0] = size;
        header[1] = count;
        array += ARRAY_HEADER_SIZE;
        if (constructor) {
            __partial_array_destructor guard(array, size, count, destructor);
            char* object;
            for (guard.mReadyCount = 0, object = array; guard.mReadyCount < count;
                 guard.mReadyCount++, object += size) {
                CONSTRUCT(constructor, object);
            }
        }
    }
    return array;
}

void __construct_array(void* array, ObjectFunc constructor, ObjectFunc destructor, size_t size, size_t count) {
    __partial_array_destructor guard(array, size, count, destructor);
    char* object;
    for (guard.mReadyCount = 0, object = (char*)array; guard.mReadyCount < count; guard.mReadyCount++, object += size) {
        CONSTRUCT(constructor, object);
    }
}

void __destroy_arr(void* array, ObjectFunc destructor, size_t size, size_t count) {
    char* object;
    for (object = (char*)array + size * count; count > 0; count--) {
        object -= size;
        DESTROY(destructor, object);
    }
}

void __destroy_new_array(void* array, ObjectFunc destructor) {
    if (array) {
        if (destructor) {
            size_t i;
            size_t count;
            size_t size;
            char* object;
            size = *(size_t*)((char*)array - ARRAY_HEADER_SIZE);
            count = ((size_t*)((char*)array - ARRAY_HEADER_SIZE))[1];
            object = (char*)array + size * count;
            for (i = 0; i < count; i++) {
                object -= size;
                DESTROY(destructor, object);
            }
        }
        ::operator delete[]((char*)array - ARRAY_HEADER_SIZE);
    }
}
