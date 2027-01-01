#include "nw4hbm/lyt_group.h"

#include <string.h>

namespace nw4hbm {
namespace lyt {

inline void Group::Init() {
    isUserAllocated_ = false;
}

inline void Group::AppendPane(Pane* pane) {
    void* memory = Layout::AllocMemory(sizeof(detail::PaneLink));
    if (memory != NULL) {
        detail::PaneLink* link = new (memory) detail::PaneLink();
        link->pane = pane;
        panes_.PushBack(link);
    }
}

Group::Group(const res::Group* file, Pane* root) {
    Init();
    memcpy(name_, file->name, sizeof(name_));

    const char* names = detail::AtOffset<char>(file, sizeof(res::Group));
    for (int i = 0; i < file->paneCount; i++) {
        Pane* pane = root->FindPaneByName(names + i * static_cast<int>(sizeof(file->name)), true);
        if (pane != NULL) {
            AppendPane(pane);
        }
    }
}

Group::~Group() {
    for (PaneLinkList::Iterator it = panes_.GetBeginIter(); it != panes_.GetEndIter();) {
        PaneLinkList::Iterator current = it++;
        panes_.Erase(current);
        Layout::FreeMemory(&*current);
    }
}

GroupContainer::~GroupContainer() {
    for (ut::LinkList<Group, 4>::Iterator it = groups_.GetBeginIter(); it != groups_.GetEndIter();) {
        ut::LinkList<Group, 4>::Iterator current = it++;
        groups_.Erase(current);
        if (!current->IsUserAllocated()) {
            current->~Group();
            Layout::FreeMemory(&*current);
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
} // namespace nw4hbm
