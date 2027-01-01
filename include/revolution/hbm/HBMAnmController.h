#ifndef REVOLUTION_HBM_HBMANMCONTROLLER_H
#define REVOLUTION_HBM_HBMANMCONTROLLER_H

#include "nw4hbm/lyt.h"
#include "nw4hbm/lyt_group.h"
#include "revolution/hbm/HBMFrameController.h"

namespace homebutton {

// An animation for the panes of a group
class GroupAnmController : public FrameController {
public:
    GroupAnmController();
    virtual ~GroupAnmController();

    // The panes only follow the animation while it plays
    void do_calc();

    nw4hbm::lyt::Group* group;
    nw4hbm::lyt::AnimTransform* animation;
};

} // namespace homebutton

#endif
