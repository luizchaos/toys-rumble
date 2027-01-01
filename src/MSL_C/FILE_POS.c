#include <errno.h>
#include <msl_file.h>

long _ftell(FILE* file) {
    int ungetCount = 0;
    long position;
    int i;
    unsigned char* c;
    if ((unsigned char)(file->mode.kind + 0xFF) > 1 || file->state.error) {
        errno = ESPIPE;
        return -1;
    }
    if (file->state.ioState == FILE_NEUTRAL) {
        return file->position;
    }
    position = file->bufferPosition + (file->bufferNext - file->buffer);
    if (file->state.ioState >= FILE_REREADING) {
        ungetCount = file->state.ioState - FILE_REREADING + 1;
        position -= ungetCount;
    }
    if (!file->mode.isBinary) { // The line breaks have two characters in the file
        c = file->buffer;
        i = (file->bufferNext - file->buffer) - ungetCount;
        while (i--) {
            if (*c++ == '\n') {
                position++;
            }
        }
    }
    return position;
}

long ftell(FILE* file) {
    return _ftell(file);
}

int _fseek(FILE* file, fpos_t offset, int mode) {
    if (file->mode.kind != FILE_DISK || file->state.error) {
        errno = ESPIPE;
        return -1;
    }
    if (file->state.ioState == FILE_WRITING) {
        if (__flush_buffer(file, NULL)) {
            file->state.error = 1;
            file->bufferLeft = 0;
            errno = ESPIPE;
            return -1;
        }
    }
    if (mode == SEEK_CUR) {
        mode = SEEK_SET;
        offset += _ftell(file);
    }

    if (mode != SEEK_END && file->mode.ioMode != FILE_READ_WRITE &&
        (file->state.ioState == FILE_READING || file->state.ioState == FILE_REREADING)) {
        if (offset >= file->position || offset < file->bufferPosition) {
            file->state.ioState = FILE_NEUTRAL;
        } else { // The position is in the buffer
            file->bufferNext = file->buffer + (offset - file->bufferPosition);
            file->bufferLeft = file->position - offset;
            file->state.ioState = FILE_READING;
        }
    } else {
        file->state.ioState = FILE_NEUTRAL;
    }

    if (file->state.ioState == FILE_NEUTRAL) {
        if (file->seek) {
            if ((*file->seek)(file->handle, &offset, mode, file->context)) {
                file->state.error = 1;
                file->bufferLeft = 0;
                errno = ESPIPE;
                return -1;
            }
        }
        file->state.eof = 0;
        file->position = offset;
        file->bufferLeft = 0;
    }
    return 0;
}
