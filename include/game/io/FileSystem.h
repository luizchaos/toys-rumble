#ifndef GAME_IO_FILESYSTEM_H
#define GAME_IO_FILESYSTEM_H

#include "types.h"
#include <functional>

#include "game/io/CPath.h"

typedef std::tr1::function<void(CPath::Drive, const char*, long, unsigned long)> FileErrorHandler;

// The options of the threads that read and decompress the files
struct FileSystemConfig {
    FileSystemConfig();

    void SetErrorHandler(const FileErrorHandler& handler);

    FileErrorHandler errorHandler;
    int loaderPriority;
    int decoderPriority;
    u32 stackSize; // Of each thread
    bool usesDrives;
};

void InitFileSystem(const FileSystemConfig& config);
// To call at each frame: finishes what the threads did
void UpdateFileSystem();
void ShutdownFileSystem();

#endif
