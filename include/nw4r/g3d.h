#ifndef NW4R_G3D_H
#define NW4R_G3D_H

#include "revolution/gx.h"
#include "revolution/os/OSFastCast.h"

namespace nw4r {
namespace g3d {

class G3DState {
public:
    static GXRenderModeObj* GetRenderModeObj();
};

namespace fastcast {
namespace detail {

// Every thread that uses G3D needs these registers. GQR6 has 5 fraction bits and GQR7 has 8.
inline void Init() {
    OSInitFastCast();
    OSSetGQR6(OS_GQR_TYPE_S16, 5);
    OSSetGQR7(OS_GQR_TYPE_S16, 8);
}

} // namespace detail
} // namespace fastcast
} // namespace g3d
} // namespace nw4r

#endif
