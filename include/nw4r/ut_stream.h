#ifndef NW4R_UT_STREAM_H
#define NW4R_UT_STREAM_H

#include "nw4r/ut.h"
#include "revolution/cnt.h"
#include "revolution/dvd.h"
#include "revolution/nand.h"
#include "revolution/os.h"
#include "revolution/os/OSMutex.h"

// Files of the disc, of the memory of the console and of the contents of the channel, all with the same functions

namespace nw4r {
namespace ut {

class IOStream {
public:
    typedef void (*StreamCallback)(s32 result, IOStream* stream, void* arg);

    IOStream() : isAvailable_(false), callback_(NULL), arg_(NULL) {}

    virtual const detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const { return &typeInfo; }
    virtual ~IOStream() {}
    virtual void Close() = 0;
    virtual s32 Read(void* buffer, u32 size) = 0;
    virtual bool ReadAsync(void* buffer, u32 size, StreamCallback callback, void* arg);
    virtual s32 Write(const void* data, u32 size);
    virtual bool WriteAsync(const void* data, u32 size, StreamCallback callback, void* arg);
    virtual bool IsBusy() const;
    virtual bool CanAsync() const = 0;
    virtual bool CanRead() const = 0;
    virtual bool CanWrite() const = 0;
    virtual u32 GetOffsetAlign() const { return 1; }
    virtual u32 GetSizeAlign() const { return 1; }
    virtual u32 GetBufferAlign() const { return 1; }

    bool IsAvailable() const { return isAvailable_; }

    static detail::RuntimeTypeInfo typeInfo;

protected:
    bool isAvailable_;
    s32 asyncResult_;
    StreamCallback callback_;
    void* arg_;
};

class FileStream : public IOStream {
public:
    enum SeekOrigin {
        SEEK_ORIGIN_BEG,
        SEEK_ORIGIN_CUR,
        SEEK_ORIGIN_END,
    };

    FileStream() {}

    virtual const detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const { return &typeInfo; }
    virtual ~FileStream() {}
    virtual u32 GetSize() const = 0;
    virtual void Seek(s32 offset, u32 origin);
    virtual void Cancel();
    virtual bool CancelAsync(StreamCallback callback, void* arg);
    virtual bool CanSeek() const = 0;
    virtual bool CanCancel() const = 0;
    virtual u32 Tell() const = 0;

    static detail::RuntimeTypeInfo typeInfo;

protected:
    class FilePosition {
    public:
        FilePosition() : fileSize_(0), position_(0) {}

        u32 GetFileSize() const { return fileSize_; }
        void SetFileSize(u32 size) { fileSize_ = size; }

        u32 Tell() const { return position_; }
        // It stays inside the file
        u32 Skip(s32 offset);
        // It can make the file larger
        u32 Append(s32 offset);
        void Seek(s32 offset, u32 origin);

    private:
        u32 fileSize_;
        u32 position_;
    };
};

// The game has its type, but not its functions
class DvdFileStream : public FileStream {
public:
    virtual const detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const { return &typeInfo; }
    virtual ~DvdFileStream();

    void SetPriority(s32 priority) { priority_ = priority; }

    static detail::RuntimeTypeInfo typeInfo;

private:
    struct FileInfo {
        DVDFileInfo file;
        DvdFileStream* stream;
    };

    FilePosition position_;
    StreamCallback cancelCallback_;
    void* cancelArg_;
    volatile bool isCancelling_;
    FileInfo info_;
    s32 priority_;
    volatile bool isBusy_;
    bool closeOnDestroy_;
    bool canClose_;
};

class NandFileStream : public FileStream {
public:
    NandFileStream();

    bool Open(const char* path, u32 access);

    virtual const detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const { return &typeInfo; }
    virtual ~NandFileStream();
    virtual void Close();
    virtual s32 Read(void* buffer, u32 size);
    virtual bool ReadAsync(void* buffer, u32 size, StreamCallback callback, void* arg);
    virtual s32 Write(const void* data, u32 size);
    virtual bool WriteAsync(const void* data, u32 size, StreamCallback callback, void* arg);
    virtual void Seek(s32 offset, u32 origin);
    virtual bool IsBusy() const { return isBusy_; }
    virtual u32 Tell() const;
    virtual u32 GetSize() const;
    virtual bool CanAsync() const { return true; }
    virtual bool CanSeek() const { return true; }
    virtual bool CanRead() const { return canRead_; }
    virtual bool CanWrite() const { return canWrite_; }
    virtual bool CanCancel() const { return false; }
    virtual u32 GetOffsetAlign() const { return 1; }
    virtual u32 GetSizeAlign() const { return 32; }
    virtual u32 GetBufferAlign() const { return 32; }

    static detail::RuntimeTypeInfo typeInfo;

private:
    // The callback of the library only gets the block, and this leads from it to the stream
    struct FileInfo {
        NANDCommandBlock block;
        NANDFileInfo file;
        NandFileStream* stream;
    };

    static void OnFinish(s32 result, NANDCommandBlock* block);

    FilePosition position_;
    FileInfo info_;
    bool canRead_;
    bool canWrite_;
    volatile bool isBusy_;
    bool closeOnDestroy_;
    bool canClose_;
};

// A content of the channel. All its files read from the same place, so they cannot do it at the same time.
class CNTHandleWithMutex {
public:
    class ScopedLock {
    public:
        explicit ScopedLock(CNTHandleWithMutex& handle) : handle_(handle) { OSLockMutex(&handle_.mutex); }
        ~ScopedLock() { OSUnlockMutex(&handle_.mutex); }

    private:
        ScopedLock(const ScopedLock&);
        ScopedLock& operator=(const ScopedLock&);

        CNTHandleWithMutex& handle_;
    };

    CNTHandleWithMutex();
    ~CNTHandleWithMutex();

    s32 Init(int content, MEMAllocator* allocator); // CNT_RESULT_OK, or an error
    void Lock() { OSLockMutex(&mutex); }
    void Unlock() { OSUnlockMutex(&mutex); }
    bool TryLock() { return OSTryLockMutex(&mutex); }

    bool isInitialized;
    OSMutex mutex;
    CNTHandle handle;
};

class CntFileStream : public FileStream {
public:
    CntFileStream();

    bool Open(CNTHandleWithMutex* handle, const char* path);

    virtual const detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const { return &typeInfo; }
    virtual ~CntFileStream();
    virtual void Close();
    virtual s32 Read(void* buffer, u32 size);
    virtual void Seek(s32 offset, u32 origin);
    virtual u32 Tell() const { return position_.Tell(); }
    virtual u32 GetSize() const { return position_.GetFileSize(); }
    virtual bool CanAsync() const { return false; }
    virtual bool CanSeek() const { return true; }
    virtual bool CanRead() const { return true; }
    virtual bool CanWrite() const { return false; }
    virtual bool CanCancel() const { return false; }
    virtual u32 GetOffsetAlign() const { return 4; }
    virtual u32 GetSizeAlign() const { return 32; }
    virtual u32 GetBufferAlign() const { return 32; }

    static detail::RuntimeTypeInfo typeInfo;

private:
    FilePosition position_;
    CNTHandleWithMutex* handle_;
    CNTFileInfo file_;
    bool closeOnDestroy_;
    bool canClose_;
};

} // namespace ut
} // namespace nw4r

#endif
