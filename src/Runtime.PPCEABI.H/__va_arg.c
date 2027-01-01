#include "stdarg.h"

typedef enum ArgumentType {
    ARGUMENT_POINTER, // The argument is in memory, and its address is in the list
    ARGUMENT_WORD,
    ARGUMENT_DOUBLE_WORD,
    ARGUMENT_REAL,
} ArgumentType;

#define REGISTER_COUNT 8
#define ALIGN(address, amount) (((unsigned int)(address) + ((amount)-1)) & ~((amount)-1))

// The address of the next argument: first in the saved registers, and then in the stack
void* __va_arg(va_list args, int type) {
    char* address;
    char* used = &args->gpr;
    int index = args->gpr;
    int maxIndex = REGISTER_COUNT;
    int size = 4;
    int increment = 1;
    int padding = 0;
    int offset = 0;
    int registerSize = 4;

    if (type == ARGUMENT_REAL) {
        used = &args->fpr;
        index = args->fpr;
        size = 8;
        offset = 32;
        registerSize = 8;
    }
    if (type == ARGUMENT_DOUBLE_WORD) { // Starts in an even register
        size = 8;
        maxIndex = maxIndex - 1;
        if (index & 1) {
            padding = 1;
        }
        increment = 2;
    }

    if (index < maxIndex) {
        index += padding;
        address = args->reg_save_area + offset + index * registerSize;
        *used = index + increment;
    } else {
        *used = REGISTER_COUNT;
        address = args->input_arg_area;
        address = (char*)ALIGN(address, size);
        args->input_arg_area = address + size;
    }
    if (type == ARGUMENT_POINTER) {
        address = *(char**)address;
    }
    return address;
}
