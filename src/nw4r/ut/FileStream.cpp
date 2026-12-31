#include "nw4r/ut_stream.h"

namespace nw4r {
namespace ut {

detail::RuntimeTypeInfo FileStream::typeInfo(&IOStream::typeInfo);

void FileStream::Cancel() {}

bool FileStream::CancelAsync(StreamCallback, void*) {
    return true;
}

u32 FileStream::FilePosition::Skip(s32 offset) {
    if (offset != 0) {
        s64 position = position_ + offset;
        position_ = Clamp<s64>(position, 0, fileSize_);
    }
    return position_;
}

u32 FileStream::FilePosition::Append(s32 offset) {
    s64 position = position_ + offset;
    if (position < 0) {
        position_ = 0;
    } else {
        position_ = position;
        fileSize_ = Max(position_, fileSize_);
    }
    return position_;
}

void FileStream::FilePosition::Seek(s32 offset, u32 origin) {
    switch (origin) {
    case SEEK_ORIGIN_BEG:
        position_ = 0;
        break;
    case SEEK_ORIGIN_END:
        position_ = fileSize_;
        break;
    case SEEK_ORIGIN_CUR:
    default:
        break;
    }
    Skip(offset);
}

} // namespace ut
} // namespace nw4r
