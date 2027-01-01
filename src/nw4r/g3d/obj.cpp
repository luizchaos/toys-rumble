#include "nw4r/g3d.h"

namespace nw4r {
namespace g3d {

NW4R_G3D_TYPE_DEF(G3dObj);

G3dObj::~G3dObj() {
    Dealloc(allocator_, this);
}

void G3dObj::Destroy() {
    G3dObj* parent = GetParent();
    if (parent != NULL) {
        parent->G3dProc(G3DPROC_CHILD_DETACHED, 0, this);
    }
    delete this;
}

G3dObj* G3dObj::DetachFromParent() {
    G3dObj* parent = GetParent();
    if (parent != NULL) {
        parent->G3dProc(G3DPROC_CHILD_DETACHED, 0, this);
    }
    return parent;
}

} // namespace g3d
} // namespace nw4r
