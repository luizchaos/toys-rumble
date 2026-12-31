#ifndef GAME_TOYS_CPIIPERSONALDATA_H
#define GAME_TOYS_CPIIPERSONALDATA_H

#include "game/io/SaveData.h"
#include "game/script/CPpuRegister.h"
#include "game/toys/PiiSpeciesData.h"
#include <memory>

class CPpuEnv;

// What each toy has of its own
class CPiiPersonalData : public std::tr1::enable_shared_from_this<CPiiPersonalData> {
public:
    // The save data has only the first 16
    enum Flag {
        FLAG_FAVORITE = 1 << 1,
        FLAG_IN_TEAM = 1 << 16,
        FLAG_IN_REMOTE = 1 << 17, // It is in the memory of a controller
        FLAG_ABILITY_HIDDEN = 1 << 18,
        FLAG_NEWLY_SHOWN = 1 << 19,
        FLAG_SELLING = 1 << 20,
        FLAG_BOSS_HEALTH_HIDDEN = 1 << 30,
        FLAG_BOSS = 1 << 31,
    };

    CPiiPersonalData(u32 id, u32 ownerID, const PiiSpeciesData* speciesData, u32 sex);
    ~CPiiPersonalData();

    void SetOwnerID(u32 id);
    int GetLook() const; // For the lists of toys
    void SetSeed(u32 seed);
    void ChangeSeed();
    bool HasRareColor() const;
    void SetRareColor();
    void SetNormalColor();
    void SetTime(const s64& time);
    void SetAttack(int index, int id);
    int GetAttack(int index) const;
    void SetHealth(int health);
    float GetHealthRate();
    void ClearDamage();
    void ClearHeal();
    void FillHealth();
    void SetMaxHealth(int value);
    void SetHealthBonus(int value);
    void SetLevel(int value);
    void SetLimitedLevel(int value);
    void SetPower(int value);
    void SetPowerBonus(int value);
    void SetDefense(int value);
    void SetDefenseBonus(int value);
    void SetSpeed(int value);
    void SetSpeedBonus(int value);
    void SetBattlePoints(int value);
    void SetGroup(int value);
    void SetTitle(int value);
    const wchar_t* GetTitleText() const;
    void SetBoss(bool isBoss);
    void SetFavorite(bool isFavorite);
    void SetSelling(bool isSelling);
    void SetPrice(int value);

    void Save(SavedToy& saved);
    static std::tr1::shared_ptr<CPiiPersonalData> Load(u32 id, const SavedToy& saved);

    // Runs the script that calculates the values from the level
    void RunInitScript(int mode, const std::tr1::shared_ptr<CPpuEnv>& environment);

    int GetID() const { return id_; }
    u32 GetOwnerID() const { return ownerID_; }
    u32 GetSeed() const { return seed_; }
    const PiiSpeciesData* GetSpeciesData() const { return speciesData_; }
    int GetSex() const { return sex_; }
    int GetTitle() const { return title_; }
    int GetHealth() const { return health_; }
    int GetMaxHealth() const { return maxHealth_; }
    int GetHealthBonus() const { return healthBonus_; }
    int GetDamage() const { return damage_; }
    int GetHeal() const { return heal_; }
    int GetLevel() const { return level_; }
    int GetLimitedLevel() const { return limitedLevel_; }
    int GetPower() const { return power_; }
    int GetPowerBonus() const { return powerBonus_; }
    int GetDefense() const { return defense_; }
    int GetDefenseBonus() const { return defenseBonus_; }
    int GetSpeed() const { return speed_; }
    int GetSpeedBonus() const { return speedBonus_; }
    int GetBattlePoints() const { return battlePoints_; }
    int GetPrice() const { return price_; }
    const s64& GetTime() const { return time_; }
    int GetGroup() const { return group_; }
    CPpuRegister* GetRegister() { return &register_; }

    bool HasFlag(u32 flag) const { return (flags_ & flag) != 0; }
    bool HasFlag(u32 flag) { return (flags_ & flag) != 0; }
    void SetFlag(u32 flag, bool isSet) {
        if (isSet) {
            flags_ |= flag;
        } else {
            flags_ &= ~flag;
        }
    }
    bool IsBoss() const { return HasFlag(FLAG_BOSS); }
    bool IsBossHealthHidden() const { return HasFlag(FLAG_BOSS_HEALTH_HIDDEN); }
    void SetBossHealthHidden(bool isHidden) { SetFlag(FLAG_BOSS_HEALTH_HIDDEN, isHidden); }
    bool IsFavorite() const { return HasFlag(FLAG_FAVORITE); }
    bool IsSelling() const { return HasFlag(FLAG_SELLING); }
    bool IsNewlyShown() const { return HasFlag(FLAG_NEWLY_SHOWN); }
    void SetNewlyShown(bool isNew) { SetFlag(FLAG_NEWLY_SHOWN, isNew); }
    bool IsAbilityHidden() const { return HasFlag(FLAG_ABILITY_HIDDEN); }
    bool IsAbilityHidden() { return HasFlag(FLAG_ABILITY_HIDDEN); }
    void SetAbilityHidden(bool isHidden) { SetFlag(FLAG_ABILITY_HIDDEN, isHidden); }
    void SetInTeam(bool isInTeam) { SetFlag(FLAG_IN_TEAM, isInTeam); }
    void SetInRemote(bool isInRemote) { SetFlag(FLAG_IN_REMOTE, isInRemote); }
    bool IsInRemote() const { return HasFlag(FLAG_IN_REMOTE); }

private:
    u32 flags_;
    int id_;
    const PiiSpeciesData* speciesData_;
    int sex_;
    int attacks_[2];
    int level_;
    int healthBonus_;
    int powerBonus_;
    int defenseBonus_;
    int speedBonus_;
    int title_;
    u32 seed_; // With the ID of the owner, it decides the color
    s64 time_;
    u32 ownerID_;
    CPpuRegister register_;
    int maxHealth_;
    int power_;
    int defense_;
    int speed_;
    int battlePoints_;
    int limitedLevel_;
    int health_;
    int damage_;
    int heal_;
    int price_;
    int group_;
};

#endif
