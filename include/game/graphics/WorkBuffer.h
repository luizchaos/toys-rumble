#ifndef GAME_GRAPHICS_WORKBUFFER_H
#define GAME_GRAPHICS_WORKBUFFER_H

#include "revolution/gx.h"
#include <memory>

// Memory for a texture of the whole screen, which several effects use in turns
class WorkBuffer {
public:
    struct TextureSize {
        u16 width;
        u16 height;
        GXTexFmt format;
    };

    WorkBuffer() : size_(0) {}

    // Has space for the biggest of the textures
    void Allocate(const TextureSize* textures, u32 count);

    std::tr1::shared_ptr<u8> GetMemory() const { return memory_; }
    u32 GetSize() const { return size_; }

private:
    std::tr1::shared_ptr<u8> memory_;
    u32 size_;
};

void InitWorkBuffers();
WorkBuffer* GetWorkBuffer(int index);
void DeleteWorkBuffers();

#endif
