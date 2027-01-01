#include "revolution/hbm/HBMAnmController.h"

namespace homebutton {

GroupAnmController::GroupAnmController() : group(NULL), animation(NULL) {}

GroupAnmController::~GroupAnmController() {}

void GroupAnmController::do_calc() {
    bool isEnabled;
    if (state_ == STATE_PLAYING) {
        calc();
        isEnabled = true;
        animation->SetFrame(frame_);
    } else {
        isEnabled = false;
    }

    nw4hbm::lyt::PaneLinkList& panes = *group->GetPaneList();
    for (nw4hbm::lyt::PaneLinkList::Iterator it = panes.GetBeginIter(); it != panes.GetEndIter(); ++it) {
        it->pane->SetAnimationEnable(animation, isEnabled, false);
    }
}

} // namespace homebutton
