#include "game/toys/CPiiBox.h"

#include "game/io/SaveData.h"
#include "game/toys/COyaInfo.h"
#include "game/toys/CPii.h"
#include "game/toys/CPiiPersonalData.h"

CPiiBox::CPiiBox(int type, int capacity) : type_(type), capacity_(capacity) {}

CPiiBox::~CPiiBox() {}

bool CPiiBox::AddToy(std::tr1::shared_ptr<CPiiPersonalData> toy) {
    if (toy) {
        toy->SetInTeam(false);
        toy->SetInRemote(false);
        switch (type_) {
        case TYPE_TEAM:
            toy->SetInTeam(true);
            break;
        case TYPE_REMOTE:
            toy->SetInRemote(true);
            break;
        }
    }
    Remove(toy);
    if (toys_.size() + 1 > capacity_) {
        return false;
    }
    toys_.push_front(toy);
    return true;
}

bool CPiiBox::RemoveToy(std::tr1::shared_ptr<CPiiPersonalData> toy) {
    return Remove(toy);
}

bool CPiiBox::Remove(std::tr1::shared_ptr<CPiiPersonalData> toy) {
    for (ToyList::iterator it = toys_.begin(); it != toys_.end(); ++it) {
        if (it->get() == toy.get()) {
            toys_.erase(it);
            return true;
        }
    }
    return false;
}

void CPiiBox::Clear() {
    toys_.clear();
}

void CPiiBox::FillHealth() {
    for (ToyList::iterator it = toys_.begin(); it != toys_.end(); ++it) {
        (*it)->FillHealth();
    }
}

void CPiiBox::ShowAbilities() {
    for (ToyList::iterator it = toys_.begin(); it != toys_.end(); ++it) {
        (*it)->SetAbilityHidden(false);
    }
}

void CPiiBox::Save(std::vector<SavedToy>& result) {
    std::vector<SavedToy> savedToys;
    savedToys.reserve(toys_.size());
    for (ToyList::iterator it = toys_.begin(); it != toys_.end(); ++it) {
        SavedToy saved;
        (*it)->Save(saved);
        savedToys.push_back(saved);
    }
    std::swap(result, savedToys);
}

std::tr1::shared_ptr<CPiiBox> CPiiBox::Load(const std::vector<SavedToy>& saved, int type, int capacity,
                                            const COyaInfo* owner) {
    std::tr1::shared_ptr<CPiiBox> box(new CPiiBox(type, capacity));
    for (std::vector<SavedToy>::const_reverse_iterator it = saved.rbegin(); it != saved.rend(); ++it) {
        std::tr1::shared_ptr<CPiiPersonalData> toy = CreateToy(owner, *it);
        if (!toy) {
            return std::tr1::shared_ptr<CPiiBox>();
        }
        box->AddToy(toy);
    }

    // The toys without a time are older than the others
    int time = 1;
    for (ToyList::reverse_iterator it = box->GetToys().rbegin(); it != box->GetToys().rend(); ++it) {
        if ((*it)->GetTime() == 0) {
            (*it)->SetTime(time);
            ++time;
        }
    }
    return box;
}

void CPiiBox::RunInitScripts(bool mode, const std::tr1::shared_ptr<CPpuEnv>& environment) {
    for (ToyList::iterator it = toys_.begin(); it != toys_.end(); ++it) {
        (*it)->RunInitScript(mode, environment);
    }
}
