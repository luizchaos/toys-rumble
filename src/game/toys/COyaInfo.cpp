#include "game/toys/COyaInfo.h"

#include "game/core/Random.h"
#include "game/toys/CPiiPersonalData.h"

COyaInfo::COyaInfo() : nextToyID_(1), id_(0) {
    toys_.resize(511);
    SetID(0);
}

COyaInfo::~COyaInfo() {}

void COyaInfo::SetID(u32 id) {
    id_ = id;
    while (id_ < 0x100) {
        id_ = Random::GetBits();
    }
}

std::tr1::shared_ptr<CPiiPersonalData> CreateToy(const COyaInfo* owner, const PiiSpeciesData* speciesData, u32 sex) {
    std::tr1::shared_ptr<CPiiPersonalData> data(
        new CPiiPersonalData(owner->GetNextToyID(), owner->GetID(), speciesData, sex));
    return const_cast<COyaInfo*>(owner)->Add(data);
}

std::tr1::shared_ptr<CPiiPersonalData> CreateToy(const COyaInfo* owner, const SavedToy& saved) {
    std::tr1::shared_ptr<CPiiPersonalData> data = CPiiPersonalData::Load(owner->GetNextToyID(), saved);
    if (data->GetOwnerID() == 0) {
        data->SetOwnerID(owner->GetID());
    }
    return const_cast<COyaInfo*>(owner)->Add(data);
}

std::tr1::shared_ptr<CPiiPersonalData> COyaInfo::Find(u32 id) const {
    int key = id;
    if (key < 1) {
        return std::tr1::shared_ptr<CPiiPersonalData>();
    }
    ToyMap& toys = const_cast<ToyMap&>(toys_[id % toys_.size()]);
    if (toys.empty()) {
        return std::tr1::shared_ptr<CPiiPersonalData>();
    }
    ToyMap::iterator found = toys.find(key);
    if (found == toys.end()) {
        return std::tr1::shared_ptr<CPiiPersonalData>();
    }
    return found->second.lock();
}

void COyaInfo::RunInitScripts(bool mode, const std::tr1::shared_ptr<CPpuEnv>& environment) {
    for (std::vector<ToyMap>::iterator toys = toys_.begin(); toys != toys_.end(); ++toys) {
        for (ToyMap::iterator toy = toys->begin(), end = toys->end(); toy != end; ++toy) {
            std::tr1::shared_ptr<CPiiPersonalData> data = toy->second.lock();
            if (data) {
                data->RunInitScript(mode, environment);
            }
        }
    }
}

std::tr1::shared_ptr<CPiiPersonalData> COyaInfo::Add(std::tr1::shared_ptr<CPiiPersonalData> data) {
    if (!data) {
        return std::tr1::shared_ptr<CPiiPersonalData>();
    }
    ToyMap& toys = toys_[data->GetID() % toys_.size()];

    // Those that are no longer in use go away
    ToyMap used;
    for (ToyMap::iterator toy = toys.begin(), end = toys.end(); toy != end; ++toy) {
        std::tr1::shared_ptr<CPiiPersonalData> other = toy->second.lock();
        if (other) {
            used.insert(ToyMap::value_type(other->GetID(), std::tr1::weak_ptr<CPiiPersonalData>(other)));
        }
    }
    used.insert(ToyMap::value_type(data->GetID(), std::tr1::weak_ptr<CPiiPersonalData>(data)));
    toys.swap(used);
    ++nextToyID_;
    return data;
}
