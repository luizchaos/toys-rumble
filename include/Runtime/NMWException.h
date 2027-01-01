#ifndef RUNTIME_NMWEXCEPTION_H
#define RUNTIME_NMWEXCEPTION_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct __eti_init_info {
    void* eti_start;
    void* eti_end;
    void* code_start;
    unsigned long code_size;
} __eti_init_info;

extern __eti_init_info _eti_init_info[];

// The object that a `catch` receives
typedef struct CatchInfo {
    void* object;
    void* type;
    void* destructor;
    void* subobject;
    long pointerCopy;
    void* stackTop;
} CatchInfo;

void __throw(char* type, void* object, void* destructor);
void __end__catch(CatchInfo* info);
void __unexpected(CatchInfo* info);

// If a `catch` of `catchType` receives a `thrownType`. They are mangled names. The offset is the one of the base class.
char __throw_catch_compare(const char* thrownType, const char* catchType, long* offset);

int __register_fragment(struct __eti_init_info* info, char* TOC);
void __unregister_fragment(int fragmentID);

#ifdef __cplusplus
}
#endif

#endif
