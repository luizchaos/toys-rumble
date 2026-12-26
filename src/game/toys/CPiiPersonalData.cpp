#include "game/toys/CPiiPersonalData.h"

#include "game/core/Random.h"
#include "game/script/CPpuEngine.h"
#include "game/text/Message.h"
#include "revolution/os/OSTime.h"
#include <algorithm>

CPiiPersonalData::CPiiPersonalData(u32 id, u32 ownerID, const PiiSpeciesData* speciesData, u32 sex)
    : flags_(0), id_(id), speciesData_(speciesData),
      sex_(speciesData->IsMaleOnly()     ? PiiSpeciesData::SEX_MALE
           : speciesData->IsFemaleOnly() ? PiiSpeciesData::SEX_FEMALE
           : speciesData->HasNoSex()     ? PiiSpeciesData::SEX_NONE
                                         : sex != 0),
      level_(0), healthBonus_(0), powerBonus_(0), defenseBonus_(0), speedBonus_(0), title_(0),
      seed_(Random::GetBits()), time_(OSGetTime()), ownerID_(ownerID), maxHealth_(1), power_(1), defense_(1),
      speed_(1), battlePoints_(1), limitedLevel_(0), health_(1), damage_(0), heal_(0), price_(0), group_(0) {
    while (HasRareColor()) {
        seed_ = Random::GetBits();
    }
    attacks_[0] = 0;
    attacks_[1] = 0;
}

CPiiPersonalData::~CPiiPersonalData() {}

void CPiiPersonalData::SetOwnerID(u32 id) {
    ownerID_ = id;
}

int CPiiPersonalData::GetLook() const {
    if (health_ <= 0) {
        return 1;
    }
    if (HasRareColor()) {
        return 3;
    }
    int look = 0;
    if (title_ != 0) {
        look = 2;
    }
    return look;
}

void CPiiPersonalData::SetSeed(u32 seed) {
    seed_ = seed;
}

void CPiiPersonalData::ChangeSeed() {
    seed_ = Random::GetBits();
}

bool CPiiPersonalData::HasRareColor() const {
    return (((seed_ & 0xFFFF) ^ (seed_ >> 16)) ^ ((ownerID_ >> 16) ^ (ownerID_ & 0xFFFF))) < 8;
}

void CPiiPersonalData::SetRareColor() {
    u32 id = ownerID_;
    seed_ = (id << 16) | (id >> 16);
}

void CPiiPersonalData::SetNormalColor() {
    while (HasRareColor()) {
        seed_ = Random::GetBits();
    }
}

void CPiiPersonalData::SetTime(const s64& time) {
    time_ = time;
}

void CPiiPersonalData::SetAttack(int index, int id) {
    attacks_[index] = id;
}

int CPiiPersonalData::GetAttack(int index) const {
    return attacks_[index];
}

void CPiiPersonalData::SetHealth(int health) {
    if (health < health_) {
        damage_ += health - health_;
    } else if (health_ < health) {
        heal_ += health - health_;
    }
    health_ = std::max(0, std::min(health, maxHealth_));
}

float CPiiPersonalData::GetHealthRate() {
    if (health_ == maxHealth_) {
        return 1.0f;
    }
    if (health_ == 0) {
        return 0.0f;
    }
    return static_cast<float>(health_) / static_cast<float>(maxHealth_);
}

void CPiiPersonalData::ClearDamage() {
    damage_ = 0;
}

void CPiiPersonalData::ClearHeal() {
    heal_ = 0;
}

void CPiiPersonalData::FillHealth() {
    health_ = maxHealth_;
    damage_ = 0;
    heal_ = 0;
}

void CPiiPersonalData::SetMaxHealth(int value) {
    maxHealth_ = value;
    damage_ = 0;
    heal_ = 0;
    health_ = std::min(health_, maxHealth_);
}

void CPiiPersonalData::SetHealthBonus(int value) {
    healthBonus_ = value;
}

void CPiiPersonalData::SetLevel(int value) {
    level_ = value;
    limitedLevel_ = value;
}

void CPiiPersonalData::SetLimitedLevel(int value) {
    limitedLevel_ = value;
}

void CPiiPersonalData::SetPower(int value) {
    power_ = value;
}

void CPiiPersonalData::SetPowerBonus(int value) {
    powerBonus_ = value;
}

void CPiiPersonalData::SetDefense(int value) {
    defense_ = value;
}

void CPiiPersonalData::SetDefenseBonus(int value) {
    defenseBonus_ = value;
}

void CPiiPersonalData::SetSpeed(int value) {
    speed_ = value;
}

