#include "game/io/FileSystem.h"

#include <map>
#include <memory>
#include <string.h>
#include <string>
#include <vector>

#include "game/core/CFiber.h"
#include "game/core/Memory.h"
#include "game/core/NResetMgr.h"
#include "game/io/CFileData.h"
#include "game/io/CPath.h"
#include "nw4r/g3d.h"
#include "nw4r/ut_stream.h"
#include "revolution/arc.h"
#include "revolution/cx.h"
#include "revolution/os.h"
#include "revolution/os/OSError.h"

// The errors that the libraries do not have
enum FileError {
    FILE_ERROR_BAD_ARCHIVE = -6000,
    FILE_ERROR_NOT_FOUND = -6003,
    FILE_ERROR_BAD_READ_STATE = -6004,
    FILE_ERROR_BAD_DECODE_STATE = -6005,
    FILE_ERROR_BAD_STATE = -6006,
    FILE_ERROR_OUT_OF_MEMORY = -6007,
    FILE_ERROR_CANCELLED = -6008,
    FILE_ERROR_DECODE = -6009,
    FILE_ERROR_BAD_COMPRESSION = -6010,
};

#define FILE_MAGIC_BRRES 'bres'

enum { MAX_NAND_NAME = 12 };

typedef std::map<std::string, std::tr1::weak_ptr<CFileData> > FileCache;

static FileCache sCache;
static std::tr1::shared_ptr<CFileData::CWorker> sWorker;
static FileSystemConfig sConfig;

// Reads and decompresses the files in two threads. The rest of the work is in the thread of the game.
class CFileData::CWorker {
public:
    typedef std::tr1::shared_ptr<nw4r::ut::CNTHandleWithMutex> ContentPtr;
    typedef std::map<nw4r::ut::CNTHandleWithMutex*, std::tr1::weak_ptr<nw4r::ut::CNTHandleWithMutex> > ContentMap;
    typedef std::vector<ContentMap> ContentTable; // By the number of the content

    // What is missing to load a file
    struct Job {
        enum State {
            STATE_READ_COMPRESSED,
            STATE_READ_COMPRESSED_2,
            STATE_READ,
            STATE_DECODE,
            STATE_WAIT_ARCHIVE = 5,
            STATE_ALLOCATE, // For the decompressed file
            STATE_ALLOCATE_2,
            STATE_OPEN_ENTRY,
            STATE_READY,
            STATE_ERROR,
        };

        int state;
        ContentPtr content;
        std::tr1::shared_ptr<nw4r::ut::FileStream> stream;
        std::tr1::shared_ptr<char> buffer; // The compressed file
        u32 readSize;
        Job* next;
        NResetMgr::CDisable disable;
        std::tr1::shared_ptr<CFileData> file;
    };

    // A list of jobs that several threads use
    struct JobList {
        void Append(Job* job) {
            OSLockMutex(&mutex);
            if (head != NULL) {
                Job* last = head;
                while (last->next != NULL) {
                    last = last->next;
                }
                last->next = job;
            } else {
                head = job;
            }
            OSSignalCond(&cond);
            OSUnlockMutex(&mutex);
        }

        OSMutex mutex;
        OSCond cond;
        Job* volatile head;
    };

    // The list becomes empty before the other members of the thread start
    struct EmptyJobList {
        explicit EmptyJobList(Job* volatile& head) { head = NULL; }
    };

    class BThread : private EmptyJobList {
    public:
        BThread(CWorker* worker, int priority);

        void Push(Job* job);
        void Stop();

    protected:
        static void* ThreadMain(void* arg);

        CWorker* worker_; // Receives the jobs at the end
        JobList jobs_;
        bool isStopping_;
        std::tr1::shared_ptr<u8> stack_;
        OSThread thread_;

    public:
        virtual ~BThread() { Stop(); }
        virtual void Run() = 0;
    };

    struct FinishedJobs {
        FinishedJobs() : head(NULL), waitingFiberCount(0), count(0) {}

        OSMutex mutex;
        OSCond cond;
        Job* volatile head;
        int waitingFiberCount;
        int count; // Also of the jobs that did not finish yet
    };

    class LoaderThread : public BThread {
    public:
        LoaderThread(CWorker* worker, int priority) : BThread(worker, priority) {}
        virtual ~LoaderThread() {}
        virtual void Run();
    };

    class DecodeThread : public BThread {
    public:
        DecodeThread(CWorker* worker, int priority) : BThread(worker, priority) {}
        virtual ~DecodeThread() {}
        virtual void Run();

