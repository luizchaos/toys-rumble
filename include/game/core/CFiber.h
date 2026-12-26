#ifndef GAME_CORE_CFIBER_H
#define GAME_CORE_CFIBER_H

#include "revolution/os/OSMutex.h"
#include "revolution/os/OSThread.h"
#include <functional>
#include <memory>

// A function that runs in steps: it stops at each Yield and goes on at the next Resume. It has its own thread,
// but only one of them runs at a time.
class CFiber {
public:
    // Thrown inside the fiber to leave its function
    class Terminated {};

    typedef std::tr1::function<void()> Function;

    enum TerminateMode {
        TERMINATE_NOW,   // Runs the rest of the fiber at once
        TERMINATE_YIELD, // Lets the fiber that asked for it yield until the end
    };

    CFiber() throw() { Init(); }
    // The name was for the developers
    CFiber(const char*, const Function& function, u32 stackSize) throw() {
        Init();
        Start(function, stackSize);
    }

    // Runs the function up to its first YieldReady, or up to its end
    void Start(const Function& function, u32 stackSize) throw();
    void Resume() throw();
    void Terminate(int mode) throw(Terminated);

    bool IsReady() const { return mFlags & FLAG_READY; }
    bool IsFinished() const { return mFlags & FLAG_FINISHED; }

    // These act on the fiber that calls them
    static void TerminateCurrent(int mode) throw(Terminated);
    static void Yield();
    static void YieldReady();

private:
    enum Flags {
        FLAG_READY = 1 << 0,
        FLAG_FINISHED = 1 << 1,
        FLAG_TERMINATING = 1 << 2,
        FLAG_RUNNING = 1 << 3,
    };

    struct ThreadParams {
        CFiber* fiber;
        const Function* function;
    };

    void Init() throw();
    void Abort() throw();
    static void* ThreadMain(void* arg) throw();

    static CFiber* sCurrent;

    u32 mFlags;
    std::tr1::shared_ptr<u8> mStack;
    Function mOnYield;
    Function mOnResume;
    OSMutex mMutex;
    OSCond mResumed;
    OSCond mYielded;
    OSThread mThread;

public:
    virtual ~CFiber() throw();
};

#endif
