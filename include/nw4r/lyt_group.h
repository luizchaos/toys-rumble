#ifndef NW4R_LYT_GROUP_H
#define NW4R_LYT_GROUP_H

#include "nw4r/lyt.h"
#include "types.h"

namespace nw4r {
namespace lyt {

namespace detail {

struct PaneLink {
    ut::LinkListNode node;
    Pane* pane;
};

} // namespace detail

typedef ut::LinkList<detail::PaneLink, 0> PaneLinkList;

// Some panes of a layout, with a name
class Group {
public:
    Group(const res::Group* file, Pane* root);
    virtual ~Group();

    void Init();
    void AppendPane(Pane* pane);

    PaneLinkList* GetPaneList() { return &panes_; }
    bool IsUserAllocated() const { return isUserAllocated_; }
    const char* GetName() const { return name_; }

private:
    ut::LinkListNode node_;
    PaneLinkList panes_;
    char name_[17];
    bool isUserAllocated_;
};

class GroupContainer {
public:
    GroupContainer() {}
    ~GroupContainer();

    void AppendGroup(Group* group);
    Group* FindGroupByName(const char* name);

private:
    ut::LinkList<Group, 4> groups_;
};

void BindAnimation(Group* group, AnimTransform* animation, bool recursive, bool disable);

} // namespace lyt
} // namespace nw4r

#endif