    private:
        u8 workBuffer_[0x9000];
    };

    CWorker();
    ~CWorker();

    void PushFinished(Job* job);
    void Update(); // Finishes the jobs of the threads
    bool Wait(CFileData* file);
    bool WaitInFiber(CFileData* file);
    bool IsIdle() const { return finished_.count == 0 && finished_.waitingFiberCount == 0; }

private:
    friend std::tr1::shared_ptr<CFileData> OpenFile(const CPath& path, u32 flags, long& error);

    void WaitForJob();

    LoaderThread loader_;
    DecodeThread decoder_;
    FinishedJobs finished_;
    ContentTable contents_;
};

CFileData::CFileData() : flags_(0), size_(0), data_(NULL), loading_(false), error_(0) {}

inline CFileData::~CFileData() {
    if ((flags_ & FILE_FLAG_TYPE_MASK) == FILE_FLAG_BOUND_RESOURCE) {
        nw4r::g3d::ResFile(data_).Terminate();
    }
}

static void* AllocateFileMemory(u32 size, int alignment, u32 flags) {
    void* memory;
    switch (flags & FILE_FLAG_MEMORY_MASK) {
    default:
        memory = Memory::TryAllocFromMEM2(size, alignment);
        break;
    case FILE_FLAG_MEM1:
        memory = Memory::TryAllocFromMEM1(size, alignment);
        break;
    case FILE_FLAG_MEM2_FIRST:
        memory = Memory::TryAllocFromMEM2(size, alignment);
        if (memory == NULL) {
            memory = Memory::TryAllocFromMEM1(size, alignment);
        }
        break;
    case FILE_FLAG_MEM1_FIRST:
        memory = Memory::TryAllocFromMEM1(size, alignment);
        if (memory == NULL) {
            memory = Memory::TryAllocFromMEM2(size, alignment);
        }
        break;
    }
    return memory;
}

static void* AllocateFile(u32 size, int alignment, u32 flags);

// Prepares the file for the graphics processor
inline void CFileData::Bind() {
    if ((flags_ & FILE_FLAG_TYPE_MASK) != FILE_FLAG_RESOURCE) {
        return;
    }

    if (size_ >= sizeof(u32) && *static_cast<u32*>(data_) == FILE_MAGIC_BRRES) {
        nw4r::g3d::ResFile resource(data_);
        if (!resource.CheckRevision()) {
            buffer_.reset();
            data_ = NULL;
        } else {
            flags_ = (flags_ & ~FILE_FLAG_TYPE_MASK) | FILE_FLAG_BOUND_RESOURCE;
            resource.Init();
            DCFlushRange(data_, size_);
        }
    } else {
        DCFlushRange(data_, size_);
    }
}

static inline void SetBuffer(std::tr1::shared_ptr<char>& buffer, char* memory);

inline void CFileData::CWorker::Update() {
    Job* waiting = NULL; // These go back to the list
    while (true) {
        Job* job = NULL;
        OSLockMutex(&finished_.mutex);
        if (finished_.head != NULL) {
            job = finished_.head;
            finished_.head = finished_.head->next;
            job->next = NULL;
        }
        if (job == NULL) {
            finished_.head = waiting;
            OSSignalCond(&finished_.cond);
            OSUnlockMutex(&finished_.mutex);
            break;
        }
        OSUnlockMutex(&finished_.mutex);

        switch (job->state) {
        default:
            job->state = Job::STATE_ERROR;
            job->file->error_ = FILE_ERROR_BAD_STATE;
            break;
        case Job::STATE_ALLOCATE: {
            const u8* source = reinterpret_cast<const u8*>(job->buffer.get());
            int type = *source & CX_TYPE_MASK;
            if (type != CX_TYPE_RUN_LENGTH && type != CX_TYPE_LZ && type != CX_TYPE_HUFFMAN &&
                type != CX_TYPE_LH && type != CX_TYPE_LRC && type != CX_TYPE_DIFF) {
                job->state = Job::STATE_ERROR;
                job->file->error_ = FILE_ERROR_BAD_COMPRESSION;
                break;
            }
            job->file->size_ = CXGetUncompressedSize(source);
            SetBuffer(job->file->buffer_, static_cast<char*>(AllocateFile(job->file->size_, 32, job->file->flags_)));
            if (!job->file->buffer_) {
                job->state = Job::STATE_ERROR;
                job->file->error_ = FILE_ERROR_OUT_OF_MEMORY;
                break;
            }
            job->state = Job::STATE_DECODE;
            decoder_.Push(job);
            continue;
        }
        case Job::STATE_WAIT_ARCHIVE:
            if (job->file->archive_->loading_) {
                if (waiting != NULL) {
                    Job* last = waiting;
                    while (last->next != NULL) {
                        last = last->next;
                    }
                    last->next = job;
                } else {
                    waiting = job;
                }
                continue;
            }
            if (job->file->archive_->IsLoaded()) {
                job->state = Job::STATE_OPEN_ENTRY;
            } else {
                job->state = Job::STATE_ERROR;
                job->file->error_ = job->file->archive_->error_;
                break;
            }
            // Fall through
        case Job::STATE_OPEN_ENTRY:
            if (!job->file.get()->OpenArchiveEntry()) {
                job->state = Job::STATE_ERROR;
                job->file->error_ = FILE_ERROR_BAD_ARCHIVE;
                break;
            }
            job->file->loading_ = false;
            delete job;
            --finished_.count;
            continue;
        case Job::STATE_READY:
            job->file->data_ = job->file->buffer_.get();
            job->file->Bind();
            job->file->loading_ = false;
            delete job;
            --finished_.count;
            continue;
        case Job::STATE_ERROR:
            break;
        }

        job->file->buffer_.reset();
        job->file->data_ = NULL;
        job->file->loading_ = false;
        delete job;
        --finished_.count;
    }
}

