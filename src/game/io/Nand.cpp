#include "game/io/Nand.h"

#include "game/io/FiberRequest.h"

namespace Nand {

struct Request : public NANDCommandBlock {
    OSSemaphore done;
    s32 result;
};

static void OnDone(s32 result, NANDCommandBlock* block) {
    Request* request = static_cast<Request*>(block);
    request->result = result;
    OSSignalSemaphore(&request->done);
}

s32 Create(const char* path, u8 permission, u8 attribute) {
    RETURN_FIBER_REQUEST(Request, NANDCreateAsync(path, permission, attribute, OnDone, &request));
}

s32 Open(const char* path, NANDFileInfo* file, u8 access) {
    RETURN_FIBER_REQUEST(Request, NANDOpenAsync(path, file, access, OnDone, &request));
}

s32 Close(NANDFileInfo* file) {
    RETURN_FIBER_REQUEST(Request, NANDCloseAsync(file, OnDone, &request));
}

s32 Write(NANDFileInfo* file, const void* buf, u32 length) {
    RETURN_FIBER_REQUEST(Request, NANDWriteAsync(file, buf, length, OnDone, &request));
}

s32 MakeDir(const char* path, u8 permission, u8 attribute) {
    RETURN_FIBER_REQUEST(Request, NANDCreateDirAsync(path, permission, attribute, OnDone, &request));
}

s32 Remove(const char* path) {
    RETURN_FIBER_REQUEST(Request, NANDDeleteAsync(path, OnDone, &request));
}

s32 Move(const char* path, const char* destDir) {
    RETURN_FIBER_REQUEST(Request, NANDMoveAsync(path, destDir, OnDone, &request));
}

s32 CheckSpace(u32 blocks, u32 inodes, u32* answer) {
    RETURN_FIBER_REQUEST(Request, NANDCheckAsync(blocks, inodes, answer, OnDone, &request));
}

s32 GetHomeDirUsage(u32* blocks, u32* inodes) {
    RETURN_FIBER_REQUEST(Request, NANDGetHomeDirUsageAsync(blocks, inodes, OnDone, &request));
}

} // namespace Nand
