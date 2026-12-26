#ifndef GAME_IO_CFILEDATA_H
#define GAME_IO_CFILEDATA_H

#include "types.h"
#include <list>
#include <memory>
#include <string>

#define FILE_FLAG_OPTIONAL 0x2000 // LoadResourceFile adds it
#define FILE_FLAG_TOP_DOWN 0x4000 // Allocates from the end of the heap

// A file in memory, or on its way there
class CFileData {
public:
    CFileData();
    ~CFileData();

    bool IsLoaded() const { return !loading_ && data_ != NULL; }
    const std::string& GetPath() const { return path_; }
    void* GetData() const { return data_; }
    u32 GetSize() const { return size_; }

    void Wait();                  // Stops the whole game until the file is in memory
    void WaitFor(int background); // With `background`, the other fibers run while it waits

private:
    u32 flags_;
    std::string path_;
    u32 size_;
    std::tr1::shared_ptr<char> buffer_;
    void* data_;
    std::tr1::shared_ptr<CFileData> archive_;
    volatile bool loading_;
    int error_;
};

// With `background`, returns before the file is in memory
std::tr1::shared_ptr<CFileData> CreateFileData(const char* path, u32 flags, int background);
// The same, for a file that can be missing
std::tr1::shared_ptr<CFileData> LoadResourceFile(const char* path, u32 flags, int background);

// The same as LoadResourceFile
std::tr1::shared_ptr<CFileData> LoadFile(const char* path, u32 flags, int background);

// Only the first step, to start several files before waiting for them
std::tr1::shared_ptr<CFileData> OpenFile(const char* path, u32 flags);

typedef std::list<std::tr1::shared_ptr<CFileData> > FileList;
class LoadedFileData : public FileList {};

struct FileRequest {
    const char* path;
    u32 flags;
};

std::tr1::shared_ptr<FileList> LoadFiles(const FileRequest* requests, u32 count, int background);

#endif
