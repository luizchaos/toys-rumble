#ifndef GAME_IO_CREMOTEMEMORY_H
#define GAME_IO_CREMOTEMEMORY_H

#include "types.h"

// Incomplete. The toys in the memory of a Wii Remote.
class CRemoteMemory {
public:
    enum Flags {
        FLAG_FATAL_ERROR = 1 << 7,
    };

    // Forgets the error
    bool TakeFatalError() {
        u32 flags = flags_;
        flags_ = flags & ~FLAG_FATAL_ERROR;
        return (flags >> 7) & 1;
    }

private:
    u32 flags_;
};

#endif