bool CFileData::Wait() {
    if (sWorker) {
        return sWorker.get()->Wait(this);
    }
    return IsLoaded();
}

static void* AllocateFile(u32 size, int alignment, u32 flags) {
    if (alignment < 4) {
        alignment = 4;
    }
    if (flags & FILE_FLAG_TOP_DOWN) {
        alignment = -alignment;
    }
    return AllocateFileMemory(size, alignment, flags);
}

// Not used in the game
bool CFileData::HasBuffer() const {
    return buffer_;
}

void CFileData::CWorker::BThread::Push(Job* job) {
    jobs_.Append(job);
}

bool CFileData::OpenArchiveEntry() {
    ARCHandle archive;
    if (!ARCInitHandle(archive_->data_, &archive)) {
        return false;
    }

    ARCFileInfo file;
    std::string path = path_.substr(archive_->path_.size() + 1);
    if (!ARCOpen(&archive, path.c_str(), &file)) {
        ARCClose(&file);
        return false;
    }
    data_ = ARCGetStartAddrInMem(&file);
    size_ = ARCGetLength(&file);
    Bind();
    return true;
}

// Until there is something for Update
inline void CFileData::CWorker::WaitForJob() {
    OSLockMutex(&finished_.mutex);
    while (true) {
        if (finished_.head != NULL) {
            for (Job* job = finished_.head; job != NULL; job = job->next) {
                if (job->state != Job::STATE_WAIT_ARCHIVE || !job->file->archive_->loading_) {
                    goto found;
                }
            }
        }
        OSWaitCond(&finished_.cond, &finished_.mutex);
    }
found:
    OSUnlockMutex(&finished_.mutex);
}

inline bool CFileData::CWorker::Wait(CFileData* file) {
    while (file->loading_) {
        WaitForJob();
        Update();
    }
    if (!file->IsLoaded()) {
        sConfig.errorHandler(file->GetDevice(), file->path_.c_str(), file->GetError(), file->flags_);
        return false;
    }
    return true;
}

// Not used in the game
void UpdateFiles() {
    sWorker->Update();
}

static inline void SetBuffer(std::tr1::shared_ptr<char>& buffer, char* memory) {
    buffer.reset(memory, Memory::Free);
}

bool CFileData::WaitFor(int background) {
    if (!background) {
        return Wait();
    }
    if (sWorker) {
        return sWorker->WaitInFiber(this);
    }
    return IsLoaded();
}

bool CFileData::CWorker::WaitInFiber(CFileData* file) {
    while (file->loading_) {
        Update();
        ++finished_.waitingFiberCount;
        CFiber::Yield();
        --finished_.waitingFiberCount;
    }
    if (!file->IsLoaded()) {
        file->ReportError();
        return false;
    }
    return true;
}

inline void CFileData::ReportError() {
    sConfig.errorHandler(GetDevice(), path_.c_str(), error_, flags_);
}

