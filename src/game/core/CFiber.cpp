#include "game/core/CFiber.h"

#include "game/core/Memory.h"
#include "nw4r/g3d.h"

CFiber* CFiber::sCurrent;

void CFiber::Init() throw() {
    mFlags = 0;
    OSInitMutex(&mMutex);
    OSInitCond(&mResumed);
    OSInitCond(&mYielded);
}

inline void CFiber::Abort() throw() {
    mFlags |= FLAG_READY | FLAG_TERMINATING;
    if (sCurrent != this) {
        while (!IsFinished()) {
            Resume();
        }
    }
}

CFiber::~CFiber() throw() {
    Abort();
}

void CFiber::Start(const Function& function, u32 stackSize) throw() {
    if (IsReady()) {
        return;
    }

    mStack.reset((u8*)Memory::Alloc(stackSize), Memory::Free);

    ThreadParams params = {this, &function};
    OSCreateThread(&mThread, ThreadMain, &params, mStack.get() + stackSize, stackSize, 16, 0);

    while (!IsReady()) {
        Resume();
    }
}

void CFiber::Resume() throw() {
    if (IsFinished()) {
        return;
    }

    CFiber* previous = sCurrent;
    sCurrent = this;
    mFlags |= FLAG_RUNNING;

    OSSignalCond(&mResumed);
    OSLockMutex(&mMutex);
    OSResumeThread(&mThread);
    OSWaitCond(&mYielded, &mMutex);

    bool suspended = false;
    if (!OSIsThreadTerminated(&mThread)) {
        OSSuspendThread(&mThread);
        suspended = true;
    }
    OSUnlockMutex(&mMutex);

    mFlags &= ~FLAG_RUNNING;
    sCurrent = previous;

    if (IsFinished() && mStack.get() != NULL) {
        // Let the thread return before freeing its stack
        if (suspended) {
            OSResumeThread(&mThread);
        }
        OSJoinThread(&mThread, NULL);
        mStack.reset();
    }
}

inline void CFiber::Terminate(int mode) throw(Terminated) {
    mFlags |= FLAG_READY | FLAG_TERMINATING;
    if (sCurrent == this) {
        throw Terminated();
    }

    if (mode == TERMINATE_YIELD) {
        while (!IsFinished()) {
            Yield();
        }
    } else {
        while (!IsFinished()) {
            Resume();
        }
    }
}

void CFiber::TerminateCurrent(int mode) throw(Terminated) {
    sCurrent->Terminate(mode);
}

void CFiber::Yield() {
    CFiber* fiber = sCurrent;
    if (fiber->mOnYield) {
        fiber->mOnYield();
    }

    OSSignalCond(&sCurrent->mYielded);
    OSWaitCond(&sCurrent->mResumed, &sCurrent->mMutex);

    if (sCurrent->mFlags & FLAG_TERMINATING) {
        throw Terminated();
    }

    fiber = sCurrent;
    if (fiber->mOnResume) {
        fiber->mOnResume();
    }
}

void CFiber::YieldReady() {
    sCurrent->mFlags |= FLAG_READY;
    Yield();
}

void* CFiber::ThreadMain(void* arg) throw() {
    nw4r::g3d::fastcast::detail::Init();

    ThreadParams* params = (ThreadParams*)arg;
    OSLockMutex(&params->fiber->mMutex);

    // The original function is in the stack of the fiber that called Start
    Function function(*params->function);
    try {
        function();
    } catch (Terminated&) {
    }

    sCurrent->mFlags |= FLAG_READY | FLAG_FINISHED | FLAG_TERMINATING;
    OSSignalCond(&sCurrent->mYielded);
    OSUnlockMutex(&sCurrent->mMutex);
    return NULL;
}
