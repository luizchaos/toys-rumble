#ifndef REVOLUTION_HBM_MIX_H
#define REVOLUTION_HBM_MIX_H

#include "revolution/ax.h"

#ifdef __cplusplus
extern "C" {
#endif

// The mixer of the HOME menu. Volumes are in tenths of a decibel, and a pan goes from 0 (left) to 127 (right).

void HBMMIXInit(void);
void HBMMIXQuit(void);
void HBMMIXSetSoundMode(u32 mode);
void HBMMIXUpdateSettings(void);

void HBMMIXInitChannel(AXVPB* axvpb, int input, int auxA, int pan, int fader);
void HBMMIXReleaseChannel(AXVPB* axvpb);
void HBMMIXSetInput(AXVPB* axvpb, int volume);
void HBMMIXSetAuxA(AXVPB* axvpb, int volume);
void HBMMIXSetPan(AXVPB* axvpb, int pan);
void HBMMIXSetFader(AXVPB* axvpb, int volume);

// The menu has only 16 voices. These give one of them to a voice of AX, and `key` is the index of that one.
// The result is negative when there is none.
int HBMAllocIndex(int key);
int HBMGetIndex(int key);
void HBMFreeIndex(int index);
void HBMFreeIndexByKey(int key);

#ifdef __cplusplus
}
#endif

#endif
