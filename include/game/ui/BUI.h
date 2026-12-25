#ifndef GAME_UI_BUI_H
#define GAME_UI_BUI_H

#include "game/core/ICalcDraw.h"
#include "types.h"
#include <functional>
#include <list>
#include <memory>

class CUIManager;
class IUIInput;

// A part of a screen, which can have others inside. The one with the focus receives the buttons.
class BUI : public ICalcDraw, public std::tr1::enable_shared_from_this<BUI> {
public:
    // The same order as the directions of `Button`
    enum Direction {
        DIRECTION_UP,
        DIRECTION_RIGHT,
        DIRECTION_DOWN,
        DIRECTION_LEFT,
        DIRECTION_COUNT,
    };

    // For the focus, the argument is the part that had it. For the visibility, the part that changed.
    typedef std::tr1::function<void(BUI*)> Callback;

    // The functions to call after an event
    class CallbackList {
    public:
        CallbackList() : callbacks_(NULL) {}
        ~CallbackList() { delete callbacks_; }

        std::tr1::shared_ptr<Callback> Add(const Callback& callback);

        template <typename T> void Call(const T& argument) const {
            if (callbacks_ != NULL) {
                for (List::iterator it = callbacks_->begin(); it != callbacks_->end(); ++it) {
                    (**it)(argument);
                }
            }
        }

    private:
        typedef std::list<std::tr1::shared_ptr<Callback> > List;

        CallbackList(const CallbackList&);
        CallbackList& operator=(const CallbackList&);

        List* callbacks_; // NULL while nobody wants to know
    };

    BUI();
    virtual ~BUI();

    virtual void Calc();
    virtual void CalcMtx();
    virtual void CalcView();
    virtual void Draw();

    virtual CUIManager* GetManager(); // NULL while no parent has one
    virtual void OnAttached();
    virtual void OnDetached(BUI* parent);
    // Without a neighbor in the direction of the button, the input goes to the parent
    virtual void OnInput(const IUIInput* input);

    // These return false when the child already has a parent, or when it is not here
    bool AddChild(std::tr1::shared_ptr<BUI> child);
    bool RemoveChild(std::tr1::shared_ptr<BUI> child);

    void SetVisible(bool visible); // The children also disappear
    bool IsVisible() const { return flags_ & FLAG_VISIBLE; }
    bool IsFocused();
    bool IsFocusable() const { return flags_ & FLAG_FOCUSABLE; }

    // Looks for the part that receives the focus after a button, going through the ones that cannot have it
    BUI* FindNeighbor(int direction);

    CallbackList& GetFocusCallbacks() { return focusCallbacks_; }

protected:
    static void CallAll(const CallbackList& callbacks, BUI* argument) { callbacks.Call(argument); }

    BUI* GetNeighbor(u32 direction) const { return neighbors_[direction].lock().get(); }

private:
    friend class BUILayout;
    friend class CUIManager;

    enum Flags {
        FLAG_ATTACHED = 1 << 0,
        FLAG_VISIBLE = 1 << 1,
        FLAG_FOCUSABLE = 1 << 2,
        FLAG_SEARCHING = 1 << 3, // The neighbors can form a ring
    };

    BUI* FindFocusable(int direction); // Starts here

    u32 flags_;
    BUI* parent_;
    std::list<std::tr1::shared_ptr<BUI> > children_;
    std::tr1::weak_ptr<BUI> neighbors_[DIRECTION_COUNT];
    CallbackList focusCallbacks_;
    CallbackList visibilityCallbacks_;
    CallbackList otherCallbacks_; // Other files call these
};

inline std::tr1::shared_ptr<BUI::Callback> BUI::CallbackList::Add(const Callback& callback) {
    if (callback) {
        std::tr1::shared_ptr<Callback> copy(new Callback(callback));
        if (callbacks_ == NULL) {
            callbacks_ = new List;
        }
        callbacks_->push_back(copy);
        return copy;
    }
    return std::tr1::shared_ptr<Callback>();
}

#endif
