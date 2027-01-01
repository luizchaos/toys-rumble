#include <msl_file.h>
#include <stdlib.h>

#define CONSOLE_BUFFER_SIZE 256

static unsigned char stdinBuffer[CONSOLE_BUFFER_SIZE];
static unsigned char stdoutBuffer[CONSOLE_BUFFER_SIZE];
static unsigned char stderrBuffer[CONSOLE_BUFFER_SIZE];

FILE __files[4] = {
    {
        0,
        {FILE_MUST_EXIST, FILE_READ, _IOLBF, FILE_CONSOLE, FILE_UNORIENTED, 0},
        {FILE_NEUTRAL, 0, 0, 0},
        0,
        0,
        0,
        {0, 0},
        {0, 0},
        0,
        stdinBuffer,
        CONSOLE_BUFFER_SIZE,
        stdinBuffer,
        0,
        0,
        0,
        0,
        NULL,
        __read_console,
        __write_console,
        __close_console,
        NULL,
        &__files[1],
    },
    {
        1,
        {FILE_MUST_EXIST, FILE_WRITE, _IOLBF, FILE_CONSOLE, FILE_UNORIENTED, 0},
        {FILE_NEUTRAL, 0, 0, 0},
        0,
        0,
        0,
        {0, 0},
        {0, 0},
        0,
        stdoutBuffer,
        CONSOLE_BUFFER_SIZE,
        stdoutBuffer,
        0,
        0,
        0,
        0,
        NULL,
        __read_console,
        __write_console,
        __close_console,
        NULL,
        &__files[2],
    },
    {
        2,
        {FILE_MUST_EXIST, FILE_WRITE, _IONBF, FILE_CONSOLE, FILE_UNORIENTED, 0},
        {FILE_NEUTRAL, 0, 0, 0},
        0,
        0,
        0,
        {0, 0},
        {0, 0},
        0,
        stderrBuffer,
        CONSOLE_BUFFER_SIZE,
        stderrBuffer,
        0,
        0,
        0,
        0,
        NULL,
        __read_console,
        __write_console,
        __close_console,
        NULL,
        &__files[3],
    },
};

void __close_all(void) {
    FILE* file = &__files[0];
    FILE* last;
    while (file) {
        if (file->mode.kind != FILE_CLOSED) {
            fclose(file);
        }
        last = file;
        file = file->next;
        if (last->isDynamic) {
            free(last);
        } else {
            last->mode.kind = FILE_UNAVAILABLE;
            if (file != NULL && file->isDynamic) {
                last->next = NULL;
            }
        }
    }
}

unsigned int __flush_all(void) {
    unsigned int result = 0;
    FILE* file = &__files[0];
    while (file) {
        if (file->mode.kind && fflush(file)) {
            result = -1;
        }
        file = file->next;
    }
    return result;
}
