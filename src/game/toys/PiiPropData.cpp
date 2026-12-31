#include "game/toys/PiiPropData.h"
#include <algorithm>
#include <functional>

// The other forms of a species are in the rows after the last species
static int GetRow(int species, int form) {
    switch (species) {
    case 386:
        if (form != 0 && form <= 3) {
            return form + 495;
        }
        break;
    case 413:
        if (form != 0 && form <= 2) {
            return form + 498;
        }
        break;
    case 487:
        if (form != 0 && form <= 1) {
            return form + 500;
        }
        break;
    case 492:
        if (form != 0 && form <= 1) {
            return form + 501;
        }
        break;
    case 479:
        if (form != 0 && form <= 5) {
            return form + 502;
        }
        break;
    }
    return species;
}

PiiPropData::PiiPropData() : moves_(ROW_COUNT) {}

PiiPropData::~PiiPropData() {}

void PiiPropData::Reset() {
    std::vector<Moves> moves(ROW_COUNT);
    moves_.swap(moves);
    properties_.Clear();
}

void PiiPropData::SetColumnCount(int columnCount) {
    properties_.SetSize(ROW_COUNT, columnCount);
}

void PiiPropData::SetProperty(u16 species, u8 form, int range, int column, const NPpu::CValue& value,
                              const NPpu::CEngine* engine) {
    if (range == ALL_FORMS) {
        properties_.Set(species, column, value, engine);
        for (int i = 1;; ++i) {
            int row = GetRow(species, i);
            if (row == species) {
                break;
            }
            properties_.Set(row, column, value, engine);
        }
    } else {
        properties_.Set(GetRow(species, form), column, value, engine);
    }
}

const NPpu::CValue& PiiPropData::GetProperty(u16 species, u8 form, int column) const {
    return *const_cast<CValueTable&>(properties_).Get(GetRow(species, form), column);
}

bool PiiPropData::IsBefore(const LevelMove& a, const LevelMove& b) {
    if (a.level != b.level) {
        return a.level < b.level;
    }
    return a.move < b.move;
}

// The original compiler gave up on expanding calls in the next two functions
#pragma dont_inline on
void PiiPropData::SetMoves(u16 species, u8 form, int range, const std::vector<s16>& values) {
    Moves moves;
    int group = 0;
    LevelMove next = {0, 0};
    for (std::vector<s16>::const_iterator i = values.begin(); i != values.end(); ++i) {
        s16 value = *i;
        if (value < 0) {
            group = value;
        } else if (group == MOVES_BY_LEVEL) {
            if (next.level == 0) {
                next.level = value;
            } else {
                next.move = value;
                moves.byLevel.push_back(next);
                next.level = 0;
            }
        } else {
            moves.groups[group - FIRST_MOVE_GROUP].push_back(value);
        }
    }
    std::sort(moves.byLevel.begin(), moves.byLevel.end(), IsBefore);
    for (int i = 0; i < MOVE_GROUP_COUNT; ++i) {
        std::sort(moves.groups[i].begin(), moves.groups[i].end());
    }

    if (range == ALL_FORMS) {
        moves_[species] = moves;
        for (int i = 1;; ++i) {
            int row = GetRow(species, i);
            if (row == species) {
                break;
            }
            moves_[row] = moves;
        }
    } else {
        moves_[GetRow(species, form)] = moves;
    }
}

std::vector<s16> PiiPropData::GetMoves(u16 species, u8 form, int levelOrGroup) const {
    const Moves& moves = moves_[GetRow(species, form)];
    std::vector<s16> result;
    if (1 <= levelOrGroup && levelOrGroup <= 100) {
        result.reserve(moves.byLevel.size());
        for (std::vector<LevelMove>::const_iterator i = moves.byLevel.begin(); i != moves.byLevel.end(); ++i) {
            if (levelOrGroup < i->level) {
                break;
            }
            result.push_back(i->move);
        }
    } else if (levelOrGroup == MOVES_BY_LEVEL) {
        result.reserve(moves.byLevel.size());
        for (std::vector<LevelMove>::const_iterator i = moves.byLevel.begin(); i != moves.byLevel.end(); ++i) {
            result.push_back(i->move);
        }
    } else if (FIRST_MOVE_GROUP <= levelOrGroup && levelOrGroup < 0) {
        result = moves.groups[levelOrGroup - FIRST_MOVE_GROUP];
    }
    return result;
}
#pragma dont_inline reset
