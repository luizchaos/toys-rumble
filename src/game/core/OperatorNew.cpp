#include <new>
#include <stdlib.h>

extern std::new_handler __new_handler;

void* operator new(size_t size) throw(std::bad_alloc) {
    if (size == 0) {
        size = 4;
    }

    while (true) {
        void* memory = malloc(size);
        if (memory != NULL) {
            return memory;
        }

        if (__new_handler != NULL) {
            __new_handler();
        } else {
            return NULL;
        }
    }
}

void* operator new[](size_t size) throw(std::bad_alloc) {
    return operator new(size);
}

void operator delete(void* memory) throw() {
    if (memory != NULL) {
        free(memory);
    }
}

void operator delete[](void* memory) throw() {
    if (memory != NULL) {
        free(memory);
    }
}
