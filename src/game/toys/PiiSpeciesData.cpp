#include "game/toys/PiiSpeciesData.h"

#include "game/text/Message.h"

extern const PiiSpeciesData gSpeciesData[560];
extern const u16 gFirstForms[508]; // The place of the first form of each species in the other table

int GetTypeEffect(int attackType, int defenseType);

namespace {

// The effect of an attack on a toy with two types. The values are 0 and from 2 to 5, and 3 is the usual one.
s8 sEffectsOfTwo[5][5] = {
    {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 1, 2, 3}, {0, 0, 2, 3, 4}, {0, 0, 3, 4, 5},
};

} // namespace

bool IsValidSpecies(u16 species) {
    int number = species;
    return number >= 1U && number <= 495U;
}

bool IsValidForm(u16 species, int form) {
    if (!IsValidSpecies(species)) {
        return false;
    }
    if (species == 201) {
        return static_cast<u32>(form) <= 27;
    }
    if (species == 351) {
        return static_cast<u32>(form) <= 3;
    }
    if (species == 386) {
        return static_cast<u32>(form) <= 3;
    }
    if (species == 412) {
        return static_cast<u32>(form) <= 2;
    }
    if (species == 413) {
        return static_cast<u32>(form) <= 2;
    }
    if (species == 421) {
        return static_cast<u32>(form) <= 1;
    }
    if (species == 422) {
        return static_cast<u32>(form) <= 1;
    }
    if (species == 423) {
        return static_cast<u32>(form) <= 1;
    }
    if (species == 492) {
        return static_cast<u32>(form) <= 1;
    }
    if (species == 479) {
        return static_cast<u32>(form) <= 5;
    }
    if (species == 487) {
        return static_cast<u32>(form) <= 1;
    }
    if (species == 493) {
        return static_cast<u32>(form) <= 17;
    }
    if (species == 494) {
        return static_cast<u32>(form) <= 1;
    }
    return form == 0;
}

const PiiSpeciesData* GetSpeciesData(u16 species, int form) {
    return &gSpeciesData[gFirstForms[species] + form];
}

int PiiSpeciesData::GetSpecies() const {
    return species_;
}

int PiiSpeciesData::GetForm() const {
    return form_;
}

int PiiSpeciesData::GetBoneType() const {
    return boneType_;
}

int PiiSpeciesData::GetFlyHeight() const {
    return flyHeight_;
}

int PiiSpeciesData::GetSize() const {
    return size_;
}

float PiiSpeciesData::GetModelScale() const {
    return scalePercent_ == 100 ? 1.0f : 0.01f * scalePercent_;
}

float PiiSpeciesData::GetMotionRate() const {
    return 0.01f * motionRatePercent_;
}

int PiiSpeciesData::GetFirstType() const {
    return firstType_;
}

int PiiSpeciesData::GetSecondType() const {
    return secondType_;
}

u32 PiiSpeciesData::GetFemaleRate() const {
    return femaleRate_;
}

int PiiSpeciesData::IsScaledAsBoss() const {
    return isScaledAsBoss_;
}

u32 PiiSpeciesData::GetDefaultSex() const {
    switch (femaleRate_) {
    case 0:
        return SEX_MALE;
    case 254:
        return SEX_FEMALE;
    case 255:
        return SEX_NONE;
    default:
        return isUsuallyMale_ ^ 1;
    }
}

const char* PiiSpeciesData::GetModelName(int sex) const {
    return modelNames_[sex & 1];
}

float PiiSpeciesData::GetWalkSpeed() const {
    return walkSpeed_;
}

float PiiSpeciesData::GetWalkMotionRate() const {
    return walkMotionRate_;
}

const wchar_t* PiiSpeciesData::GetName() const {
    return GetMessageOrEmpty(GetSpecies() + 0x30000 - 1);
}

int PiiSpeciesData::GetEffect(int attackType) const {
    int first = GetFirstType();
    int second = GetSecondType();
    int secondEffect = first == second ? 3 : GetTypeEffect(attackType, second);
    return sEffectsOfTwo[GetTypeEffect(attackType, first)][secondEffect];
}

int GetVoiceID(u16 species, u16 form) {
    if (species == 492 && form == 1) {
        return 596;
    }
    return species + 101;
}
