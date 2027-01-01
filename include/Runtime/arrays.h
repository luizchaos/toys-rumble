#ifndef RUNTIME_ARRAYS_H
#define RUNTIME_ARRAYS_H

#include <stddef.h>

// The compiler calls these functions to construct and destroy arrays of objects

#ifdef __cplusplus
extern "C" {
#endif

// Constructors and destructors also receive a number: 1 constructs the virtual bases, and -1 destroys them
typedef void* ObjectFunc;

#define CONSTRUCT(constructor, object) (((void (*)(void*, int))(constructor))((object), 1))
#define DESTROY(destructor, object) (((void (*)(void*, int))(destructor))((object), -1))
#define DESTROY_BASE(destructor, object) (((void (*)(void*, int))(destructor))((object), 0))

void* __construct_new_array(void* memory, ObjectFunc constructor, ObjectFunc destructor, size_t size, size_t count);
void __construct_array(void* array, ObjectFunc constructor, ObjectFunc destructor, size_t size, size_t count);
void __destroy_arr(void* array, ObjectFunc destructor, size_t size, size_t count);
void __destroy_new_array(void* array, ObjectFunc destructor);

#ifdef __cplusplus
}
#endif

#endif
