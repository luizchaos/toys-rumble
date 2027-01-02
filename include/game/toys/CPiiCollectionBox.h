#ifndef GAME_TOYS_CPIICOLLECTIONBOX_H
#define GAME_TOYS_CPIICOLLECTIONBOX_H

#include "game/io/SaveData.h"
#include <memory>
#include <vector>

// What the player did with each species
class CPiiCollectionBox {
public:
    enum State {
        STATE_UNKNOWN = 0,
        STATE_SEEN = 1,
        STATE_DEFEATED = 2,
        STATE_OWNED = 3,
    };

    enum {
        SPECIES_COUNT = 496,
        DIFFICULTY_COUNT = 3,
    };

    CPiiCollectionBox();

    void Record(u16 species, u8 form, int state, bool isRare);
    int GetState(u16 species) __attribute__((nothrow));
    u32 GetForms(u16 species);
    u32 GetRareForms(u16 species);
    void SetRank(u16 species, int difficulty, int rank); // Keeps the best one
    int GetBestRank(u16 species, int difficulty);
    int GetDefeatCount(u16 species);

    void Save(std::vector<SavedSpecies>& saved);
    static std::tr1::shared_ptr<CPiiCollectionBox> Load(const std::vector<SavedSpecies>& saved);

    // Those with more defeats come first
    std::vector<u16> GetSpeciesByDefeatCount();

    void KeepCopy();
    void RestoreCopy();

private:
    struct Entry {
        Entry() : state(STATE_UNKNOWN), defeatCount(0), forms(0), rareForms(0) {
            for (int i = 0; i < DIFFICULTY_COUNT; ++i) {
                bestRanks[i] = 0;
            }
        }

        int state;
        int bestRanks[DIFFICULTY_COUNT];
        int defeatCount;
        u32 forms;
        u32 rareForms;
    };

    Entry* GetEntry(u16 species) const { return const_cast<Entry*>(&entries_[species]); }
    static bool HasMoreDefeats(const Entry* a, const Entry* b);

    std::vector<Entry> entries_;
    std::vector<Entry> copy_;
};

#endif
