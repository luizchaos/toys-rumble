#ifndef GAME_IO_SAVEDATA_H
#define GAME_IO_SAVEDATA_H

#include "types.h"

// One number of the statistics
struct SavedNumber {
    u32 value;
};

// The result in one Battle Royale
struct SavedBattleRoyal {
    float bestTime;
};

// What the player did with one species
struct SavedSpecies {
    u32 state : 3;
    u32 bestRank0 : 3; // For each difficulty
    u32 bestRank1 : 3;
    u32 bestRank2 : 3;
    u8 hasFirstRareForm : 1;
    u32 reserved : 19;
    u32 defeatCount;
    u32 forms; // One bit for each form
    u32 rareForms;
};

// One toy of the player
struct SavedToy {
    u16 species : 9;
    u16 form : 5;
    u16 sex : 2;
    u16 attacks[2];
    u16 level;
    u16 bonusLow[4]; // Health, attack, defense and speed
    u16 title;
    u16 flags;
    u32 seed;
    u16 bonusHigh[4];
    u32 timeHigh;
    u32 timeLow;
    u32 ownerID;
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
