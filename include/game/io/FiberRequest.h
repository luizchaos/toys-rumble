#ifndef GAME_IO_FIBERREQUEST_H
#define GAME_IO_FIBERREQUEST_H

#include "game/core/CFiber.h"
#include "game/core/NResetMgr.h"
#include "revolution/os/OSSemaphore.h"

// Starts an asynchronous call of the SDK and returns its result. The other fibers run in the meantime.
// `Request` is the command block of the library followed by `done` and `result`, which its callback sets, and
// `call` uses the variable `request`. The console does not reset before the end, and the request, which is
// in the stack, stays valid even if the fiber is terminated.
#define RETURN_FIBER_REQUEST(Request, call)                                                                          \
    NResetMgr::CDisable disableReset;                                                                                \
    Request request;                                                                                                 \
    OSInitSemaphore(&request.done, 0);                                                                               \
    s32 result = call;                                                                                               \
    if (result == 0) {                                                                                               \
        try {                                                                                                        \
            while (!OSTryWaitSemaphore(&request.done)) {                                                             \
                CFiber::Yield();                                                                                     \
            }                                                                                                        \
            result = request.result;                                                                                 \
        } catch (...) {                                                                                              \
            OSWaitSemaphore(&request.done);                                                                          \
            throw;                                                                                                   \
        }                                                                                                            \
    }                                                                                                                \
    return result

#endif
