#ifndef GAME_GRAPHICS_DISPLAY_H
#define GAME_GRAPHICS_DISPLAY_H

#include "revolution/gx.h"

// The graphics processor and the picture on the TV.
// The game draws a frame in the memory of the graphics processor (EFB), and then copies it to one of two buffers of
// the main memory (XFB). The TV shows one of them while the other receives the next frame.
namespace Display {

// `mode` can be NULL, to use the best one for the TV
void Init(const GXRenderModeObj* mode);

void CopyFrame();
// Waits for the TV to finish the previous frame
void ShowFrame();

void ResetState();

void SetPixelFormat(GXPixelFmt pixelFormat, GXZFmt16 depthFormat);
// The color and the depth that erase the EFB after a copy. `pixelFormat` is the format of the next drawings.
void SetClearColor(const GXColor& color, u32 depth, GXPixelFmt pixelFormat);

} // namespace Display

#endif
