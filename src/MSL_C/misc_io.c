#include <msl_file.h>

void __stdio_atexit(void) {
    __stdio_exit = __close_all;
}
