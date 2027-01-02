#include "game/ui/ILayoutManager.h"

#include "game/ui/CLayout.h"
#include <map>

class CLayoutManager : public ILayoutManager {
public:
    CLayoutManager() : nextID_(1) {}

    virtual void Calc();
    virtual void Draw();
    virtual int Add(const std::tr1::shared_ptr<CLayout>& layout);
    virtual std::tr1::shared_ptr<CLayout> Get(int id);
    virtual bool Remove(int id);

private:
    typedef std::map<int, std::tr1::shared_ptr<CLayout> > LayoutMap;

    LayoutMap layouts_;
    int nextID_;
};

std::tr1::shared_ptr<ILayoutManager> ILayoutManager::Create() {
    return std::tr1::shared_ptr<CLayoutManager>(new CLayoutManager);
}

void CLayoutManager::Draw() {
    for (LayoutMap::iterator it = layouts_.begin(); it != layouts_.end(); ++it) {
        it->second->Draw();
    }
}

void CLayoutManager::Calc() {
    for (LayoutMap::iterator it = layouts_.begin(); it != layouts_.end(); ++it) {
        it->second->Calc();
    }
}

bool CLayoutManager::Remove(int id) {
    LayoutMap::iterator found = layouts_.find(id);
    if (found != layouts_.end()) {
        layouts_.erase(found);
        return true;
    }
    return false;
}

std::tr1::shared_ptr<CLayout> CLayoutManager::Get(int id) {
    LayoutMap::iterator found = layouts_.find(id);
    if (found != layouts_.end()) {
        return found->second;
    }
    return std::tr1::shared_ptr<CLayout>();
}

int CLayoutManager::Add(const std::tr1::shared_ptr<CLayout>& layout) {
    layouts_.at(nextID_) = layout;
    return nextID_++;
}
