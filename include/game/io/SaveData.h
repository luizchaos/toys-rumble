#ifndef GAME_IO_SAVEDATA_H
#define GAME_IO_SAVEDATA_H

#include "types.h"
#include <stddef.h>
#include <string.h>
#include <vector>

// One number of the statistics
struct SavedNumber {
    u32 value;
};

// The result in one Battle Royale
struct SavedBattleRoyal {
    float bestTime;
};

class SavedBattleRoyals : public std::vector<SavedBattleRoyal> {};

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

class SavedToys : public std::vector<SavedToy> {};

// One map of one difficulty
class SavedMap {
public:
    SavedMap() : value_(0) {}

    bool HasFlags(u32 flags) const { return (value_ & flags) == flags; }
    void SetFlags(u32 flags) { value_ |= flags; }

    int GetClearCount() const { return value_ >> 22; }
    void AddClear() {
        u32 count = (value_ >> 22) + 1;
        if (count < 1024) {
            value_ = (value_ & 0x3FFFFF) | (count << 22);
        }
    }

private:
    u32 value_;
};

struct SavedPassword {
    int password;
};

// Makes the compiler write a function that copies the members one by one
struct CopiedByMember {
    CopiedByMember() {}
    CopiedByMember(CopiedByMember&) {}
};

struct SavedGame : CopiedByMember {
    enum {
        DIFFICULTY_COUNT = 3,
        AREA_COUNT = 5,
        STAGE_COUNT = 8,
        MAP_COUNT = 10,
    };

    u32 flags[2]; // See IsGameFlagSet
    u32 money;
    s8 rank;
    s8 collectionLevel;
    s8 area;
    s8 mode;
    SavedMap maps[DIFFICULTY_COUNT][AREA_COUNT][STAGE_COUNT][MAP_COUNT];
    u32 firstCounter; // The statistics have IDs for these two
    u32 secondCounter;
    s64 time;
    u32 ownerID;
    u32 saveSeconds; // The date of the last save
    u16 ticketSpecies;
    u8 ticketForm;
    u8 reserved;
    u32 consoleIDHigh;
    u16 consoleIDLow;
    s8 extraBattleRoyalMaxRound;
    s8 extraBattleRoyalRound;
    u32 leaderIDHigh;
    u16 leaderSpecies;
    s8 normalArea;
    s8 extraArea;
    u32 leaderIDLow;
};

// The file is a tree. Each record has some data and lists of other records, and each list starts with its kind.
enum SaveListKind {
    SAVE_LIST_END,
    SAVE_LIST_TOYS,
    SAVE_LIST_BATTLE_ROYALS,
    SAVE_LIST_SLOTS,
    SAVE_LIST_SYSTEM_NUMBERS,
    SAVE_LIST_NUMBERS,
    SAVE_LIST_USED_MOVES,
    SAVE_LIST_SPECIES,
    SAVE_LIST_PASSWORDS,
};

class SD_PiiPersonalData;
class SD_BattleRoyalData;
class SD_StatisticValue;
class SD_PiiCollectionData;
class UsedPassword;
class SlotData;

// A record of the file. It has only some of the lists.
class VectorStructs {
public:
    virtual std::vector<SD_PiiPersonalData>* GetToys() { return NULL; }
    virtual std::vector<SD_PiiCollectionData>* GetSpecies() { return NULL; }
    virtual std::vector<SD_BattleRoyalData>* GetBattleRoyals() { return NULL; }
    virtual std::vector<SlotData>* GetSlots() { return NULL; }
    virtual std::vector<SD_StatisticValue>* GetSystemNumbers() { return NULL; }
    virtual std::vector<SD_StatisticValue>* GetNumbers() { return NULL; }
    virtual std::vector<SD_StatisticValue>* GetUsedMoves() { return NULL; }
    virtual std::vector<UsedPassword>* GetPasswords() { return NULL; }
};

class SD_PiiPersonalData : public VectorStructs {
public:
    typedef SavedToy Data;

    SD_PiiPersonalData() { Clear(); }

    static u16 GetDataSize() { return sizeof(Data); }
    void Clear() { memset(&data_, 0, sizeof(data_)); }

    Data data_;

    static SaveListKind sLists[1];
};

class SD_BattleRoyalData : public VectorStructs {
public:
    typedef SavedBattleRoyal Data;

    SD_BattleRoyalData() { Clear(); }

    static u16 GetDataSize() { return sizeof(Data); }
    void Clear() { memset(&data_, 0, sizeof(data_)); }

    Data data_;

    static SaveListKind sLists[1];
};

