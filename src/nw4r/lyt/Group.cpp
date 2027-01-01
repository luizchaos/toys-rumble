#include "nw4r/lyt_group.h"

#include <string.h>

namespace nw4r {
namespace lyt {

Group::Group(const res::Group* file, Pane* root) {
    Init();
    strncpy(name_, file->name, sizeof(file->name));
    name_[sizeof(name_) - 1] = '\0';

    const char* names = detail::AtOffset<char>(file, sizeof(res::Group));
    for (int i = 0; i < file->paneCount; i++) {
        Pane* pane = root->FindPaneByName(names + i * 16, true);
        if (pane != NULL) {
            AppendPane(pane);
        }
    }
}

void Group::Init() {
    isUserAllocated_ = false;
}

Group::~Group() {
    for (PaneLinkList::Iterator it = panes_.GetBeginIter(); it != panes_.GetEndIter();) {
        PaneLinkList::Iterator current = it++;
        panes_.Erase(current);
        Layout::DeleteObject(&*current);
    }
}

void Group::AppendPane(Pane* pane) {
    detail::PaneLink* link = Layout::NewObject<detail::PaneLink>();
    if (link != NULL) {
        link->pane = pane;
        panes_.PushBack(link);
    }
}

GroupContainer::~GroupContainer() {
    for (ut::LinkList<Group, 4>::Iterator it = groups_.GetBeginIter(); it != groups_.GetEndIter();) {
        ut::LinkList<Group, 4>::Iterator current = it++;
        groups_.Erase(current);
        if (!current->IsUserAllocated()) {
            Layout::DeleteObject(&*current);
        }
    }
}

void GroupContainer::AppendGroup(Group* group) {
    groups_.PushBack(group);
}

Group* GroupContainer::FindGroupByName(const char* name) {
    for (ut::LinkList<Group, 4>::Iterator it = groups_.GetBeginIter(); it != groups_.GetEndIter(); ++it) {
        if (detail::EqualsResName(it->GetName(), name)) {
            return &*it;
        }
    }
    return NULL;
}

} // namespace lyt
} // namespace nw4r
