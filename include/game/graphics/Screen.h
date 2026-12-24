#ifndef GAME_GRAPHICS_SCREEN_H
#define GAME_GRAPHICS_SCREEN_H

#include "revolution/gx.h"

// The size and shape of the picture on the TV. `tvMode` is a VI_TVMODE and `aspectRatio` is a SC_ASPECT_RATIO.
namespace Screen {

// The width of a pixel divided by its height
float GetPixelAspectRatio();
float GetPixelAspectRatio(u32 tvMode, u32 aspectRatio);

// The width of the picture divided by its height, as seen on the TV
float GetAspectRatio();

// The best mode for the settings of the console and the cable of the TV
GXRenderModeObj ChooseRenderMode();

// The largest picture, and the part of it that no TV hides. The pointers can be NULL.
void GetSize(u16* width, u16* height, u32 tvMode);
void GetSafeSize(u16* width, u16* height, u32 tvMode, u32 aspectRatio);

} // namespace Screen

#endif
