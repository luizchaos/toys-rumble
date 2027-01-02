#ifndef GAME_IO_CREMOTEMEMORY_H
#define GAME_IO_CREMOTEMEMORY_H

#include <list>
#include <memory>

#include "game/toys/CPiiBox.h"
#include "types.h"

class COyaInfo;
class CPiiPersonalData;

// The toys in the memory of a Wii Remote.
class CRemoteMemory {
public:
    enum Flags {
        FLAG_BUSY = 1 << 0,
        FLAG_HAS_DATA = 1 << 1,
        FLAG_BOX_READY = 1 << 2,
        FLAG_NO_DATA = 1 << 3,
        FLAG_WRITTEN = 1 << 4,
        FLAG_OF_OTHER_GAME = 1 << 5, // The data belongs to another save data
        FLAG_CONNECTION_CHANGED = 1 << 6,
        FLAG_FATAL_ERROR = 1 << 7,
        FLAG_NO_CONTROLLER = 1 << 8,
        FLAG_ABORTED = 1 << 9,
        FLAG_LOCKED = 1 << 10,
        FLAG_READ_AGAIN = 1 << 11, // The connection changed, but the controller was not ready
        // Only one of these, sometimes with FLAG_NO_DATA
        FLAGS_STATE = FLAG_HAS_DATA | FLAG_NO_DATA | FLAG_OF_OTHER_GAME | FLAG_LOCKED,
    };

    CRemoteMemory(int channel, COyaInfo* owner);
    ~CRemoteMemory();

    void Update();
    CPiiBox* GetBox();
    // Changes for the next write
    void AddToy(const std::tr1::shared_ptr<CPiiPersonalData>& toy);
    void RemoveToy(const std::tr1::shared_ptr<CPiiPersonalData>& toy);
    void Write(int mode);
    void Wait(bool yields); // Until the end of the reading or writing

    // False before the end of the first reading
    bool IsReady() const { return (flags_ & (FLAG_HAS_DATA | FLAG_NO_DATA | FLAG_WRITTEN)) != 0; }
    bool IsBusy() const { return (flags_ & FLAG_BUSY) != 0; }
    bool IsAborted() const { return (flags_ & FLAG_ABORTED) != 0; }
    bool HasFailed() const { return (flags_ & (FLAG_FATAL_ERROR | FLAG_NO_CONTROLLER)) != 0; }
    bool IsOfOtherGame() const { return (flags_ & FLAG_OF_OTHER_GAME) != 0; }
    bool IsLocked() const { return (flags_ & FLAG_LOCKED) != 0; }
    bool HasData() const { return (flags_ >> 1) & 1; }
    bool HasConnectionChanged() const { return (flags_ >> 6) & 1; }
    // Forgets the error
    bool TakeFatalError() {
        u32 flags = flags_;
        flags_ = flags & ~FLAG_FATAL_ERROR;
        return (flags >> 7) & 1;
    }

    static void* Run(void* argument); // The thread

private:
    static void Read(int channel);
    static void FinishReading(int channel, long result);
    static void WriteBlock(int channel);
    static void ReadBack(int channel); // What WriteBlock wrote, to compare
    static void FinishWriting(int channel, long result);

    void SetState(Flags state);
    void Fail(Flags error) { flags_ = (flags_ & ~FLAG_BUSY) | error; }
    void ReadAgainLater();

    u32 flags_;
    COyaInfo* owner_;
    int channel_;
    CPiiBox::ToyList toys_; // For the next write
    CPiiBox box_;
    int badDataCount_;
    int errorCount_;
    u16 transferSize_;
    u16 transferOffset_;
    u16 blockOffset_;
    u8 currentBlock_;
    int writeMode_;
};

// The thread that talks to the controllers
void InitRemoteMemory();
void ShutdownRemoteMemory();

#endif
