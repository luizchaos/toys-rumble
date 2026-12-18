#ifndef RUNTIME_GLOBAL_DESTRUCTOR_CHAIN_H
#define RUNTIME_GLOBAL_DESTRUCTOR_CHAIN_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct DestructorChain {
    struct DestructorChain* next;
    void* destructor;
    void* object;
} DestructorChain;

extern DestructorChain* __global_destructor_chain;

void* __register_global_object(void* object, void* destructor, void* regmem);
void __destroy_global_chain(void);

#ifdef __cplusplus
}
#endif

#endif
