#include "nw4r/ut_stream.h"

namespace nw4r {
namespace ut {

CNTHandleWithMutex::CNTHandleWithMutex() : isInitialized(false) {
    OSInitMutex(&mutex);
}

CNTHandleWithMutex::~CNTHandleWithMutex() {
    if (isInitialized) {
        CNTReleaseHandle(&handle);
    }
}

s32 CNTHandleWithMutex::Init(int content, MEMAllocator* allocator) {
    s32 result = CNTInitHandle(content, &handle, allocator);
    isInitialized = result == CNT_RESULT_OK;
    return result;
}

CntFileStream::CntFileStream() : handle_(NULL), closeOnDestroy_(false), canClose_(false) {
    isAvailable_ = false;
    callback_ = NULL;
    arg_ = NULL;
    asyncResult_ = 0;
}

CntFileStream::~CntFileStream() {
    if (closeOnDestroy_) {
        Close();
    }
}

bool CntFileStream::Open(CNTHandleWithMutex* handle, const char* path) {
    if (closeOnDestroy_) {
        Close();
    }
    CNTHandleWithMutex::ScopedLock lock(*handle);
    if (CNTOpen(&handle->handle, path, &file_) != CNT_RESULT_OK) {
        return false;
    }
    position_.SetFileSize(CNTGetLength(&file_));
    position_.Seek(0, SEEK_ORIGIN_BEG);
    closeOnDestroy_ = true;
    canClose_ = true;
    isAvailable_ = true;
    handle_ = handle;
    return true;
}

void CntFileStream::Close() {
    if (canClose_ && isAvailable_) {
        CNTHandleWithMutex::ScopedLock lock(*handle_);
        CNTClose(&file_);
        isAvailable_ = false;
        handle_ = NULL;
    }
}

s32 CntFileStream::Read(void* buffer, u32 size) {
    CNTHandleWithMutex::ScopedLock lock(*handle_);
    s32 result = CNTReadAt(&file_, buffer, size, position_.Tell());
    if (result > 0) {
        position_.Skip(result);
    }
    return result;
}

void CntFileStream::Seek(s32 offset, u32 origin) {
    position_.Seek(offset, origin);
}

detail::RuntimeTypeInfo CntFileStream::typeInfo(&FileStream::typeInfo);

} // namespace ut
} // namespace nw4r
