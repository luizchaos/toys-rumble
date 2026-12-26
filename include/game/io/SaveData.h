#ifndef GAME_IO_SAVEDATA_H
#define GAME_IO_SAVEDATA_H

#include "types.h"

// One number of the statistics
struct SavedNumber {
    u32 value;
};

// Incomplete. One of the games that the player saved.
class SaveSlot {
public:
    virtual ~SaveSlot();

    u8 unk4[0x12D8 - 0x4];
    u32 counterA_; // The statistics have IDs for these two
    u32 counterB_;
};

// A negative index is for the slot in use
SaveSlot* GetSaveSlot(int index);

#endif
