#ifndef REVOLUTION_HBM_HBMAXSOUND_H
#define REVOLUTION_HBM_HBMAXSOUND_H

#include "types.h"

// The sounds of the menu: one sequence (.mid) for each one
enum {
    HBM_SOUND_HOME_BUTTON,
    HBM_SOUND_RETURN_APP,
    HBM_SOUND_GOTO_MENU,
    HBM_SOUND_RESET_APP,
    HBM_SOUND_FOCUS,
    HBM_SOUND_SELECT,
    HBM_SOUND_CANCEL,
    HBM_SOUND_OPEN_CONTROLLER,
    HBM_SOUND_CLOSE_CONTROLLER,
    HBM_SOUND_VOLUME_PLUS,
    HBM_SOUND_VOLUME_MINUS,
    HBM_SOUND_VOLUME_PLUS_LIMIT,
    HBM_SOUND_VOLUME_MINUS_LIMIT,
    HBM_SOUND_NOTHING_DONE,
    HBM_SOUND_RUMBLE_ON,
    HBM_SOUND_RUMBLE_OFF,
    HBM_SOUND_START_CONNECT_WINDOW,
    HBM_SOUND_CONNECTED1,
    HBM_SOUND_CONNECTED2,
    HBM_SOUND_CONNECTED3,
    HBM_SOUND_CONNECTED4,
    HBM_SOUND_END_CONNECT_WINDOW,
    HBM_SOUND_MANUAL_OPEN,
    HBM_SOUND_MANUAL_FOCUS,
    HBM_SOUND_MANUAL_SELECT,
    HBM_SOUND_MANUAL_SCROLL,
    HBM_SOUND_MANUAL_CANCEL,
    HBM_SOUND_MANUAL_RETURN_APP,
    HBM_SOUND_COUNT,
};

extern const char* SOUND_FILENAME[];

namespace homebutton {

void PlaySeq(int sound);
void InitAxSound(const void* archive, void* memory, u32 memorySize);
void ShutdownAxSound();
void AxSoundMain();
void StopAllSeq();
void SetVolumeAllSeq(f32 gain); // From 0 to 1
void SetSoundMode(u32 mode);

} // namespace homebutton

#endif
