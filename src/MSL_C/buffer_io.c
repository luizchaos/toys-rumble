#include <msl_file.h>

void __prep_buffer(FILE* file) {
    file->bufferNext = file->buffer;
    file->bufferLeft = file->bufferSize;
    file->bufferLeft = file->bufferLeft - (file->position & file->bufferAlignment);
    file->bufferPosition = file->position;
}

int __flush_buffer(FILE* file, size_t* written) {
    size_t size;
    int error;
    size = file->bufferNext - file->buffer;
    if (size) {
        file->bufferLeft = size;
        error = file->write(file->handle, file->buffer, &file->bufferLeft, file->context);
        if (written) {
            *written = file->bufferLeft;
        }
        if (error) {
            return error;
        }
        file->position += file->bufferLeft;
    }
    file->bufferNext = file->buffer;
    file->bufferLeft = file->bufferSize;
    file->bufferLeft = file->bufferLeft - (file->position & file->bufferAlignment);
    file->bufferPosition = file->position;
    return 0;
}
