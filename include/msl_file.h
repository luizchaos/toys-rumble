#ifndef MSL_FILE_H
#define MSL_FILE_H

#include <stddef.h>

// The files of the C library. The game only has the three of the console.

#ifdef __cplusplus
extern "C" {
#else
typedef unsigned short wchar_t;
#endif

typedef unsigned long FileHandle;
typedef unsigned long fpos_t;

enum { UNGETC_COUNT = 2 };

enum FileKind {
    FILE_CLOSED,
    FILE_DISK,
    FILE_CONSOLE,
    FILE_UNAVAILABLE,
};

enum FileOpenMode {
    FILE_MUST_EXIST,
    FILE_CREATE_IF_NECESSARY,
    FILE_CREATE_OR_TRUNCATE,
};

enum FileOrientation {
    FILE_UNORIENTED,
    FILE_CHAR_ORIENTED,
    FILE_WIDE_ORIENTED,
};

enum FileIoMode {
    FILE_READ = 1,
    FILE_WRITE = 2,
    FILE_READ_WRITE = 3,
    FILE_APPEND = 4,
};

enum FileIoState {
    FILE_NEUTRAL,
    FILE_WRITING,
    FILE_READING,
    FILE_REREADING, // From here on, how many characters were put back
};

typedef struct FileMode {
    unsigned long openMode : 2;
    unsigned long ioMode : 3;
    unsigned long bufferMode : 2;
    unsigned long kind : 3;
    unsigned long orientation : 2;
    unsigned long isBinary : 1;
} FileMode;

typedef struct FileState {
    unsigned long ioState : 3;
    unsigned long ownsBuffer : 1;
    unsigned char eof;
    unsigned char error;
} FileState;

typedef int (*FileSeekProc)(FileHandle handle, fpos_t* position, int mode, void* context);
typedef int (*FileIoProc)(FileHandle handle, unsigned char* buffer, size_t* count, void* context);
typedef int (*FileCloseProc)(FileHandle handle);

typedef struct FILE {
    FileHandle handle;
    FileMode mode;
    FileState state;
    unsigned char isDynamic;
    unsigned char charBuffer;
    unsigned char charBufferOverflow;
    unsigned char ungetcBuffer[UNGETC_COUNT];
    wchar_t ungetwcBuffer[UNGETC_COUNT];
    unsigned long position;
    unsigned char* buffer;
    unsigned long bufferSize;
    unsigned char* bufferNext;
    unsigned long bufferLeft;
    unsigned long bufferAlignment;
    unsigned long savedBufferLeft;
    unsigned long bufferPosition;
    FileSeekProc seek;
    FileIoProc read;
    FileIoProc write;
    FileCloseProc close;
    void* context;
    struct FILE* next;
} FILE;

#define EOF -1

#define _IONBF 0
#define _IOLBF 1
#define _IOFBF 2

#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2

extern FILE __files[];

#define stdin (&__files[0])
#define stdout (&__files[1])
#define stderr (&__files[2])

int fclose(FILE* file);
int fflush(FILE* file);
long ftell(FILE* file);
long _ftell(FILE* file);
int _fseek(FILE* file, fpos_t offset, int mode);
int fwide(FILE* file, int mode);
size_t __fwrite(const void* data, size_t size, size_t count, FILE* file);

void __prep_buffer(FILE* file);
int __flush_buffer(FILE* file, size_t* written);

void __close_all(void);
unsigned int __flush_all(void);

// What `exit` calls to close the files
extern void (*__stdio_exit)(void);
void __stdio_atexit(void);

int __read_console(FileHandle handle, unsigned char* buffer, size_t* count, void* context);
int __write_console(FileHandle handle, unsigned char* buffer, size_t* count, void* context);
int __close_console(FileHandle handle);

#ifdef __cplusplus
}
#endif

#endif
