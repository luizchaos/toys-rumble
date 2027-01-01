#ifndef REVOLUTION_HBM_HBMGUIMANAGER_H
#define REVOLUTION_HBM_HBMGUIMANAGER_H

#include "nw4hbm/lyt.h"
#include "nw4hbm/ut_list.h"
#include "revolution/kpad.h"
#include "revolution/mem.h"
#include "revolution/mtx.h"
#include "types.h"

namespace homebutton {
namespace gui {

class Manager;
class PaneComponent;

enum Event {
    EVENT_TRIGGER = 0,
    EVENT_ON_POINT = 1,
    EVENT_OFF_POINT = 2,
    EVENT_MOVE = 3,
    EVENT_RELEASE = 5,
};

class Interface {
public:
    Interface() {}

    virtual void create() {}
    virtual void init() {}
    virtual void calc() {}
    virtual void draw(Mtx&) {}
    virtual void draw() {}
    virtual ~Interface() {}
};

class EventHandler {
public:
    EventHandler() {}

    virtual void onEvent(u32, u32, void*) {}
    virtual void setManager(Manager* manager) { manager_ = manager; }

protected:
    Manager* manager_;
};

// Something that a pointer can touch
class Component : public Interface {
public:
    explicit Component(u32 id) : isDragging_(), draggingButtons_(), id_(id), isTriggerTarget_(), manager_() { init(); }

    virtual void init() {
        isDragging_ = false;
        for (int i = 0; i < (int)(sizeof(isPointed_) / sizeof(isPointed_[0])); i++) {
            isPointed_[i] = false;
        }
    }
    virtual ~Component() {}

    virtual u32 getID() { return id_; }
    virtual int isPointed(int pointer) { return isPointed_[pointer]; }
    virtual void setPointed(int pointer, bool isPointed) { isPointed_[pointer] = isPointed; }

    virtual void onPoint() {}
    virtual void offPoint() {}
    virtual void onDrag(f32, f32) {}
    virtual void onMove(f32, f32) {}
    virtual void onTrig(u32 buttons, Vec& position) {
        if (buttons & draggingButtons_) {
            dragStart_ = position;
            isDragging_ = true;
        }
    }

    virtual void setDraggingButton(u32 buttons) { draggingButtons_ = buttons; }
    virtual bool update(int, const KPADStatus*, f32, f32, void*) { return false; }
    // True if the pointer is on the component
    virtual bool update(int pointer, f32 x, f32 y, u32 trigger, u32 hold, u32 release, void* data);

    virtual bool isTriggerTarger() { return isTriggerTarget_; }
    virtual void setTriggerTarget(bool isTarget) { isTriggerTarget_ = isTarget; }
    virtual void setManager(Manager* manager) { manager_ = manager; }
    virtual bool isVisible() { return true; }
    virtual bool contain(f32 x, f32 y) = 0;

protected:
    bool isPointed_[8];
    Vec dragStart_;
    bool isDragging_;
    u32 draggingButtons_;
    u32 id_;
    bool isTriggerTarget_;
    Manager* manager_;
};

// Tells the handler what the pointers do on the components
class Manager : public Interface {
public:
    Manager(EventHandler* handler, MEMAllocator* allocator) : handler_(handler), allocator_(allocator) {
        if (handler_ != NULL) {
            handler_->setManager(this);
        }
        nw4hbm::ut::List_Init(&components_, 8);
    }

    virtual void init();
    virtual void calc();
    virtual void draw();
    virtual ~Manager();

    virtual void addComponent(Component* component);
    virtual void delComponent(Component* component);
    virtual Component* getComponent(u32 id);

    virtual bool update(int, const KPADStatus*, f32, f32, void*) { return false; }
    virtual bool update(int pointer, f32 x, f32 y, u32 trigger, u32 hold, u32 release, void* data);
    virtual void onEvent(u32 id, u32 event, void* data) {
        if (handler_ != NULL) {
            handler_->onEvent(id, event, data);
        }
    }

    virtual void setAllComponentTriggerTarget(bool isTarget);
    virtual void setEventHandler(EventHandler* handler) {
        handler_ = handler;
        if (handler_ != NULL) {
            handler_->setManager(this);
        }
    }

protected:
    struct ComponentLink {
        ComponentLink(u32 id, Component* component) : id(id), component(component) {}

        u32 id;
        Component* component;
        nw4hbm::ut::Link link;
    };

    EventHandler* handler_;
    nw4hbm::ut::List components_;
    MEMAllocator* allocator_;
};

// The components are the panes of layouts
class PaneManager : public Manager {
public:
    PaneManager(EventHandler* handler, const nw4hbm::lyt::DrawInfo* drawInfo, MEMAllocator* allocator)
        : Manager(handler, allocator), drawInfo_(drawInfo) {
        nw4hbm::ut::List_Init(&panes_, 8);
    }

    virtual ~PaneManager();

    virtual void createLayoutScene(const nw4hbm::lyt::Layout& layout);
    virtual void addLayoutScene(const nw4hbm::lyt::Layout& layout);
    virtual void delLayoutScene(const nw4hbm::lyt::Layout& layout);

    virtual PaneComponent* getPaneComponentByPane(nw4hbm::lyt::Pane* pane);
    virtual const nw4hbm::lyt::DrawInfo* getDrawInfo() { return drawInfo_; }
    virtual void setDrawInfo(const nw4hbm::lyt::DrawInfo* drawInfo) { drawInfo_ = drawInfo; }
    virtual void setAllBoundingBoxComponentTriggerTarget(bool isTarget);

    virtual void walkInChildren(nw4hbm::lyt::Pane::PaneList& panes);
    virtual void walkInChildrenDel(nw4hbm::lyt::Pane::PaneList& panes);

protected:
    struct PaneLink {
        PaneLink(nw4hbm::lyt::Pane* pane, PaneComponent* component) : pane(pane), component(component) {}

        nw4hbm::lyt::Pane* pane;
        PaneComponent* component;
        nw4hbm::ut::Link link;
    };

    static u32 sNextId;

    nw4hbm::ut::List panes_;
    const nw4hbm::lyt::DrawInfo* drawInfo_;
    u16 pointerCount_;
    u16 padding_;
};

class PaneComponent : public Component {
public:
    explicit PaneComponent(u32 id) : Component(id), pane_(NULL) {}

    virtual void draw();
    virtual ~PaneComponent() {}

    virtual bool isVisible();
    virtual bool contain(f32 x, f32 y);

    virtual void setPane(nw4hbm::lyt::Pane* pane) { pane_ = pane; }
    virtual nw4hbm::lyt::Pane* getPane() { return pane_; }

protected:
    nw4hbm::lyt::Pane* pane_;
};

} // namespace gui
} // namespace homebutton

#endif
