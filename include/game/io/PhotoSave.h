#ifndef GAME_IO_PHOTOSAVE_H
#define GAME_IO_PHOTOSAVE_H

#include "types.h"

class BUILayout;
class IDlgMsgWin;

// These ask the player and show the progress, so only a fiber can call them. `layout` has the picture of the Wii
// Remotes.
void SavePhoto(IDlgMsgWin* msgWin, BUILayout* layout, const void* jpeg, u32 size); // In the SD card
void ShowRemoteMemory(IDlgMsgWin* msgWin, BUILayout* layout);

#endif
