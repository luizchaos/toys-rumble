#include <msl_file.h>
#include <stdlib.h>

int fclose(FILE* file) {
    int flushError;
    int closeError;
    if (file == NULL) {
        return EOF;
    }
    if (file->mode.kind == FILE_CLOSED) {
        return 0;
    }
    flushError = fflush(file);
    closeError = (*file->close)(file->handle);
    file->mode.kind = FILE_CLOSED;
    file->handle = 0;
    if (file->state.ownsBuffer) {
        free(file->buffer);
    }
    return (flushError || closeError) ? EOF : 0;
}

int fflush(FILE* file) {
    int position;
    if (file == NULL) {
        return __flush_all();
    }
    if (file->state.error || file->mode.kind == FILE_CLOSED) {
        return EOF;
    }
    if (file->mode.ioMode == FILE_READ) {
        return 0;
    }
    if (file->state.ioState >= FILE_REREADING) {
        file->state.ioState = FILE_READING;
    }
    if (file->state.ioState == FILE_READING) {
        file->bufferLeft = 0;
    }
    if (file->state.ioState != FILE_WRITING) {
        file->state.ioState = FILE_NEUTRAL;
        return 0;
    }

    if (file->mode.kind != FILE_DISK) {
        position = 0;
    } else {
        position = ftell(file);
    }
    if (__flush_buffer(file, NULL)) {
        file->state.error = 1;
        file->bufferLeft = 0;
        return EOF;
    }
    file->state.ioState = FILE_NEUTRAL;
    file->position = position;
    file->bufferLeft = 0;
    return 0;
}
