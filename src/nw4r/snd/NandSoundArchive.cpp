#include "nw4r/ut_stream.h"

namespace nw4r {
namespace snd {

// The linker discards the archive in the memory of the console, but not the functions of the stream
class NandArchiveStream : public ut::NandFileStream {
public:
    virtual u32 Tell() const { return ut::NandFileStream::Tell() - offset_; }
    virtual u32 GetSize() const { return size_; }

private:
    s32 offset_;
    s32 size_;
};

ut::FileStream* OpenNandArchiveStream() {
    return new NandArchiveStream;
}

} // namespace snd
} // namespace nw4r
