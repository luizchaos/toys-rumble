#include "game/ui/IWorldObjStatDisplay.h"

#include <algorithm>
#include <vector>

#include "game/ui/IWorldObjStat.h"
#include "game/world/BWorld.h"
#include "game/world/BWorldCamera.h"

class CWorldObjStatDisplay : public IWorldObjStatDisplay {
public:
    CWorldObjStatDisplay() {}

    virtual void Add(BWorldObj* object);
    virtual void Calc();
    virtual void Draw();

    void SetWorld(BWorld* world) { world_ = world->shared_from_this(); }

private:
    std::tr1::weak_ptr<BWorld> world_;
    ObjectStatList hidden_;
    ObjectStatList visible_;
};

std::tr1::shared_ptr<IWorldObjStatDisplay> IWorldObjStatDisplay::Create(BWorld* world) {
    std::tr1::shared_ptr<CWorldObjStatDisplay> display(new CWorldObjStatDisplay);
    display->SetWorld(world);
    return display;
}

inline void CWorldObjStatDisplay::Calc() {
    std::tr1::shared_ptr<BWorld> world = world_.lock();
    if (!world) {
        return;
    }
    BWorldCamera* camera = world->GetCurrentCamera();
    if (camera == NULL) {
        return;
    }
    // Those of the previous frame stay, even without their objects
    ObjectStatList stats(visible_);
    std::vector<BWorldObj*> objects = world->GetObjects(BWorldObj::TYPE_ANY);
    for (std::vector<BWorldObj*>::iterator it = objects.begin(); it != objects.end(); ++it) {
        const ObjectStatList* objectStats = (*it)->GetStats();
        if (objectStats != NULL) {
            for (ObjectStatList::iterator stat = objectStats->begin(); stat != objectStats->end(); ++stat) {
                (*stat)->Update(*it);
                stats.insert(*stat);
            }
        }
    }
    nw4r::math::MTX34 view;
    nw4r::math::MTX44 projection;
    camera->GetG3dCamera().GetCameraMtx(&view);
    camera->GetG3dCamera().GetProjectionMtx(&projection);
    visible_.clear();
    hidden_.clear();
    for (ObjectStatList::iterator it = stats.begin(); it != stats.end(); ++it) {
        (*it)->CalcView(view, projection);
        if ((*it)->IsVisible()) {
            visible_.insert(*it);
        } else {
            hidden_.insert(*it);
        }
    }
}

inline void CWorldObjStatDisplay::Add(BWorldObj* object) {
    if (object == NULL) {
        return;
    }
    bool hasCamera = false;
    nw4r::math::MTX34 view;
    nw4r::math::MTX44 projection;
    {
        std::tr1::shared_ptr<BWorld> world = world_.lock();
        if (world) {
            BWorldCamera* camera = world->GetCurrentCamera();
            if (camera != NULL) {
                camera->GetG3dCamera().GetCameraMtx(&view);
                camera->GetG3dCamera().GetProjectionMtx(&projection);
                hasCamera = true;
            }
        }
    }
    ObjectStatList* stats = object->GetStats();
    if (stats != NULL) {
        for (ObjectStatList::iterator it = stats->begin(); it != stats->end(); ++it) {
            (*it)->Update(object);
            if (hasCamera) {
                (*it)->CalcView(view, projection);
            }
            visible_.insert(*it);
        }
    }
}

static inline bool ComesBefore(IWorldObjStat* a, IWorldObjStat* b) {
    return a->GetType() < b->GetType();
}

#pragma push
#pragma dont_inline on
inline void CWorldObjStatDisplay::Draw() {
    std::vector<IWorldObjStat*> stats;
    stats.reserve(hidden_.size() + visible_.size());
    for (ObjectStatList::iterator it = hidden_.begin(); it != hidden_.end(); ++it) {
        stats.push_back(it->get());
    }
    for (ObjectStatList::iterator it = visible_.begin(); it != visible_.end(); ++it) {
        stats.push_back(it->get());
    }
    std::sort(stats.begin(), stats.end(), ComesBefore);
    for (std::vector<IWorldObjStat*>::iterator it = stats.begin(); it != stats.end(); ++it) {
        (*it)->Draw();
    }
}
#pragma pop
