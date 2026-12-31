#ifndef GAME_WORLD_BKDTREELINK_H
#define GAME_WORLD_BKDTREELINK_H

#include <stddef.h>
#include <types.h>

// A node of a kd-tree
class IKDTreeLinkRemoved {
public:
    virtual void OnLinkRemoved() = 0;
};

// An object of a kd-tree is in a list of its node. Without a list, it points to itself.
class BKDTreeLink {
public:
    BKDTreeLink() : next_(this), previous_(this), node_(NULL) {}
    ~BKDTreeLink();

    bool IsLinked() const { return next_ != this; }
    BKDTreeLink* GetNext() const { return next_; }
    BKDTreeLink* GetPrevious() const { return previous_; }

    void LinkTo(BKDTreeLink* head, IKDTreeLinkRemoved* node) {
        next_ = head->next_;
        previous_ = head;
        node_ = node;
        head->next_->previous_ = this;
        head->next_ = this;
    }

    // Without a message to the node
    void Detach() {
        next_->previous_ = previous_;
        previous_->next_ = next_;
        next_ = this;
        previous_ = this;
    }

    void Unlink() {
        if (next_ != this) {
            IKDTreeLinkRemoved* node = node_;
            next_->previous_ = previous_;
            previous_->next_ = next_;
            next_ = this;
            previous_ = this;
            node->OnLinkRemoved();
        }
    }

private:
    BKDTreeLink* next_;
    BKDTreeLink* previous_;
    IKDTreeLinkRemoved* node_;
};

#endif