void CFileData::SetDevice(CPath::Drive device) {
    flags_ = (flags_ & ~FILE_FLAG_DEVICE_MASK) | (device & FILE_FLAG_DEVICE_MASK);
}

inline u32 RoundUp(u32 value, u32 alignment) {
    int mask = ~(alignment - 1);
    return (alignment + value - 1) & mask;
}

// The compressed file is not in the way of the decompressed one: it uses the other end of the heap, or the other heap
inline void* AllocateCompressedFile(u32 size, int alignment, u32 flags) {
    if (alignment < 4) {
        alignment = 4;
    }
    if (flags & FILE_FLAG_TOP_DOWN) {
        alignment = -alignment;
    }
    void* memory;
    if ((flags & FILE_FLAG_MEMORY_MASK) == FILE_FLAG_MEM1) {
        memory = Memory::TryAllocFromMEM2(size, -alignment);
        if (memory == NULL) {
            memory = Memory::TryAllocFromMEM1(size, -alignment);
        }
    } else {
        memory = Memory::TryAllocFromMEM1(size, -alignment);
        if (memory == NULL) {
            memory = Memory::TryAllocFromMEM2(size, -alignment);
        }
    }
    return memory;
}

// A handle that nobody is using, with its mutex locked
inline CFileData::CWorker::ContentPtr LockContent(int number, long& error, CFileData::CWorker::ContentTable& contents) {
    if (contents.size() <= static_cast<size_t>(number)) {
        contents.resize(number + 1);
    }
    CFileData::CWorker::ContentMap& handles = contents[number];

    CFileData::CWorker::ContentPtr content;
    CFileData::CWorker::ContentMap::iterator it = handles.begin();
    while (it != handles.end()) {
        CFileData::CWorker::ContentPtr handle = it->second.lock();
        if (handle) {
            if (!content && handle->TryLock()) {
                content = handle;
            }
            ++it;
        } else {
            it = handles.erase(it);
        }
    }
    if (content) {
        return content;
    }

    content.reset(new nw4r::ut::CNTHandleWithMutex);
    error = content->Init(number, GetGameAllocator());
    if (error != 0) {
        return NULL;
    }
    handles.insert(CFileData::CWorker::ContentMap::value_type(
        content.get(), std::tr1::weak_ptr<nw4r::ut::CNTHandleWithMutex>(content)));
    content->Lock();
    return content;
}

inline std::tr1::shared_ptr<nw4r::ut::FileStream> OpenStream(const CPath& path, u32 flags, long& error, bool isOptional,
                                                             CFileData::CWorker::ContentTable& contents,
                                                             CFileData::CWorker::ContentPtr& usedContent) {
    int device = path.GetDevice();
    if (device == CPath::DEVICE_DVD) {
        OSPanic("CFileData.cpp", 1170, "NANDAPP");
    } else if (device == CPath::DEVICE_NAND) {
        std::tr1::shared_ptr<nw4r::ut::NandFileStream> stream(new nw4r::ut::NandFileStream);
        bool isOpen = path.GetNames().back().size() <= MAX_NAND_NAME &&
                      stream->Open(path.ToString(false).c_str(), NAND_ACCESS_READ);
        if (isOpen) {
            return stream;
        }
        error = FILE_ERROR_NOT_FOUND;
    } else if (CPath::DEVICE_FIRST_NUMBER <= device && device < CPath::DEVICE_FIRST_DRIVE) {
        CFileData::CWorker::ContentPtr content = LockContent(device, error, contents);
        if (!content) {
            goto failed;
        }
        std::tr1::shared_ptr<nw4r::ut::CntFileStream> stream(new nw4r::ut::CntFileStream);
        bool isOpen = stream->Open(content.get(), path.ToString(false).c_str());
        content->Unlock();
        if (isOpen) {
            usedContent = content;
            return stream;
        }
        error = FILE_ERROR_NOT_FOUND;
    } else if ((CPath::DEVICE_FIRST_DRIVE <= device && device < CPath::DEVICE_FIRST_DRIVE + 26) ||
               device == CPath::DEVICE_NETWORK) {
        error = FILE_ERROR_NOT_FOUND;
    }

failed:
    if (!isOptional || error != FILE_ERROR_NOT_FOUND) {
        sConfig.errorHandler(path.GetDrive(), path.ToString(false).c_str(), error, flags);
    }
    return std::tr1::shared_ptr<nw4r::ut::FileStream>();
}

