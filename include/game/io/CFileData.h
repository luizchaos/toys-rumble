#ifndef GAME_IO_CFILEDATA_H
#define GAME_IO_CFILEDATA_H

#include "types.h"
#include <list>
#include <memory>
#include <string>

#include "game/io/CPath.h"

#define FILE_FLAG_DEVICE_MASK 0x3FF // Of CPath
#define FILE_FLAG_TYPE_MASK 0xC00
#define FILE_FLAG_RESOURCE 0x400 // Of the graphics processor
#define FILE_FLAG_BOUND_RESOURCE 0x800
#define FILE_FLAG_RAW 0x1000 // Not a resource
#define FILE_FLAG_OPTIONAL 0x2000 // LoadResourceFile adds it
#define FILE_FLAG_TOP_DOWN 0x4000 // Allocates from the end of the heap
#define FILE_FLAG_CAN_LACK_MEMORY 0x8000
#define FILE_FLAG_CAN_BE_EMPTY 0x10000
#define FILE_FLAG_MEMORY_MASK 0x60000 // Without these flags, the file goes to MEM2
#define FILE_FLAG_MEM1 0x20000
#define FILE_FLAG_MEM2_FIRST 0x40000
#define FILE_FLAG_MEM1_FIRST 0x60000

// A file in memory, or on its way there
class CFileData {
public:
    class CWorker;

    CFileData();
    ~CFileData();

    bool IsLoaded() const { return !loading_ && data_ != NULL; }
    const std::string& GetPath() const { return path_; }
    void* GetData() const { return data_; }
    u32 GetSize() const { return size_; }
    long GetError() const { return error_; }

    // These return false after an error
    bool Wait();                  // Stops the whole game until the file is in memory
    bool WaitFor(int background); // With `background`, the other fibers run while it waits

private:
    friend std::tr1::shared_ptr<CFileData> OpenFile(const CPath& path, u32 flags, long& error);

    bool HasBuffer() const;
    bool OpenArchiveEntry();
    void Bind();
    void ReportError();
    CPath::Drive GetDevice() const { return static_cast<CPath::Drive>(flags_ & FILE_FLAG_DEVICE_MASK); }
    void SetDevice(CPath::Drive device);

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
