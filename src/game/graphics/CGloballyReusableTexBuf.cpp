#include "game/graphics/WorkBuffer.h"

#include "game/core/Memory.h"
#include "revolution/os/OSCache.h"
#include <algorithm>
#include <vector>

namespace {

struct Work {
    std::vector<WorkBuffer> buffers;
};

std::tr1::shared_ptr<Work> sWork;

} // namespace

void InitWorkBuffers() {
    sWork.reset(new Work);
    sWork->buffers.resize(1);

    const WorkBuffer::TextureSize textures[] = {{640, 528, GX_TF_RGB565}};
    sWork->buffers[0].Allocate(textures, 1);
}

WorkBuffer* GetWorkBuffer(int index) {
    return &sWork->buffers[index];
}

void DeleteWorkBuffers() {
    sWork.reset();
}

inline void WorkBuffer::Allocate(const TextureSize* textures, u32 count) {
    size_ = 0;
    for (u32 i = 0; i < count; ++i) {
        u32 size = GXGetTexBufferSize(textures[i].width, textures[i].height, textures[i].format, GX_FALSE, 0);
        size_ = std::max(size, size_);
    }

    u8* memory = static_cast<u8*>(Memory::Alloc(size_, 32));
    memory_.reset(memory, Memory::Free);
    DCFlushRange(memory_.get(), size_);
}