// Its result is never used
inline void* CFileData::CWorker::BThread::ThreadMain(void* arg) {
    static_cast<BThread*>(arg)->Run();
}

inline u8* AllocateStack(u32 size) throw() {
    return static_cast<u8*>(Memory::Alloc(size, -32));
}

inline CFileData::CWorker::BThread::BThread(CWorker* worker, int priority)
    : EmptyJobList(jobs_.head), worker_(worker), isStopping_(false) {
    OSInitMutex(&jobs_.mutex);
    OSInitCond(&jobs_.cond);
    stack_.reset(AllocateStack(sConfig.stackSize), Memory::Free);
    OSCreateThread(&thread_, ThreadMain, this, stack_.get() + sConfig.stackSize, sConfig.stackSize, priority, 0);
    OSResumeThread(&thread_);
}

inline void CFileData::CWorker::BThread::Stop() {
    OSLockMutex(&jobs_.mutex);
    while (jobs_.head != NULL) {
        Job* job = jobs_.head;
        jobs_.head = jobs_.head->next;
        job->next = NULL;
        job->state = Job::STATE_ERROR;
        worker_->PushFinished(job);
    }
    OSUnlockMutex(&jobs_.mutex);

    if (!isStopping_) {
        OSLockMutex(&jobs_.mutex);
        isStopping_ = true;
        OSSignalCond(&jobs_.cond);
        OSUnlockMutex(&jobs_.mutex);
        OSJoinThread(&thread_, NULL);
    }
}

inline CFileData::CWorker::CWorker()
    : loader_(this, sConfig.loaderPriority), decoder_(this, sConfig.decoderPriority) {
    OSInitMutex(&finished_.mutex);
    OSInitCond(&finished_.cond);
}

inline CFileData::CWorker::~CWorker() {
    loader_.Stop();
    decoder_.Stop();
    while (finished_.head != NULL) {
        Job* job = finished_.head;
        finished_.head = finished_.head->next;
        if (job->file) {
            job->file->buffer_.reset();
            job->file->data_ = NULL;
            job->file->error_ = FILE_ERROR_CANCELLED;
        }
        delete job;
        --finished_.count;
    }
}

inline void CFileData::CWorker::PushFinished(Job* job) {
    OSLockMutex(&finished_.mutex);
    if (finished_.head != NULL) {
        Job* first = static_cast<Job*>(finished_.head);
        Job* last = first;
        while (last->next != NULL) {
            last = last->next;
        }
        last->next = job;
    } else {
        finished_.head = job;
    }
    OSSignalCond(&finished_.cond);
    OSUnlockMutex(&finished_.mutex);
}

std::tr1::shared_ptr<CFileData> OpenFile(const CPath& path, u32 flags, long& error);

std::tr1::shared_ptr<CFileData> OpenFile(const char* name, u32 flags) {
    CPath path;
    path.Set(name);
    long error;
    return OpenFile(path, flags, error);
}


inline std::tr1::shared_ptr<CFileData> FindCachedFile(const CPath& path) {
    FileCache::iterator found = sCache.find(path.ToString());
    if (found != sCache.end() && !found->second.expired()) {
        std::tr1::shared_ptr<CFileData> file = found->second.lock();
        return file;
    }
    return std::tr1::shared_ptr<CFileData>();
}

inline void CPath::SetNames(const std::list<std::string>& names) {
    names_ = names;
}

