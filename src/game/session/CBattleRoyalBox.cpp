#include "game/session/CBattleRoyalBox.h"

float GetNoBattleRoyalTime() {
    return -1.0f;
}

bool CBattleRoyalData::UpdateBestTime(float time) {
    if (bestTime_ < 0.0f) {
        bestTime_ = time;
        return true;
    }
    if (time < bestTime_) {
        bestTime_ = time;
        return true;
    }
    return false;
}

std::tr1::shared_ptr<CBattleRoyalData> CreateBattleRoyalData(const float& bestTime) {
    return std::tr1::shared_ptr<CBattleRoyalData>(new CBattleRoyalData(bestTime));
}

// Not used, so the linker removes it
CBattleRoyalBox::CBattleRoyalBox() {
    for (int mode = 0; mode < MODE_COUNT; ++mode) {
        for (int area = 0; area < AREA_COUNT; ++area) {
            data_[mode][area].reset(new CBattleRoyalData());
        }
    }
}

CBattleRoyalBox::CBattleRoyalBox(const std::vector<SavedBattleRoyal>& saved) {
    std::vector<SavedBattleRoyal>& all = const_cast<std::vector<SavedBattleRoyal>&>(saved);
    std::vector<SavedBattleRoyal>::iterator one = all.begin();
    for (int mode = 0; mode < MODE_COUNT; ++mode) {
        for (int area = 0; area < AREA_COUNT; ++area) {
            if (one == all.end()) {
                data_[mode][area].reset(new CBattleRoyalData());
            } else {
                data_[mode][area] = CreateBattleRoyalData(one->bestTime);
                ++one;
            }
        }
    }
}

std::tr1::shared_ptr<CBattleRoyalData> CBattleRoyalBox::GetData(int mode, int area) const {
    return data_[mode][area];
}

void CBattleRoyalBox::Save(std::vector<SavedBattleRoyal>& saved) {
    std::vector<SavedBattleRoyal> all;
    all.reserve(MODE_COUNT * AREA_COUNT);
    for (int mode = 0; mode < MODE_COUNT; ++mode) {
        for (int area = 0; area < AREA_COUNT; ++area) {
            SavedBattleRoyal one;
            one.bestTime = data_[mode][area]->GetBestTime();
            all.push_back(one);
        }
    }
    saved.swap(all);
}

std::tr1::shared_ptr<CBattleRoyalBox> CBattleRoyalBox::Load(const std::vector<SavedBattleRoyal>& saved) {
    std::tr1::shared_ptr<CBattleRoyalBox> box(new CBattleRoyalBox(saved));
    return box;
}
