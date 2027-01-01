#include "revolution/hbm/HBMGUIManager.h"

#include "nw4hbm/lyt_window.h"
#include "revolution/gx.h"
#include "revolution/gx/GXVertex.h"

using nw4hbm::lyt::Pane;

namespace homebutton {
namespace gui {

u32 PaneManager::sNextId;

static void drawLine_(f32 x0, f32 y0, f32 x1, f32 y1, f32 z, u8 width, GXColor& color) {
    static const f32 SCALE = 1.0f; // Not in use

    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetCullMode(GX_CULL_NONE);
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetBlendMode(GX_BM_NONE, GX_BL_ZERO, GX_BL_ZERO, GX_LO_NOOP);
    Mtx matrix;
    PSMTXTrans(matrix, 0.0f, 0.0f, 0.0f);
    GXLoadPosMtxImm(matrix, GX_PNMTX0);
    GXSetLineWidth(width, GX_TO_ZERO);

    GXBegin(GX_LINES, GX_VTXFMT0, 2);
    GXPosition3f32(x0, y0, z);
    GXColor1u32(*reinterpret_cast<u32*>(&color));
    GXPosition3f32(x1, y1, z);
    GXColor1u32(*reinterpret_cast<u32*>(&color));
    GXEnd();
}

bool Component::update(int pointer, f32 x, f32 y, u32, u32, u32, void* data) {
    bool isTouched = false;
    if (isVisible()) {
        if (contain(x, y)) {
            if (isPointed(pointer)) {
                onMove(x, y);
                manager_->onEvent(getID(), EVENT_MOVE, data);
            } else {
                setPointed(pointer, true);
                onPoint();
                manager_->onEvent(getID(), EVENT_ON_POINT, data);
            }
            isTouched = true;
        } else if (isPointed(pointer)) {
            setPointed(pointer, false);
            offPoint();
            manager_->onEvent(getID(), EVENT_OFF_POINT, data);
        }
    }
    return isTouched;
}

Manager::~Manager() {
    void* link = nw4hbm::ut::List_GetFirst(&components_);
    for (; link != NULL; link = nw4hbm::ut::List_GetFirst(&components_)) {
        nw4hbm::ut::List_Remove(&components_, link);
        if (allocator_ != NULL) {
            MEMFreeToAllocator(allocator_, link);
        } else {
            delete static_cast<ComponentLink*>(link);
        }
    }
}

void Manager::init() {
    for (u32 i = 0; i < nw4hbm::ut::List_GetSize(&components_); i++) {
        const ComponentLink* link = static_cast<const ComponentLink*>(nw4hbm::ut::List_GetNth(&components_, i));
        link->component->init();
    }
}

void Manager::addComponent(Component* component) {
    u32 id = component->getID();
    component->setManager(this);
    if (allocator_ != NULL) {
        void* memory = MEMAllocFromAllocator(allocator_, sizeof(ComponentLink));
        nw4hbm::ut::List_Append(&components_, new (memory) ComponentLink(id, component));
    } else {
        nw4hbm::ut::List_Append(&components_, new ComponentLink(id, component));
    }
}

void Manager::delComponent(Component* component) {
    ComponentLink* link = static_cast<ComponentLink*>(nw4hbm::ut::List_GetNext(&components_, NULL));
    while (link != NULL) {
        if (link->component == component) {
            break;
        }
        link = static_cast<ComponentLink*>(nw4hbm::ut::List_GetNext(&components_, link));
    }
    nw4hbm::ut::List_Remove(&components_, link);
    if (allocator_ != NULL) {
        MEMFreeToAllocator(allocator_, link);
    } else {
        delete link;
    }
}

Component* Manager::getComponent(u32 id) {
    const ComponentLink* link = static_cast<const ComponentLink*>(nw4hbm::ut::List_GetNth(&components_, id));
    return link->component;
}

// The last component of the list is the one in front, so it gets the buttons
bool Manager::update(int pointer, f32 x, f32 y, u32 trigger, u32 hold, u32 release, void* data) {
    bool isTouched = false;
    Component* target = NULL;
    for (u32 i = 0; i < nw4hbm::ut::List_GetSize(&components_); i++) {
        const ComponentLink* link = static_cast<const ComponentLink*>(nw4hbm::ut::List_GetNth(&components_, i));
        if (link->component->update(pointer, x, y, trigger, hold, release, data)) {
            if (link->component->isTriggerTarger()) {
                target = link->component;
            }
            isTouched = true;
        }
    }
    if (target != NULL) {
        if (trigger) {
            Vec position;
            target->onTrig(trigger, position);
            onEvent(target->getID(), EVENT_TRIGGER, data);
        }
        if (release) {
            Vec position;
            target->onTrig(release, position);
            onEvent(target->getID(), EVENT_RELEASE, data);
        }
    }
    return isTouched;
}

void Manager::calc() {
    for (u32 i = 0; i < nw4hbm::ut::List_GetSize(&components_); i++) {
        const ComponentLink* link = static_cast<const ComponentLink*>(nw4hbm::ut::List_GetNth(&components_, i));
        link->component->calc();
    }
}

void Manager::draw() {
    for (u32 i = 0; i < nw4hbm::ut::List_GetSize(&components_); i++) {
        const ComponentLink* link = static_cast<const ComponentLink*>(nw4hbm::ut::List_GetNth(&components_, i));
        link->component->draw();
    }
}

void Manager::setAllComponentTriggerTarget(bool isTarget) {
    for (u32 i = 0; i < nw4hbm::ut::List_GetSize(&components_); i++) {
        const ComponentLink* link = static_cast<const ComponentLink*>(nw4hbm::ut::List_GetNth(&components_, i));
        link->component->setTriggerTarget(isTarget);
    }
}

PaneManager::~PaneManager() {
    PaneLink* link = static_cast<PaneLink*>(nw4hbm::ut::List_GetFirst(&panes_));
    for (; link != NULL; link = static_cast<PaneLink*>(nw4hbm::ut::List_GetFirst(&panes_))) {
        nw4hbm::ut::List_Remove(&panes_, link);
        if (allocator_ != NULL) {
            MEMFreeToAllocator(allocator_, link->component);
            MEMFreeToAllocator(allocator_, link);
        } else {
            delete link->component;
            delete link;
        }
    }
}

void PaneManager::createLayoutScene(const nw4hbm::lyt::Layout& layout) {
    sNextId = 0;
    walkInChildren(layout.GetRootPane()->GetChildList());
}

void PaneManager::addLayoutScene(const nw4hbm::lyt::Layout& layout) {
    walkInChildren(layout.GetRootPane()->GetChildList());
}

void PaneManager::walkInChildren(Pane::PaneList& panes) {
    for (Pane::PaneList::Iterator it = panes.GetBeginIter(); it != panes.GetEndIter(); it++) {
        PaneComponent* component = NULL;
        PaneLink* link = NULL;
        if (allocator_ != NULL) {
            void* componentMemory = MEMAllocFromAllocator(allocator_, sizeof(PaneComponent));
            void* linkMemory = MEMAllocFromAllocator(allocator_, sizeof(PaneLink));
            component = new (componentMemory) PaneComponent(sNextId);
            link = new (linkMemory) PaneLink(&*it, component);
        } else {
            component = new PaneComponent(sNextId);
            link = new PaneLink(&*it, component);
        }
        nw4hbm::ut::List_Append(&panes_, link);
        sNextId++;

        component->setPane(&*it);
        if (nw4hbm::ut::DynamicCast<nw4hbm::lyt::Picture*>(&*it) != NULL) {
            component->setTriggerTarget(true);
        }
        if (nw4hbm::ut::DynamicCast<nw4hbm::lyt::Window*>(&*it) != NULL) {
            component->setTriggerTarget(true);
        }
        addComponent(component);
        walkInChildren(it->GetChildList());
    }
}

void PaneManager::delLayoutScene(const nw4hbm::lyt::Layout& layout) {
    walkInChildrenDel(layout.GetRootPane()->GetChildList());
}

void PaneManager::walkInChildrenDel(Pane::PaneList& panes) {
    for (Pane::PaneList::Iterator it = panes.GetBeginIter(); it != panes.GetEndIter(); it++) {
        PaneLink* link = static_cast<PaneLink*>(nw4hbm::ut::List_GetNext(&panes_, NULL));
        while (link != NULL) {
            if (link->pane == &*it) {
                break;
            }
            link = static_cast<PaneLink*>(nw4hbm::ut::List_GetNext(&panes_, link));
        }
        delComponent(link->component);
        nw4hbm::ut::List_Remove(&panes_, link);
        sNextId--;
        if (allocator_ != NULL) {
            MEMFreeToAllocator(allocator_, link->component);
            MEMFreeToAllocator(allocator_, link);
        } else {
            delete link->component;
            delete link;
        }
        walkInChildrenDel(it->GetChildList());
    }
}

PaneComponent* PaneManager::getPaneComponentByPane(Pane* pane) {
    for (u32 i = 0; i < nw4hbm::ut::List_GetSize(&components_); i++) {
        PaneLink* link = static_cast<PaneLink*>(nw4hbm::ut::List_GetNth(&panes_, i));
        if (link->pane == pane) {
            return link->component;
        }
    }
    return NULL;
}

#pragma push
#pragma opt_propagation off
void PaneManager::setAllBoundingBoxComponentTriggerTarget(bool isTarget) {
    for (u32 i = 0; i < nw4hbm::ut::List_GetSize(&components_); i++) {
        PaneLink* link = static_cast<PaneLink*>(nw4hbm::ut::List_GetNth(&panes_, i));
        if (nw4hbm::ut::DynamicCast<nw4hbm::lyt::Bounding*>(link->pane) != NULL) {
            link->component->setTriggerTarget(isTarget);
        }
    }
}
#pragma pop

// The point is on the screen, and the rectangle is in the space of the pane
bool PaneComponent::contain(f32 x, f32 y) {
    if (manager_ == NULL) {
        return false;
    }
    const nw4hbm::lyt::DrawInfo* drawInfo = static_cast<PaneManager*>(manager_)->getDrawInfo();
    if (drawInfo == NULL) {
        return false;
    }
    nw4hbm::math::MTX34 inverse;
    PSMTXInverse(pane_->GetGlobalMtx(), inverse);
    nw4hbm::math::VEC3 position;
    PSMTXMultVec(inverse, nw4hbm::math::VEC3(x, y, 0.0f), position);
    nw4hbm::ut::Rect rect = pane_->GetPaneRect(*drawInfo);
    if (rect.left <= position.x && position.x <= rect.right && rect.bottom <= position.y && position.y <= rect.top) {
        return true;
    }
    return false;
}

// The sides of the rectangle, in red or in blue
void PaneComponent::draw() {
    const nw4hbm::lyt::DrawInfo* drawInfo = static_cast<PaneManager*>(manager_)->getDrawInfo();
    if (drawInfo == NULL) {
        return;
    }
    pane_->GetTranslate();
    nw4hbm::lyt::Size size = pane_->GetSize();
    const nw4hbm::math::MTX34& matrix = pane_->GetGlobalMtx();
    f32 x = matrix.m[0][3];
    f32 y = matrix.m[1][3];
    GXColor color = {255, 0, 0, 255};
    if (isPointed_[0]) {
        color.r = 0;
        color.b = 255;
    }
    drawLine_(x - size.width / 2.0f, y - size.height / 2.0f, x + size.width / 2.0f, y - size.height / 2.0f, 0.0f, 8,
              color);
    drawLine_(x + size.width / 2.0f, y - size.height / 2.0f, x + size.width / 2.0f, y + size.height / 2.0f, 0.0f, 8,
              color);
    drawLine_(x + size.width / 2.0f, y + size.height / 2.0f, x - size.width / 2.0f, y + size.height / 2.0f, 0.0f, 8,
              color);
    drawLine_(x - size.width / 2.0f, y + size.height / 2.0f, x - size.width / 2.0f, y - size.height / 2.0f, 0.0f, 8,
              color);
}

// A pane is visible when its parents are
static bool is_visible(Pane* pane) {
    if (!pane->IsVisible()) {
        return false;
    }
    if (pane->GetParent() == NULL) {
        return true;
    }
    return is_visible(pane->GetParent());
}

bool PaneComponent::isVisible() {
    return is_visible(pane_);
}

} // namespace gui
} // namespace homebutton
