#ifndef GAME_TOYS_COYAINFO_H
#define GAME_TOYS_COYAINFO_H

#include <map>

#include "game/io/SaveData.h"
#include <memory>
#include <vector>

class CPiiPersonalData;
class CPpuEnv;
class PiiSpeciesData;

// The owner of the toys, who knows all those in use by their IDs
class COyaInfo {
public:
    COyaInfo();
    ~COyaInfo();

    // The IDs of the owners start at 0x100. A smaller value gives a random one.
    void SetID(u32 id);

    std::tr1::shared_ptr<CPiiPersonalData> Find(u32 id) const;
    void RunInitScripts(bool mode, const std::tr1::shared_ptr<CPpuEnv>& environment);
    std::tr1::shared_ptr<CPiiPersonalData> Add(std::tr1::shared_ptr<CPiiPersonalData> data);

    int GetNextToyID() const { return nextToyID_; }
    u32 GetID() const { return id_; }

private:
    typedef std::map<int, std::tr1::weak_ptr<CPiiPersonalData> > ToyMap;

    std::vector<ToyMap> toys_; // The place is the remainder of the ID
    int nextToyID_;
    u32 id_;
};

std::tr1::shared_ptr<CPiiPersonalData> CreateToy(const COyaInfo* owner, const PiiSpeciesData* speciesData, u32 sex);
std::tr1::shared_ptr<CPiiPersonalData> CreateToy(const COyaInfo* owner, const SavedToy& saved);

#endif
