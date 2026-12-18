#include "Runtime/NMWException.h"
#include "Runtime/global_destructor_chain.h"

extern "C" {
void __init_cpp_exceptions(void);
void __fini_cpp_exceptions(void);
}

static int fragmentID = -2;

static inline char* GetR2(void) {
    register char* toc;
    asm { mr toc, r2 }
    return toc;
}

extern "C" void __init_cpp_exceptions(void) {
    if (fragmentID == -2) {
        fragmentID = __register_fragment(_eti_init_info, GetR2());
    }
}

extern "C" void __fini_cpp_exceptions(void) {
    if (fragmentID != -2) {
        __unregister_fragment(fragmentID);
        fragmentID = -2;
    }
}

#pragma section ".ctors$10"
#pragma section ".dtors$10"
#pragma section ".dtors$15"

#pragma force_active on
extern "C" {
__declspec(section ".ctors$10") extern void* const __init_cpp_exceptions_reference = __init_cpp_exceptions;
__declspec(section ".dtors$10") extern void* const __destroy_global_chain_reference = __destroy_global_chain;
__declspec(section ".dtors$15") extern void* const __fini_cpp_exceptions_reference = __fini_cpp_exceptions;
}
#pragma force_active reset
