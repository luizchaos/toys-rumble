#ifndef GAME_TOYS_CPIIBOX_H
#define GAME_TOYS_CPIIBOX_H

#include <list>
#include <memory>
#include <vector>

#include "types.h"

class COyaInfo;
class CPiiPersonalData;
class CPpuEnv;
struct SavedToy;

// Toys that are in the same place. The first one is the last that came.
class CPiiBox {
public:
    enum Type {
        TYPE_PLAYER,
        TYPE_TEAM,
        TYPE_REMOTE, // The memory of a controller
    };
    typedef std::list<std::tr1::shared_ptr<CPiiPersonalData> > ToyList;

    CPiiBox(int type, int capacity);
    ~CPiiBox();

    // Also moves a toy that is already here to the beginning. False when the box is full.
    bool AddToy(std::tr1::shared_ptr<CPiiPersonalData> toy);
    bool RemoveToy(std::tr1::shared_ptr<CPiiPersonalData> toy);
    void Clear();
    void FillHealth();
    void ShowAbilities();

    void Save(std::vector<SavedToy>& result);
    // Empty when one of the toys is not valid
    static std::tr1::shared_ptr<CPiiBox> Load(const std::vector<SavedToy>& saved, int type, int capacity,
                                              const COyaInfo* owner);
    void RunInitScripts(bool mode, const std::tr1::shared_ptr<CPpuEnv>& environment);

    u32 GetCount() const { return toys_.size(); }
    ToyList& GetToys() { return toys_; }

private:
    bool Remove(std::tr1::shared_ptr<CPiiPersonalData> toy);

    int type_;
    int capacity_;
    ToyList toys_;
};

#endif