// Not used. The compiler writes the functions of the templates in the order of the first uses, and with these the order is
// the same as in the original.
inline void UseTemplates(const CPath& path, const std::tr1::shared_ptr<CFileData>& file) {
    CPath copy(path);
    std::list<std::string> names(copy.GetNames());
    names.pop_back();
    names.back() += ".cx";
    sCache[path.ToString()] = file;
    CFileData::CWorker::Job* job = new CFileData::CWorker::Job;
    CFileData::CWorker::ContentTable contents;
    contents = contents;
    std::tr1::shared_ptr<nw4r::ut::FileStream> stream;
    if (stream) {
        stream->GetSize();
    }
}
inline std::tr1::shared_ptr<CFileData> OpenFile(const CPath& path, u32 flags, long& error) {
    {
        std::tr1::shared_ptr<CFileData> cached = FindCachedFile(path);
        if (cached) {
            error = 0;
            return cached;
        }
    }

    // The path can go through an archive
    std::tr1::shared_ptr<CFileData> archive;
    if (path.GetNames().size() >= 2) {
        CPath archivePath(path);
        {
            std::list<std::string> names(archivePath.GetNames());
            names.pop_back();
            while (names.size() != 0) {
                const std::string& name = names.back();
                if (name.size() > 4 && strcmp(name.c_str() + name.size() - 4, ".arc") == 0) {
                    break;
                }
                names.pop_back();
            }
            archivePath.SetNames(names);
        }
        if (archivePath.GetNames().size() != 0) {
            archive = OpenFile(archivePath, flags, error);
            if (!archive) {
                sConfig.errorHandler(path.GetDrive(), path.ToString(false).c_str(), error, flags);
                return std::tr1::shared_ptr<CFileData>();
            }

            std::tr1::shared_ptr<CFileData> file(new CFileData);
            u32 type = FILE_FLAG_RESOURCE;
            if (flags & FILE_FLAG_RAW) {
                type = 0;
            }
            file->flags_ = flags | type;
            file->SetDevice(path.GetDrive());
            file->path_ = path.ToString();
            file->size_ = 0;
            file->data_ = NULL;
            file->archive_ = archive;
            if (archive->IsLoaded()) {
                if (!file.get()->OpenArchiveEntry()) {
                    error = FILE_ERROR_BAD_ARCHIVE;
                    sConfig.errorHandler(path.GetDrive(), path.ToString(false).c_str(), error, flags);
                    return std::tr1::shared_ptr<CFileData>();
                }
                sCache[path.ToString()] = file;
                error = 0;
                return file;
            }

            CFileData::CWorker::Job* job = new CFileData::CWorker::Job;
            job->next = NULL;
            job->file = file;
            job->file->loading_ = true;
            job->state = CFileData::CWorker::Job::STATE_WAIT_ARCHIVE;
            sCache[path.ToString()] = file;
            if (!sWorker) {
                sWorker.reset(new CFileData::CWorker);
            }
            ++sWorker->finished_.count;
            sWorker->PushFinished(job);
            error = 0;
            return file;
        }
    }

    CFileData::CWorker::ContentPtr content;
    std::tr1::shared_ptr<nw4r::ut::FileStream> stream;
    CFileData::CWorker::ContentTable contents;
    if (sWorker) {
        contents = sWorker->contents_;
    }

    bool isCompressed = true;
    int state = CFileData::CWorker::Job::STATE_READ;
    if (!stream) {
        state = CFileData::CWorker::Job::STATE_READ_COMPRESSED;
        CPath compressedPath(path);
        {
            std::list<std::string> names(compressedPath.GetNames());
            names.back() += ".cx";
            compressedPath.SetNames(names);
        }
        stream = OpenStream(compressedPath, flags, error, true, contents, content);
    }
    if (!stream) {
        state = CFileData::CWorker::Job::STATE_READ;
        stream = OpenStream(path, flags, error, false, contents, content);
        isCompressed = false;
    }
    if (!stream) {
        return std::tr1::shared_ptr<CFileData>();
    }

    std::tr1::shared_ptr<CFileData> file(new CFileData);
    u32 type = FILE_FLAG_RESOURCE;
    if (flags & FILE_FLAG_RAW) {
        type = 0;
    }
    file->flags_ = flags | type;
    file->SetDevice(path.GetDrive());
    file->path_ = path.ToString();
    file->size_ = stream->GetSize();
    file->data_ = NULL;
    u32 size = RoundUp(file->size_, stream->GetSizeAlign());
    if (!isCompressed) {
        file->buffer_.reset(
            static_cast<char*>(AllocateFile(size, std::max<int>(stream->GetBufferAlign(), 32), flags)), Memory::Free);
        if (!file->buffer_) {
            error = FILE_ERROR_OUT_OF_MEMORY;
            sConfig.errorHandler(path.GetDrive(), path.ToString(false).c_str(), error, flags);
            return std::tr1::shared_ptr<CFileData>();
        }
    }

    CFileData::CWorker::Job* job = new CFileData::CWorker::Job;
    job->next = NULL;
    job->file = file;
    job->file->loading_ = true;
    job->content = content;
    job->stream = stream;
    job->state = state;
    if (isCompressed) {
        job->buffer.reset(static_cast<char*>(AllocateCompressedFile(size + stream->GetSizeAlign(),
                                                                    stream->GetBufferAlign(), flags)),
                          Memory::Free);
        if (!job->buffer) {
            delete job;
            error = FILE_ERROR_OUT_OF_MEMORY;
            sConfig.errorHandler(path.GetDrive(), path.ToString(false).c_str(), error, flags);
            return std::tr1::shared_ptr<CFileData>();
        }
        file->buffer_.reset();
    }

    sCache[path.ToString()] = file;
    if (!sWorker) {
        sWorker.reset(new CFileData::CWorker);
    }
    sWorker->contents_ = contents;
    ++sWorker->finished_.count;
    sWorker->loader_.Push(job);
    error = 0;
    return file;
}

