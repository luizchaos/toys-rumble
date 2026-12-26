#ifndef GAME_IO_CSTATISTIC_H
#define GAME_IO_CSTATISTIC_H

#include "game/io/SaveData.h"
#include <map>
#include <memory>
#include <vector>

// Numbers that the game counts, by ID. The IDs of the game start at 0, and these are the negative ones:
#define STATISTIC_COUNTER_A (-200)
#define STATISTIC_COUNTER_B (-199)
#define STATISTIC_SYSTEM_FIRST (-100)
#define STATISTIC_SYSTEM_COUNT 3

class CStatistic {
public:
    typedef std::vector<SavedNumber> Numbers;

    static std::tr1::shared_ptr<CStatistic> Create(const Numbers& system, const Numbers& numbers,
                                                   const Numbers& usedMoves);
    void Export(Numbers& system, Numbers& numbers, Numbers& usedMoves);

    CStatistic();

    // The value is 0 when the ID is new or invalid
    int Get(int id);
    void Set(int id, int value);
    // The result stops at the limits of the type
    void Add(int id, int amount);
    // From now on, `Set` uses this value for greater ones
    void SetMaximum(int id, int maximum);

    bool IsMoveUsed(int move);
    void SetMoveUsed(int move, bool isUsed);
    int GetUsedMoveCount();

    // To undo the changes
    void Backup();
    void Restore();

private:
    int GetMaximum(int id);

    Numbers system_;
    Numbers systemBackup_;
    Numbers numbers_;
    Numbers numbersBackup_;
    Numbers usedMoves_; // One bit per move
    Numbers usedMovesBackup_;
    u32 counterBackup_[2];
    std::map<int, int> maximums_;
};

#endif
