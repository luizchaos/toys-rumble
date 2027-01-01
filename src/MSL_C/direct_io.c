#include <msl_file.h>
#include <string.h>

size_t __fwrite(const void* data, size_t size, size_t count, FILE* file) {
    unsigned char* src;
    size_t chunk;
    size_t left;
    size_t written;
    int error;
    int isBuffered;

    if (fwide(file, 0) == 0) {
        fwide(file, -1);
    }
    left = size * count;
    if (left == 0 || file->state.error || file->mode.kind == FILE_CLOSED) {
        return 0;
    }
    if (file->mode.kind == FILE_CONSOLE) {
        __stdio_atexit();
    }
    isBuffered = !file->mode.isBinary || file->mode.bufferMode == _IOFBF || file->mode.bufferMode == _IOLBF;

    if (file->state.ioState == FILE_NEUTRAL && (file->mode.ioMode & FILE_WRITE)) {
        if (file->mode.ioMode & FILE_APPEND) {
            if (_fseek(file, 0, SEEK_END)) {
                return 0;
            }
        }
        file->state.ioState = FILE_WRITING;
        __prep_buffer(file);
    }
    if (file->state.ioState != FILE_WRITING) {
        file->state.error = 1;
        file->bufferLeft = 0;
        return 0;
    }

    src = (unsigned char*)data;
    written = 0;
    if (left && (file->bufferNext != file->buffer || isBuffered)) {
        file->bufferLeft = file->bufferSize - (file->bufferNext - file->buffer);
        do {
            unsigned char* newline = 0;
            chunk = file->bufferLeft;
            if (chunk > left) {
                chunk = left;
            }
            if (file->mode.bufferMode == _IOLBF && chunk) {
                if ((newline = (unsigned char*)__memrchr(src, '\n', chunk)) != 0) {
                    chunk = newline + 1 - src;
                }
            }
            if (chunk != 0) {
                memcpy(file->bufferNext, src, chunk);
                src += chunk;
                left -= chunk;
                file->bufferNext += chunk;
                file->bufferLeft -= chunk;
            }
            if (file->bufferLeft == 0 || newline != 0 || file->mode.bufferMode == _IONBF) {
                error = __flush_buffer(file, 0);
                if (error != 0) {
                    file->state.error = 1;
                    file->bufferLeft = 0;
                    left = 0;
                    break;
                }
            }
            written += chunk;
        } while (left && isBuffered);
    }

    // Without a buffer, the data itself is the buffer
    if (left && isBuffered == 0) {
        unsigned char* savedBuffer = file->buffer;
        size_t savedSize = file->bufferSize;
        file->buffer = src;
        file->bufferSize = left;
        file->bufferNext = src + left;
        if (__flush_buffer(file, &chunk) != 0) {
            file->state.error = 1;
            file->bufferLeft = 0;
        } else {
            written += chunk;
        }
        file->buffer = savedBuffer;
        file->bufferSize = savedSize;
        __prep_buffer(file);
        file->bufferLeft = 0;
    }
    if (file->mode.bufferMode != _IOFBF) {
        file->bufferLeft = 0;
    }
    return written / size;
}
