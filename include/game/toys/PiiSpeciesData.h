#ifndef GAME_TOYS_PIISPECIESDATA_H
#define GAME_TOYS_PIISPECIESDATA_H

#include "types.h"

// What is the same in all the toys of one kind
class PiiSpeciesData {
public:
    enum Sex {
        SEX_MALE = 0,
        SEX_FEMALE = 1,
        SEX_NONE = 2,
    };

    int GetSpecies() const;
    int GetForm() const;
    int GetBoneType() const;
    int GetFlyHeight() const;
    bool IsFlying() const { return GetFlyHeight() != 0; }
    int GetSize() const;
    float GetModelScale() const;
    float GetMotionRate() const;
    int GetFirstType() const;
    int GetSecondType() const;
    u32 GetFemaleRate() const;
    int IsScaledAsBoss() const;
    u32 GetDefaultSex() const;
    const char* GetModelName(int sex) const;
    float GetWalkSpeed() const;
    float GetWalkMotionRate() const;
    const wchar_t* GetName() const;
    int GetEffect(int attackType) const;

    bool IsMaleOnly() const { return static_cast<u8>(GetFemaleRate()) == 0; }
    bool IsFemaleOnly() const { return static_cast<u8>(GetFemaleRate()) == 254; }
    bool HasNoSex() const { return static_cast<u8>(GetFemaleRate()) == 255; }

private:
    u16 species_ : 9;
    u8 form_ : 5;
    u8 : 2;
    u8 boneType_ : 4;
    u8 flyHeight_ : 2;
    u8 : 2;
    u8 size_ : 3;
    u8 : 5;
    u16 scalePercent_ : 10;
    u16 : 6;
    u8 motionRatePercent_ : 7;
    u8 : 1;
    u8 firstType_ : 5;
    u8 : 3;
    u8 secondType_ : 5;
    u8 : 3;
    u8 femaleRate_; // Of 254. The value 255 is for those without sex.
    u8 isScaledAsBoss_ : 1;
    u8 isUsuallyMale_ : 1;
    u8 : 6;
    const char* modelNames_[2];
    float walkSpeed_;
    float walkMotionRate_;
};

bool IsValidSpecies(u16 species);
bool IsValidForm(u16 species, int form);
const PiiSpeciesData* GetSpeciesData(u16 species, int form);
// From 0 to 4. The value 3 is the normal one.
int GetTypeEffect(int attackType, int defenseType);
int GetVoiceID(u16 species, u16 form);

#endif
