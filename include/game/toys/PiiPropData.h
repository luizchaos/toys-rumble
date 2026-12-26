#ifndef GAME_TOYS_PIIPROPDATA_H
#define GAME_TOYS_PIIPROPDATA_H

#include "game/script/CValueTable.h"
#include "types.h"
#include <vector>

// The properties of all the kinds of toys. The scripts fill them.
class PiiPropData {
public:
    enum {
        ROW_COUNT = 508,
    };

    // The rows that a script changes
    enum FormRange {
        ONE_FORM = 0,
        ALL_FORMS = 1,
    };

    // The marks in a list of moves. The values after one of them belong to its group.
    enum MoveGroup {
        MOVES_BY_LEVEL = -6, // Pairs of a level and a move
        FIRST_MOVE_GROUP = -5,
        MOVE_GROUP_COUNT = 5,
    };

    PiiPropData();
    ~PiiPropData();

    void Reset();
    void SetColumnCount(int columnCount);
    void SetProperty(u16 species, u8 form, int range, int column, const NPpu::CValue& value,
                     const NPpu::CEngine* engine);
    const NPpu::CValue& GetProperty(u16 species, u8 form, int column) const;
    void SetMoves(u16 species, u8 form, int range, const std::vector<s16>& values);

    // The moves up to a level from 1 to 100, or all the moves of a group
    std::vector<s16> GetMoves(u16 species, u8 form, int levelOrGroup) const;

private:
    struct LevelMove {
        s16 level;
        s16 move;
    };

    struct Moves {
        std::vector<LevelMove> byLevel;
        std::vector<s16> groups[MOVE_GROUP_COUNT];
    };

    static bool IsBefore(const LevelMove& a, const LevelMove& b);

    std::vector<Moves> moves_;
    mutable CValueTable properties_;
};

#endif
