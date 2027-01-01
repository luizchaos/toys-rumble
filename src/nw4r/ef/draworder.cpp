#include "nw4r/ef.h"

namespace nw4r {
namespace ef {

ut::List* DrawOrderBase::GetPMList(Effect* effect) {
    return &effect->particleManagers;
}

void DrawOrder::Draw(Effect* effect, const DrawInfo& info) {
    ut::List* list = GetPMList(effect);
    ParticleManager* manager = NULL;
    while ((manager = static_cast<ParticleManager*>(ut::List_GetNext(list, manager))) != NULL) {
        manager->BeginDraw();
        manager->Draw(info);
        manager->EndDraw();
    }
}

// After the ones with the same weight or less
void DrawOrder::Add(Effect* effect, ParticleManager* manager) {
    ut::List* list = GetPMList(effect);
    ParticleManager* previous = NULL;
    while ((previous = static_cast<ParticleManager*>(ut::List_GetPrev(list, previous))) != NULL) {
        if (previous->weight <= manager->weight) {
            break;
        }
    }
    ut::List_Insert(list, ut::List_GetNext(list, previous), manager);
}

void DrawOrder::Remove(Effect* effect, ParticleManager* manager) {
    ut::List_Remove(GetPMList(effect), manager);
}

} // namespace ef
} // namespace nw4r
