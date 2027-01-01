#include "nw4r/g3d.h"

#include "revolution/os/OSBoot.h"
#include "revolution/os/OSFastCast.h"
#include "revolution/vi.h"

namespace {

const char* sVersion = "<< NW4R    - G3D \tfinal   build: Sep 24 2009 16:53:04 (0x4302_151) >>";

} // namespace

namespace nw4r {
namespace g3d {

void G3dInit(bool enableLockedCache) {
    OSRegisterVersion(sVersion);
    if (enableLockedCache) {
        ut::LC::Enable();
    } else {
        ut::LC::Disable();
    }
    OSInitFastCast();
    OSSetGQR6(OS_GQR_TYPE_S16, 5);
    OSSetGQR7(OS_GQR_TYPE_S16, 8);

    GXRenderModeObj* mode;
    switch (static_cast<u32>(VIGetTvFormat())) {
    case VI_NTSC: {
        mode = &GXNtsc480IntDf;
        break;
    }
    case VI_PAL: {
        mode = &GXPal528IntDf;
        break;
    }
    case VI_EURGB60: {
        mode = &GXEurgb60Hz480IntDf;
        break;
    }
    case VI_MPAL: {
        mode = &GXMpal480IntDf;
        break;
    }
    default: {
        mode = &GXNtsc480IntDf;
        break;
    }
    }
    G3DState::SetRenderModeObj(*mode);
}

void G3dReset() {
    G3DState::Invalidate();
}

} // namespace g3d
} // namespace nw4r
