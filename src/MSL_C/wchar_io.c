#include <msl_file.h>

int fwide(FILE* file, int mode) {
    int orientation;
    int result;
    if (file == NULL || file->mode.kind == FILE_CLOSED) {
        return 0;
    }
    orientation = file->mode.orientation;
    switch (orientation) {
    case FILE_UNORIENTED:
        if (mode > 0) {
            file->mode.orientation = FILE_WIDE_ORIENTED;
        } else if (mode < 0) {
            file->mode.orientation = FILE_CHAR_ORIENTED;
        }
        result = mode;
        break;
    case FILE_WIDE_ORIENTED:
        result = 1;
        break;
    case FILE_CHAR_ORIENTED:
        result = -1;
        break;
    }
    return result;
}
