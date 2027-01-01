#include <msl_read.h>

unsigned short __wStringRead(void* data, unsigned short c, int action) {
    wchar_t next;
    WideStringReader* reader = (WideStringReader*)data;
    switch (action) {
    case READ_NEXT:
        next = *reader->next;
        if (next == 0) {
            reader->isAtEnd = 1;
            return 0xFFFF;
        } else {
            reader->next++;
            return next;
        }
    case READ_UNGET:
        if (!reader->isAtEnd) {
            reader->next--;
        } else {
            reader->isAtEnd = 0;
        }
        return c;
    case READ_IS_AT_END:
        return reader->isAtEnd;
    }
    return 0;
}
