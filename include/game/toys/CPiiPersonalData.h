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
        FLAG_SELLING = 1 << 20,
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
