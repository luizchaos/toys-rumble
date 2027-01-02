#ifndef GAME_SESSION_CBATTLEROYALBOX_H
#define GAME_SESSION_CBATTLEROYALBOX_H

#include "game/io/SaveData.h"
#include <memory>
#include <vector>

// The result of the player in one Battle Royale
class CBattleRoyalData {
public:
    explicit CBattleRoyalData(float bestTime = -1.0f) : bestTime_(bestTime) {}
    ~CBattleRoyalData() {}

    bool UpdateBestTime(float time); // Returns whether it is a new record
    float GetBestTime() const { return bestTime_; }

private:
    float bestTime_; // Negative for none
};

// The results of all of them
class CBattleRoyalBox {
public:
    enum {
        MODE_COUNT = 3,
        AREA_COUNT = 5,
    };

    CBattleRoyalBox();
    explicit CBattleRoyalBox(const std::vector<SavedBattleRoyal>& saved);

    std::tr1::shared_ptr<CBattleRoyalData> GetData(int mode, int area) const;
    void Save(std::vector<SavedBattleRoyal>& saved);
    static std::tr1::shared_ptr<CBattleRoyalBox> Load(const std::vector<SavedBattleRoyal>& saved);

private:
    std::tr1::shared_ptr<CBattleRoyalData> data_[MODE_COUNT][AREA_COUNT];
};

std::tr1::shared_ptr<CBattleRoyalData> CreateBattleRoyalData(const float& bestTime);

#endif