std::tr1::shared_ptr<CFileData> CreateFileData(const char* path, u32 flags, int background) {
    std::tr1::shared_ptr<CFileData> file = OpenFile(path, flags);
    if (file) {
        file->WaitFor(background);
        if (!file->IsLoaded()) {
            file.reset();
        }
    }
    return file;
}

std::tr1::shared_ptr<FileList> LoadFiles(const FileRequest* requests, u32 count, int background) {
    std::list<std::tr1::shared_ptr<CFileData> > files;
    const FileRequest* request = requests;
    for (; count != 0 && request->path != NULL; --count, ++request) {
        std::tr1::shared_ptr<CFileData> file = OpenFile(request->path, request->flags);
        if (file) {
            files.push_back(file);
        }
    }

    std::tr1::shared_ptr<FileList> loaded(new LoadedFileData);
    for (std::list<std::tr1::shared_ptr<CFileData> >::iterator it = files.begin(); it != files.end(); ++it) {
        if ((*it)->WaitFor(background)) {
            loaded->push_back(*it);
        }
    }
    if (loaded->size() == 0) {
        return std::tr1::shared_ptr<FileList>();
    }
    return loaded;
}

static void OnFileError(CPath::Drive device, const char* path, long error, unsigned long flags);

FileSystemConfig::FileSystemConfig()
    : errorHandler(OnFileError), loaderPriority(20), decoderPriority(22), stackSize(0x4000), usesDrives(true) {}

void InitFileSystem(const FileSystemConfig& config) {
    sConfig = config;
}

inline void RemoveClosedFiles() {
    FileCache::iterator end = sCache.end();
    FileCache::iterator it = sCache.begin();
    while (it != end) {
        FileCache::iterator next = it;
        ++next;
        if (it->second.expired()) {
            sCache.erase(it);
        }
        it = next;
    }
}

void UpdateFileSystem() {
    if (sWorker) {
        sWorker->Update();
        if (sWorker->IsIdle()) {
            sWorker.reset();
        }
        RemoveClosedFiles();
    }
}

void ShutdownFileSystem() {
    sWorker.reset();
    RemoveClosedFiles();
}

static void OnFileError(CPath::Drive device, const char*, long error, unsigned long flags) {
    if ((flags & FILE_FLAG_CAN_LACK_MEMORY) && error == FILE_ERROR_OUT_OF_MEMORY) {
        return;
    }
    switch (device) {
    case CPath::DEVICE_NAND:
        switch (error) {
        case NAND_RESULT_CORRUPT:
            OSPanic("CFileData.cpp", 1563, "fatal error: NAND_08\n");
            break;
        case NAND_RESULT_MAXBLOCKS:
            OSPanic("CFileData.cpp", 1566, "fatal error: NAND_05\n");
            break;
        case NAND_RESULT_MAXFILES:
            OSPanic("CFileData.cpp", 1569, "fatal error: NAND_06\n");
            break;
        case NAND_RESULT_BUSY:
        case NAND_RESULT_ALLOC_FAILED:
            OSPanic("CFileData.cpp", 1573, "fatal error: NAND_11\n");
            break;
        case NAND_RESULT_UNKNOWN:
            OSPanic("CFileData.cpp", 1576, "fatal error: NAND_98\n");
            break;
        }
        if (!(flags & FILE_FLAG_OPTIONAL)) {
            OSPanic("CFileData.cpp", 1580, "fatal error: WARE_01_01\n");
        }
        break;
    case CPath::DEVICE_FIRST_NUMBER ... CPath::DEVICE_FIRST_DRIVE - 1:
        switch (error) {
        case -5013:
        case -5012:
            OSPanic("CFileData.cpp", 1588, "fatal error: WARE_99(if shared) or WARE_01_01(not shared)\n");
            break;
        case -5011:
            OSPanic("CFileData.cpp", 1593, "fatal error: NAND_08\n");
            break;
        }
        if (!(flags & FILE_FLAG_OPTIONAL)) {
            OSPanic("CFileData.cpp", 1597, "fatal error: WARE_99(if shared) or WARE_01_01(not shared)\n");
        }
        break;
    case CPath::DEVICE_FIRST_DRIVE ... CPath::DEVICE_FIRST_DRIVE + 25:
    case CPath::DEVICE_NETWORK:
        if (!(flags & FILE_FLAG_OPTIONAL)) {
            OSPanic("CFileData.cpp", 1606, "fatal error\n");
        }
        break;
    }
}