class SD_StatisticValue : public VectorStructs {
public:
    typedef SavedNumber Data;

    SD_StatisticValue() { Clear(); }

    static u16 GetDataSize() { return sizeof(Data); }
    void Clear() { memset(&data_, 0, sizeof(data_)); }

    Data data_;

    static SaveListKind sLists[1];
};

class SD_PiiCollectionData : public VectorStructs {
public:
    typedef SavedSpecies Data;

    SD_PiiCollectionData() { Clear(); }

    static u16 GetDataSize() { return sizeof(Data); }
    void Clear() { memset(&data_, 0, sizeof(data_)); }

    Data data_;

    static SaveListKind sLists[1];
};

class UsedPassword : public VectorStructs {
public:
    typedef SavedPassword Data;

    UsedPassword() { Clear(); }

    static u16 GetDataSize() { return sizeof(Data); }
    void Clear() { memset(&data_, 0, sizeof(data_)); }

    Data data_;

    static SaveListKind sLists[1];
};

// One of the games that the player saved
class SlotData : public VectorStructs {
public:
    typedef SavedGame Data;

    SlotData() { Clear(); }
    SlotData(const SlotData& other);

    static u16 GetDataSize() { return sizeof(Data); }
    void Clear() { memset(&data_, 0, sizeof(data_)); }

    virtual std::vector<SD_PiiPersonalData>* GetToys() { return &toys_; }
    virtual std::vector<SD_PiiCollectionData>* GetSpecies() { return &species_; }
    virtual std::vector<SD_BattleRoyalData>* GetBattleRoyals() { return &battleRoyals_; }
    virtual std::vector<SD_StatisticValue>* GetSystemNumbers() { return &systemNumbers_; }
    virtual std::vector<SD_StatisticValue>* GetNumbers() { return &numbers_; }
    virtual std::vector<SD_StatisticValue>* GetUsedMoves() { return &usedMoves_; }
    virtual std::vector<UsedPassword>* GetPasswords() { return &passwords_; }

    Data data_;
    std::vector<SD_PiiPersonalData> toys_;
    std::vector<SD_PiiCollectionData> species_;
    std::vector<SD_BattleRoyalData> battleRoyals_;
    std::vector<SD_StatisticValue> systemNumbers_;
    std::vector<SD_StatisticValue> numbers_;
    std::vector<SD_StatisticValue> usedMoves_;
    std::vector<UsedPassword> passwords_;

    static SaveListKind sLists[8];
};

// The original compiler gave up on expanding calls here
#pragma dont_inline on
inline SlotData::SlotData(const SlotData& other)
    : VectorStructs(other), data_(const_cast<Data&>(other.data_)), toys_(other.toys_), species_(other.species_),
      battleRoyals_(other.battleRoyals_), systemNumbers_(other.systemNumbers_), numbers_(other.numbers_),
      usedMoves_(other.usedMoves_), passwords_(other.passwords_) {}
#pragma dont_inline reset

// The whole file
class SaveData : public VectorStructs {
public:
    struct Data {
        u8 slot; // In use
        u8 option;
        u32 slotDigests[3][5];
    };

    SaveData() { Clear(); }

    static u16 GetDataSize() { return sizeof(Data); }
    void Clear() { memset(&data_, 0, sizeof(data_)); }

    virtual std::vector<SlotData>* GetSlots() { return &slots_; }

    Data data_;
    std::vector<SlotData> slots_;

    static SaveListKind sLists[2];
};

enum SaveStep {
    SAVE_ALL,
    SAVE_AGAIN, // To have a backup of the first save
    SAVE_WITHOUT_BACKUP,
    SAVE_WRITE, // To a temporary file
    SAVE_COMMIT,
};

enum LoadResult {
    LOAD_OK,
    LOAD_NO_FILE = 101,
    LOAD_EMPTY_FILE,
    LOAD_BAD_DIGEST,
    LOAD_SHORT_FILE,
    LOAD_OTHER_VERSION,
};

// Only a fiber can call these. The functions show the errors to the player.
bool Save(int step);
int Load(bool isBackup); // Returns a LoadResult, and leaves new data after an error
void DeleteSaveFiles();
bool CheckSaveSpace();

int GetSlotIndex();
void SetSlotIndex(int index);
SlotData* GetSaveSlot(int index); // -1 is the slot in use
void ResetSaveSlot(int index);

// Of the slot in use
bool IsGameFlagSet(int flag);
void SetGameFlag(int flag, int value);

int GetSavedOption();
void SetSavedOption(int option);

#endif
