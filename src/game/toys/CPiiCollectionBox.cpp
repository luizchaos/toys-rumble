#include "game/toys/CPiiCollectionBox.h"

#include <algorithm>

namespace {

const int MAX_DEFEAT_COUNT = 9999999;

}

CPiiCollectionBox::CPiiCollectionBox() {
    entries_.resize(SPECIES_COUNT);
}

void CPiiCollectionBox::Record(u16 species, u8 form, int state, bool isRare) {
    Entry* entry = GetEntry(species);
    if (entry->state < state) {
        entry->state = state;
    }

    if (state == STATE_OWNED) {
        if (isRare) {
            entry->rareForms |= 1 << (form % 32);
        } else {
            entry->forms |= 1 << (form % 32);
        }
    }
    if (state == STATE_DEFEATED) {
        entry->defeatCount = std::min(entry->defeatCount + 1, MAX_DEFEAT_COUNT);
    }
}

int CPiiCollectionBox::GetState(u16 species) {
    return entries_[species].state;
}

u32 CPiiCollectionBox::GetForms(u16 species) {
    return entries_[species].forms;
}

u32 CPiiCollectionBox::GetRareForms(u16 species) {
    return entries_[species].rareForms;
}

void CPiiCollectionBox::SetRank(u16 species, int difficulty, int rank) {
    Entry& entry = entries_[species];
    if (entry.bestRanks[difficulty] < rank) {
        entry.bestRanks[difficulty] = rank;
    }
}

int CPiiCollectionBox::GetBestRank(u16 species, int difficulty) {
    return entries_[species].bestRanks[difficulty];
}

int CPiiCollectionBox::GetDefeatCount(u16 species) {
    return entries_[species].defeatCount;
}

void CPiiCollectionBox::Save(std::vector<SavedSpecies>& saved) {
    std::vector<SavedSpecies> all;
    all.reserve(SPECIES_COUNT);

    SavedSpecies one;
    for (u16 species = 0; species < SPECIES_COUNT; ++species) {
        const Entry* entry = &entries_[species];
        one.state = entry->state;
        one.bestRank0 = entry->bestRanks[0];
        one.bestRank1 = entry->bestRanks[1];
        one.bestRank2 = entry->bestRanks[2];
        one.hasFirstRareForm = false;
        one.reserved = 0;
        one.defeatCount = entry->defeatCount;
        one.forms = entry->forms;
        one.rareForms = entry->rareForms;
        all.push_back(one);
    }
    saved.swap(all);
}

std::tr1::shared_ptr<CPiiCollectionBox> CPiiCollectionBox::Load(const std::vector<SavedSpecies>& saved) {
    std::tr1::shared_ptr<CPiiCollectionBox> box(new CPiiCollectionBox);
    for (u16 species = 1; species < SPECIES_COUNT; ++species) {
        if (species < saved.size()) {
            const SavedSpecies& one = saved[species];
            Entry& entry = box->entries_[species];
            entry.state = one.state;
            entry.bestRanks[0] = one.bestRank0;
            entry.bestRanks[1] = one.bestRank1;
            entry.bestRanks[2] = one.bestRank2;
            entry.defeatCount = one.defeatCount;
            entry.forms = one.forms;
            entry.rareForms = one.rareForms;
            if (one.hasFirstRareForm) {
                entry.rareForms |= 1;
            }
        }
    }
    return box;
}

bool CPiiCollectionBox::HasMoreDefeats(const Entry* a, const Entry* b) {
    if (a->defeatCount != b->defeatCount) {
        return a->defeatCount > b->defeatCount;
    }
    return a < b;
}

std::vector<u16> CPiiCollectionBox::GetSpeciesByDefeatCount() {
    std::vector<Entry*> entries;
    entries.reserve(entries_.size());
    for (std::vector<Entry>::iterator entry = entries_.begin(); entry != entries_.end(); ++entry) {
        if (entry != entries_.begin()) {
            entries.push_back(&*entry);
        }
    }
    std::sort(entries.begin(), entries.end(), HasMoreDefeats);

    std::vector<u16> species;
    species.reserve(entries.size());
    for (std::vector<Entry*>::iterator entry = entries.begin(); entry != entries.end(); ++entry) {
        species.push_back(*entry - &entries_[0]);
    }
    return species;
}

void CPiiCollectionBox::KeepCopy() {
    copy_ = entries_;
}

void CPiiCollectionBox::RestoreCopy() {
    entries_ = copy_;
}
