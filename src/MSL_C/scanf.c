#include <msl_read.h>

int __StringRead(void* data, int c, int action) {
    char next;
    StringReader* reader = (StringReader*)data;
    switch (action) {
    case READ_NEXT:
        next = *(reader->next);
        if (next == '\0') {
            reader->isAtEnd = 1;
            return -1;
        } else {
            reader->next++;
            return (unsigned char)next;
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
