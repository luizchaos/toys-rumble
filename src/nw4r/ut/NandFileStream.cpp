#include "nw4r/ut_stream.h"

namespace nw4r {
namespace ut {

detail::RuntimeTypeInfo NandFileStream::typeInfo(&FileStream::typeInfo);

void NandFileStream::OnFinish(s32 result, NANDCommandBlock* block) {
    NandFileStream* stream = reinterpret_cast<FileInfo*>(block)->stream;
    stream->isBusy_ = false;
    stream->asyncResult_ = result;
    if (stream->callback_ != NULL) {
        stream->callback_(result, stream, stream->arg_);
    }
}

NandFileStream::NandFileStream() {
    canRead_ = false;
    canWrite_ = false;
    closeOnDestroy_ = false;
    canClose_ = false;
    isAvailable_ = false;
    isBusy_ = false;
    callback_ = NULL;
    arg_ = NULL;
    asyncResult_ = NAND_RESULT_OK;
    info_.stream = this;
}

NandFileStream::~NandFileStream() {
    if (closeOnDestroy_) {
        Close();
    }
}

bool NandFileStream::Open(const char* path, u32 access) {
    if (closeOnDestroy_) {
        Close();
    }
    canRead_ = access & NAND_ACCESS_READ;
    canWrite_ = access & NAND_ACCESS_WRITE;
    if (NANDOpen(path, &info_.file, access) != NAND_RESULT_OK) {
        return false;
    }
    if (canRead_) {
        u32 size;
        if (NANDGetLength(&info_.file, &size) != NAND_RESULT_OK) {
            NANDClose(&info_.file);
            return false;
        }
        position_.SetFileSize(size);
    }
    position_.Seek(0, SEEK_ORIGIN_BEG);
    closeOnDestroy_ = true;
    canClose_ = true;
    isAvailable_ = true;
    return true;
}

void NandFileStream::Close() {
    if (canClose_ && isAvailable_) {
        NANDClose(&info_.file);
        isAvailable_ = false;
    }
}

s32 NandFileStream::Read(void* buffer, u32 size) {
    NANDSeek(&info_.file, position_.Tell(), NAND_SEEK_SET);
    s32 result = NANDRead(&info_.file, buffer, size);
    if (result > 0) {
        position_.Skip(result);
    }
    return result;
}

bool NandFileStream::ReadAsync(void* buffer, u32 size, StreamCallback callback, void* arg) {
    callback_ = callback;
    arg_ = arg;
    isBusy_ = true;
    NANDSeek(&info_.file, position_.Tell(), NAND_SEEK_SET);
    bool success = NANDReadAsync(&info_.file, buffer, size, OnFinish, &info_.block) == NAND_RESULT_OK;
    if (success) {
        position_.Skip(size);
    } else {
        isBusy_ = false;
    }
    return success;
}

s32 NandFileStream::Write(const void* data, u32 size) {
    NANDSeek(&info_.file, position_.Tell(), NAND_SEEK_SET);
    s32 result = NANDWrite(&info_.file, data, size);
    if (result > 0) {
        position_.Append(result);
    }
    return result;
}

bool NandFileStream::WriteAsync(const void* data, u32 size, StreamCallback callback, void* arg) {
    callback_ = callback;
    arg_ = arg;
    isBusy_ = true;
    NANDSeek(&info_.file, position_.Tell(), NAND_SEEK_SET);
    s32 result = NANDWriteAsync(&info_.file, data, size, OnFinish, &info_.block);
    if (result == NAND_RESULT_OK) {
        position_.Append(size);
    } else {
        isBusy_ = false;
    }
    return result == NAND_RESULT_OK;
}

void NandFileStream::Seek(s32 offset, u32 origin) {
    position_.Seek(offset, origin);
}

u32 NandFileStream::GetSize() const {
    return position_.GetFileSize();
}

u32 NandFileStream::Tell() const {
    return position_.Tell();
}

} // namespace ut
} // namespace nw4r
