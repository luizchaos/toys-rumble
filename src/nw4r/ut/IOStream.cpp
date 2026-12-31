#include "nw4r/ut_stream.h"

namespace nw4r {
namespace ut {

detail::RuntimeTypeInfo IOStream::typeInfo(NULL);

bool IOStream::ReadAsync(void*, u32, StreamCallback, void*) {
    return false;
}

s32 IOStream::Write(const void*, u32) {
    return 0;
}

bool IOStream::WriteAsync(const void*, u32, StreamCallback, void*) {
    return false;
}

bool IOStream::IsBusy() const {
    return false;
}

} // namespace ut
} // namespace nw4r
