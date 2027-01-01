#ifndef MSL_READ_H
#define MSL_READ_H

#include <wchar.h>

// How the functions that read numbers receive the characters of a text

#ifdef __cplusplus
extern "C" {
#endif

typedef enum ReadAction {
    READ_NEXT,
    READ_UNGET,
    READ_IS_AT_END,
} ReadAction;

typedef struct StringReader {
    char* next;
    int isAtEnd;
} StringReader;

typedef struct WideStringReader {
    wchar_t* next;
    int isAtEnd;
} WideStringReader;

int __StringRead(void* reader, int c, int action);
unsigned short __wStringRead(void* reader, unsigned short c, int action);

#ifdef __cplusplus
}
#endif

#endif
