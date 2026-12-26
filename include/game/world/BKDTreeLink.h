#ifndef GAME_WORLD_BKDTREELINK_H
#define GAME_WORLD_BKDTREELINK_H

#include <types.h>

// Incomplete. An object of a kd-tree is in a list of its leaf.
class BKDTreeLink {
public:
    ~BKDTreeLink();

private:
    BKDTreeLink* next_;
    BKDTreeLink* previous_;
    void* owner_;
};

#endif
