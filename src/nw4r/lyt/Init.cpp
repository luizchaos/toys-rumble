#include "nw4r/lyt.h"

#include "revolution/os/OSBoot.h"

#include "revolution/os/OSFastCast.h"

namespace {

const char* sVersion = "<< NW4R    - LYT \tfinal   build: Sep 24 2009 16:54:15 (0x4302_151) >>";

} // namespace

namespace nw4r {
namespace lyt {

void LytInit() {
    OSRegisterVersion(sVersion);
    OSInitFastCast();
}

} // namespace lyt
} // namespace nw4r