void CFileData::CWorker::DecodeThread::Run() {
    Job* job;
    do {
        job = NULL;
        OSLockMutex(&jobs_.mutex);
        while (jobs_.head == NULL && !isStopping_) {
            OSWaitCond(&jobs_.cond, &jobs_.mutex);
        }
        if (!isStopping_) {
            job = jobs_.head;
            jobs_.head = jobs_.head->next;
            job->next = NULL;
        }
        OSUnlockMutex(&jobs_.mutex);
        if (job == NULL) {
            break;
        }

        if (job->state == Job::STATE_DECODE) {
            u8* source = reinterpret_cast<u8*>(job->buffer.get());
            u32 size = job->readSize;
            u8* target = reinterpret_cast<u8*>(job->file->buffer_.get());
            int result = -1;
            switch (*source & CX_TYPE_MASK) {
            case CX_TYPE_RUN_LENGTH:
                result = CXSecureUncompressRL(source, size, target);
                break;
            case CX_TYPE_LZ:
                result = CXSecureUncompressLZ(source, size, target);
                break;
            case CX_TYPE_HUFFMAN:
                result = CXSecureUncompressHuffman(source, size, target);
                break;
            case CX_TYPE_LH:
                memset(workBuffer_, 0, sizeof(workBuffer_));
                result = CXSecureUncompressLH(source, size, target, workBuffer_);
                break;
            case CX_TYPE_LRC:
                memset(workBuffer_, 0, sizeof(workBuffer_));
                result = CXSecureUncompressLRC(source, size, target, workBuffer_);
                break;
            case CX_TYPE_DIFF:
                result = CXSecureUnfilterDiff(source, size, target);
                break;
            }
            if (result == 0) {
                job->state = Job::STATE_READY;
            } else {
                job->state = Job::STATE_ERROR;
                job->file->error_ = FILE_ERROR_DECODE;
            }
            worker_->PushFinished(job);
        } else {
            job->state = Job::STATE_ERROR;
            job->file->error_ = FILE_ERROR_BAD_DECODE_STATE;
            worker_->PushFinished(job);
        }
    } while (job != NULL);
}

void CFileData::CWorker::LoaderThread::Run() {
    Job* job;
    do {
        job = NULL;
        OSLockMutex(&jobs_.mutex);
        while (jobs_.head == NULL && !isStopping_) {
            OSWaitCond(&jobs_.cond, &jobs_.mutex);
        }
        if (!isStopping_) {
            job = jobs_.head;
            jobs_.head = jobs_.head->next;
            job->next = NULL;
        }
        OSUnlockMutex(&jobs_.mutex);
        if (job == NULL) {
            break;
        }

        switch (job->state) {
        default:
            job->state = Job::STATE_ERROR;
            job->file->error_ = FILE_ERROR_BAD_READ_STATE;
            worker_->PushFinished(job);
            break;
        case Job::STATE_READ_COMPRESSED:
        case Job::STATE_READ_COMPRESSED_2: {
            u32 alignment = job->stream->GetSizeAlign();
            s32 size = job->stream->Read(job->buffer.get(), RoundUp(job->file->size_, alignment));
            if (size > 0) {
                job->state += Job::STATE_ALLOCATE - Job::STATE_READ_COMPRESSED;
                job->readSize = size;
            } else {
                job->state = Job::STATE_ERROR;
                job->file->error_ = size;
            }
            worker_->PushFinished(job);
            break;
        }
        case Job::STATE_READ: {
            u32 alignment = job->stream->GetSizeAlign();
            s32 size = job->stream->Read(job->file->buffer_.get(), RoundUp(job->file->size_, alignment));
            if (size > 0 || (job->file->flags_ & FILE_FLAG_CAN_BE_EMPTY)) {
                job->state = Job::STATE_READY;
            } else {
                job->state = Job::STATE_ERROR;
                job->file->error_ = size;
            }
            worker_->PushFinished(job);
            break;
        }
        }
    } while (job != NULL);
}
