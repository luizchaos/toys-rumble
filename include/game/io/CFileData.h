#ifndef GAME_IO_CFILEDATA_H
#define GAME_IO_CFILEDATA_H

#include "types.h"
#include <memory>

#define FILE_FLAG_OPTIONAL 0x2000 // LoadResourceFile adds it
#define FILE_FLAG_TOP_DOWN 0x4000 // Allocates from the end of the heap

// A file in memory, or on its way there
class CFileData {
public:
    CFileData();
    ~CFileData();

    bool IsLoaded() const { return !loading_ && data_ != NULL; }
    void* GetData() const { return data_; }
    u32 GetSize() const { return size_; }

    void Wait();                  // Stops the whole game until the file is in memory
    void WaitFor(int background); // With `background`, the other fibers run while it waits

private:
    u32 flags_;
    u32 path_[3]; // A std::string
    u32 size_;
    std::tr1::shared_ptr<char> buffer_;
    void* data_;
    std::tr1::shared_ptr<CFileData> archive_;
    volatile bool loading_;
    int error_;
};

// With `background`, returns before the file is in memory
std::tr1::shared_ptr<CFileData> LoadResourceFile(const char* path, u32 flags, int background);

// The same as LoadResourceFile
std::tr1::shared_ptr<CFileData> LoadFile(const char* path, u32 flags, int background);

// Only the first step, to start several files before waiting for them
std::tr1::shared_ptr<CFileData> OpenFile(const char* path, u32 flags);

#endif