void CPiiPersonalData::SetSpeedBonus(int value) {
    speedBonus_ = value;
}

void CPiiPersonalData::SetBattlePoints(int value) {
    battlePoints_ = value;
}

void CPiiPersonalData::SetGroup(int value) {
    group_ = value;
}

void CPiiPersonalData::SetTitle(int value) {
    title_ = value;
}

const wchar_t* CPiiPersonalData::GetTitleText() const {
    return GetMessageOrEmpty(title_ + 0x6001D);
}

void CPiiPersonalData::SetBoss(bool isBoss) {
    if (isBoss) {
        flags_ |= FLAG_BOSS;
    } else {
        flags_ &= ~FLAG_BOSS;
    }
}

void CPiiPersonalData::SetFavorite(bool isFavorite) {
    if (isFavorite) {
        flags_ |= FLAG_FAVORITE;
    } else {
        flags_ &= ~FLAG_FAVORITE;
    }
}

void CPiiPersonalData::SetSelling(bool isSelling) {
    if (isSelling) {
        flags_ |= FLAG_SELLING;
    } else {
        flags_ &= ~FLAG_SELLING;
    }
}

void CPiiPersonalData::SetPrice(int value) {
    price_ = value;
}

void CPiiPersonalData::Save(SavedToy& saved) {
    saved.species = speciesData_->GetSpecies();
    saved.form = speciesData_->GetForm();
    saved.sex = sex_;
    saved.attacks[0] = attacks_[0];
    saved.attacks[1] = attacks_[1];
    saved.level = level_;
    {
        int bonus = healthBonus_;
        saved.bonusLow[0] = bonus;
        saved.bonusHigh[0] = bonus >> 16;
    }
    {
        int bonus = powerBonus_;
        saved.bonusLow[1] = bonus;
        saved.bonusHigh[1] = bonus >> 16;
    }
    {
        int bonus = defenseBonus_;
        saved.bonusLow[2] = bonus;
        saved.bonusHigh[2] = bonus >> 16;
    }
    {
        int bonus = speedBonus_;
        saved.bonusLow[3] = bonus;
        saved.bonusHigh[3] = bonus >> 16;
    }
    saved.title = title_;
    saved.flags = flags_;
    saved.seed = seed_;
    s64 time = time_;
    saved.timeLow = static_cast<u32>(time);
    saved.timeHigh = static_cast<u32>(time >> 32);
    saved.ownerID = ownerID_;
}

std::tr1::shared_ptr<CPiiPersonalData> CPiiPersonalData::Load(u32 id, const SavedToy& saved) {
    u16 species = saved.species;
    if (!IsValidSpecies(species)) {
        return std::tr1::shared_ptr<CPiiPersonalData>();
    }
    int form = saved.form;
    if (!IsValidForm(species, form)) {
        return std::tr1::shared_ptr<CPiiPersonalData>();
    }
    const PiiSpeciesData* speciesData = ::GetSpeciesData(species, static_cast<u8>(form));
    u32 sex = saved.sex;
    std::tr1::shared_ptr<CPiiPersonalData> data(new CPiiPersonalData(id, 0, speciesData, sex));
    data->attacks_[0] = saved.attacks[0];
    data->attacks_[1] = saved.attacks[1];
    data->level_ = saved.level;
    data->healthBonus_ = (static_cast<u32>(saved.bonusHigh[0]) << 16) | saved.bonusLow[0];
    data->powerBonus_ = (static_cast<u32>(saved.bonusHigh[1]) << 16) | saved.bonusLow[1];
    data->defenseBonus_ = (static_cast<u32>(saved.bonusHigh[2]) << 16) | saved.bonusLow[2];
    data->speedBonus_ = (static_cast<u32>(saved.bonusHigh[3]) << 16) | saved.bonusLow[3];
    data->title_ = saved.title;
    data->flags_ = saved.flags | (data->flags_ & 0xFFFF0000);
    data->seed_ = saved.seed;
    const volatile SavedToy& source = saved; // The compiler must not move the next reads
    data->time_ = (static_cast<s64>(saved.timeHigh) << 32) | source.timeLow;
    data->ownerID_ = source.ownerID;
    return data;
}

void CPiiPersonalData::RunInitScript(int mode, const std::tr1::shared_ptr<CPpuEnv>& environment) {
    std::tr1::shared_ptr<CPpuEngine> engine(new CPpuEngine);
    NPpu::CValue self;
    self.SetInt(id_ | 0x80000000);
    engine->SetThis(self);
    engine->Execute("CPiiPersonalData_init.pkc", mode, environment);
}
