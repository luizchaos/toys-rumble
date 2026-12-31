#ifndef GAME_IO_CREMOTEMEMORY_H
#define GAME_IO_CREMOTEMEMORY_H

#include <memory>
#include "types.h"

class CPiiBox;
class CPiiPersonalData;

// Incomplete. The toys in the memory of a Wii Remote.
class CRemoteMemory {
public:
    enum Flags {
        FLAG_BUSY = 1 << 0,
        FLAG_OF_OTHER_GAME = 1 << 5, // The data belongs to another save data
        FLAG_CONNECTION_CHANGED = 1 << 6,
        FLAG_FATAL_ERROR = 1 << 7,
        FLAG_NO_CONTROLLER = 1 << 8,
        FLAG_ABORTED = 1 << 9,
        FLAG_LOCKED = 1 << 10,
    };

    void Update();
    CPiiBox* GetBox();
    // Changes for the next write
    void AddToy(const std::tr1::shared_ptr<CPiiPersonalData>& toy);
    void RemoveToy(const std::tr1::shared_ptr<CPiiPersonalData>& toy);
    void Write(int mode);
    void Wait(bool yields); // Until the end of the reading or writing

    bool IsBusy() const { return (flags_ & FLAG_BUSY) != 0; }
    bool IsAborted() const { return (flags_ & FLAG_ABORTED) != 0; }
    bool HasFailed() const { return (flags_ & (FLAG_FATAL_ERROR | FLAG_NO_CONTROLLER)) != 0; }
    bool IsOfOtherGame() const { return (flags_ & FLAG_OF_OTHER_GAME) != 0; }
    bool IsLocked() const { return (flags_ & FLAG_LOCKED) != 0; }
    bool HasConnectionChanged() const { return (flags_ >> 6) & 1; }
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
