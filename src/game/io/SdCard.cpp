#include "game/io/SdCard.h"

#include "game/io/FiberRequest.h"

namespace SdCard {

struct Request : public FACommandBlock {
    OSSemaphore done;
    s32 result;
};

static void OnDone(s32 result, FACommandBlock* block) {
    Request* request = static_cast<Request*>(block);
    request->result = result;
    OSSignalSemaphore(&request->done);
}

s32 Attach(u8 device, s8* nandPath, u32 nandSize, FADrvTbl* drivers) {
    RETURN_FIBER_REQUEST(Request, FAAttachAsync(device, nandPath, nandSize, drivers, OnDone, &request));
}

s32 Mount(s8 drive) {
    RETURN_FIBER_REQUEST(Request, FAMountAsync(drive, OnDone, &request));
}

s32 Unmount(s8 drive, u32 mode) {
    RETURN_FIBER_REQUEST(Request, FAUnmountAsync(drive, mode, OnDone, &request));
}

s32 Create(const char* path, s32 mode, FAFile** file) {
    RETURN_FIBER_REQUEST(Request, FACreateAsync(path, mode, file, OnDone, &request));
}

s32 Write(void* buf, u32 size, u32 count, FAFile* file, u32* done) {
    RETURN_FIBER_REQUEST(Request, FAFwriteAsync(buf, size, count, file, done, OnDone, &request));
}

s32 FindFirst(const char* path, u8 attributes, FADta* dta) {
    RETURN_FIBER_REQUEST(Request, FAFsfirstAsync(path, attributes, dta, OnDone, &request));
}

s32 FindNext(FADta* dta) {
    RETURN_FIBER_REQUEST(Request, FAFsnextAsync(dta, OnDone, &request));
}

s32 Remove(const char* path) {
    RETURN_FIBER_REQUEST(Request, FARemoveAsync(path, OnDone, &request));
}

s32 MakeDir(const char* path) {
    RETURN_FIBER_REQUEST(Request, FAMkdirAsync(path, OnDone, &request));
}

s32 RemoveDir(const char* path) {
    RETURN_FIBER_REQUEST(Request, FARmdirAsync(path, OnDone, &request));
}

} // namespace SdCard
