#include "Runtime/global_destructor_chain.h"

typedef void (*DestructorFunc)(void* object, short flag);

DestructorChain* __global_destructor_chain;

void* __register_global_object(void* object, void* destructor, void* regmem) {
    DestructorChain* link = (DestructorChain*)regmem;
    link->next = __global_destructor_chain;
    link->destructor = destructor;
    link->object = object;
    __global_destructor_chain = link;
    return object;
}

void __destroy_global_chain(void) {
    DestructorChain* link;
    while ((link = __global_destructor_chain) != 0) {
        __global_destructor_chain = link->next;
        ((DestructorFunc)link->destructor)(link->object, -1);
    }
}
