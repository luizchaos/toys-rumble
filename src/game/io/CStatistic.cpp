#include "game/io/CStatistic.h"
#include <algorithm>
#include <limits.h>

#define BITS_PER_NUMBER 32

namespace {

// Makes `index` valid
void Grow(CStatistic::Numbers& numbers, u32 index) {
    const u32 oldSize = numbers.size();
    if (oldSize <= index) {
        numbers.resize(index + 1);
        for (u32 i = oldSize; i < index; i++) {
            numbers[i].value = 0;
        }
    }
}

} // namespace

CStatistic::CStatistic() {}

int CStatistic::Get(int id) {
    if (id < 0) {
        if (STATISTIC_SYSTEM_FIRST <= id && id < STATISTIC_SYSTEM_FIRST + STATISTIC_SYSTEM_COUNT) {
            u32 index = id - STATISTIC_SYSTEM_FIRST;
            if (index < system_.size()) {
                return system_[index].value;
            }
            return 0;
        }
        if (id == STATISTIC_COUNTER_A) {
            return GetSaveSlot(-1)->data_.firstCounter;
        }
        if (id == STATISTIC_COUNTER_B) {
            return GetSaveSlot(-1)->data_.secondCounter;
        }
        return 0;
    }
    if (static_cast<u32>(id) < numbers_.size()) {
        return numbers_[id].value;
    }
    return 0;
}

// The code of `Grow` makes this function too large for the compiler to inline anything
#pragma dont_inline on
void CStatistic::Set(int id, int value) {
    long maximum;
    long newValue = value;
    maximum = GetMaximum(id);
    newValue = std::min(maximum, newValue);

    if (id < 0) {
        if (STATISTIC_SYSTEM_FIRST <= id && id < STATISTIC_SYSTEM_FIRST + STATISTIC_SYSTEM_COUNT) {
            u32 index = id - STATISTIC_SYSTEM_FIRST;
            Grow(system_, index);
            system_[index].value = newValue;
        } else if (id == STATISTIC_COUNTER_A) {
            GetSaveSlot(-1)->data_.firstCounter = newValue;
        } else if (id == STATISTIC_COUNTER_B) {
            GetSaveSlot(-1)->data_.secondCounter = newValue;
        } else {
            return;
        }
    } else {
        Grow(numbers_, id);
        numbers_[id].value = newValue;
    }
}
#pragma dont_inline reset

void CStatistic::Add(int id, int amount) {
    int value = Get(id);
    long limit = INT_MAX;
    long result;
    if (amount > 0) {
        int sum = value + amount;
        if (value < sum) {
            result = sum;
        } else {
            result = limit;
        }
    } else if (amount < 0) {
        int sum = value + amount;
        if (value > sum) {
            // A mistake of the original: the result is always the limit
            result = std::max<long>(sum, limit);
        } else {
            result = INT_MIN;
        }
    } else {
        result = value;
    }
    Set(id, result);
}

void CStatistic::SetMaximum(int id, int maximum) {
    maximums_[id] = maximum;
}

int CStatistic::GetMaximum(int id) {
    std::map<int, int>::iterator found = maximums_.find(id);
    return found != maximums_.end() ? found->second : INT_MAX;
}

bool CStatistic::IsMoveUsed(int move) {
    u32 index = move / BITS_PER_NUMBER;
    u32 bit = 1 << (move % BITS_PER_NUMBER);
    if (index < usedMoves_.size()) {
        return (usedMoves_[index].value & bit) != 0;
    }
    return false;
}

void CStatistic::SetMoveUsed(int move, bool isUsed) {
    if (move != 0) {
        u32 index = move / BITS_PER_NUMBER;
        u32 bit = 1 << (move % BITS_PER_NUMBER);
        Grow(usedMoves_, index);
        if (isUsed) {
            usedMoves_[index].value |= bit;
        } else {
            // A mistake of the original: it reads the wrong numbers
            usedMoves_[index].value = numbers_[index].value & ~bit;
        }
    }
}

int CStatistic::GetUsedMoveCount() {
    int count = 0;
    for (Numbers::iterator number = usedMoves_.begin(); number != usedMoves_.end(); ++number) {
        u32 bits = number->value;
        if (bits != 0) {
            for (int i = 0; i < BITS_PER_NUMBER; i++) {
                if (bits & (1 << i)) {
                    count++;
                }
            }
        }
    }
    return count;
}

void CStatistic::Backup() {
    systemBackup_ = system_;
    numbersBackup_ = numbers_;
    usedMovesBackup_ = usedMoves_;
    counterBackup_[0] = GetSaveSlot(-1)->data_.firstCounter;
    counterBackup_[1] = GetSaveSlot(-1)->data_.secondCounter;
}

void CStatistic::Restore() {
    system_ = systemBackup_;
    numbers_ = numbersBackup_;
    usedMoves_ = usedMovesBackup_;
    GetSaveSlot(-1)->data_.firstCounter = counterBackup_[0];
    GetSaveSlot(-1)->data_.secondCounter = counterBackup_[1];
}

void CStatistic::Export(Numbers& system, Numbers& numbers, Numbers& usedMoves) {
    system = system_;
    numbers = numbers_;
    usedMoves = usedMoves_;
}

std::tr1::shared_ptr<CStatistic> CStatistic::Create(const Numbers& system, const Numbers& numbers,
                                                    const Numbers& usedMoves) {
    std::tr1::shared_ptr<CStatistic> statistic(new CStatistic);
    statistic->system_ = system;
    statistic->numbers_ = numbers;
    statistic->usedMoves_ = usedMoves;
    return statistic;
}
