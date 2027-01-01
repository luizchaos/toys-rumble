#include "nw4r/lyt_group.h"

namespace nw4r {
namespace lyt {

void BindAnimation(Group* group, AnimTransform* animation, bool recursive, bool disable) {
    PaneLinkList& panes = *group->GetPaneList();
    for (PaneLinkList::Iterator it = panes.GetBeginIter(); it != panes.GetEndIter(); it++) {
        it->pane->BindAnimation(animation, recursive, disable);
    }
}

} // namespace lyt
} // namespace nw4r
