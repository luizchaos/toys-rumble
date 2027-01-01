#include "nw4r/lyt.h"
#include "nw4r/lyt_animation.h"
#include "nw4r/lyt_group.h"
#include "nw4r/lyt_window.h"

namespace nw4r {
namespace lyt {

MEMAllocator* Layout::sAllocator;

namespace {

void SetTagProcessorImpl(Pane* pane, ut::TagProcessorBase<wchar_t>* processor) {
    TextBox* textBox = ut::DynamicCast<TextBox*>(pane);
    if (textBox != NULL) {
        textBox->SetTagProcessor(processor);
    }
    for (Pane::PaneList::Iterator it = pane->GetChildList().GetBeginIter(); it != pane->GetChildList().GetEndIter();
         ++it) {
        SetTagProcessorImpl(&*it, processor);
    }
}

// True if one of the groups has the pane
bool IsIncludeAnimationGroupRef(GroupContainer* container, const AnimationGroupRef* groups, u16 groupCount,
                                bool isDescending, Pane* target) {
    for (u16 i = 0; i < groupCount; i++) {
        Group* group = container->FindGroupByName(groups[i].GetName());
        for (PaneLinkList::Iterator it = group->GetPaneList()->GetBeginIter();
             it != group->GetPaneList()->GetEndIter(); it++) {
            const Pane* pane = it->pane;
            if (pane == target) {
                return true;
            }
            if (isDescending) {
                for (const Pane* parent = target->GetParent(); parent != NULL; parent = parent->GetParent()) {
                    if (pane == parent) {
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

} // namespace

Layout::Layout() : animations_(), rootPane_(NULL), groups_(NULL) {}

Layout::~Layout() {
    DeleteObject(groups_);
    if (rootPane_ != NULL && !rootPane_->IsUserAllocated()) {
        DeleteObject(rootPane_);
    }
    ut::LinkList<AnimTransform, 4>::Iterator it = animations_.GetBeginIter();
    while (it != animations_.GetEndIter()) {
        ut::LinkList<AnimTransform, 4>::Iterator current = it++;
        animations_.Erase(current);
        DeleteObject(&*current);
    }
}

bool Layout::Build(const void* file, ResourceAccessor* accessor) {
    const res::BinaryFileHeader* header = static_cast<const res::BinaryFileHeader*>(file);
    if (!detail::TestFileHeader(*header, 'RLYT')) {
        return false;
    }
    if (!detail::TestFileVersion(*header)) {
        return false;
    }

    ResBlockSet blocks = {NULL, NULL, NULL, accessor};
    Pane* parent = NULL;
    Pane* last = NULL;
    bool hasRootGroup = false;
    int groupLevel = 0;
    const void* data = (u8*)file + header->headerSize;
    for (int i = 0; i < header->blockCount; i++) {
        const res::DataBlockHeader* block = static_cast<const res::DataBlockHeader*>(data);
        switch (block->kind) {
        case 'lyt1': {
            const res::Layout* layout = static_cast<const res::Layout*>(data);
            size_ = layout->size;
            break;
        }
        case 'txl1':
            blocks.textures = static_cast<const res::TextureList*>(data);
            break;
        case 'fnl1':
            blocks.fonts = static_cast<const res::FontList*>(data);
            break;
        case 'mat1':
            blocks.materials = static_cast<const res::MaterialList*>(data);
            break;
        case 'wnd1':
        case 'pan1':
        case 'pic1':
        case 'txt1':
        case 'bnd1': {
            Pane* pane = BuildPaneObj(block->kind, data, blocks);
            if (pane != NULL) {
                if (rootPane_ == NULL) {
                    rootPane_ = pane;
                }
                if (parent != NULL) {
                    parent->AppendChild(pane);
                }
                last = pane;
            }
            break;
        }
        case 'usd1':
            last->SetExtUserDataList(static_cast<const res::ExtUserDataList*>(data));
            break;
        // The start and the end of the children of the last pane
        case 'pas1':
            parent = last;
            break;
        case 'pae1':
            last = parent;
            parent = last->GetParent();
            break;
        case 'grp1':
            if (!hasRootGroup) {
                hasRootGroup = true;
                groups_ = NewObject<GroupContainer>();
            } else {
                if (groups_ != NULL && groupLevel == 1) {
                    Group* group = NewObject<Group>(static_cast<const res::Group*>(data), rootPane_);
                    if (group != NULL) {
                        groups_->AppendGroup(group);
                    }
                }
            }
            break;
        case 'grs1':
            groupLevel++;
            break;
        case 'gre1':
            groupLevel--;
            break;
        default:
            break;
        }
        data = (u8*)data + block->size;
    }
    return true;
}

AnimTransform* Layout::CreateAnimTransform() {
    AnimTransformBasic* animation = NewObject<AnimTransformBasic>();
    if (animation != NULL) {
        animations_.PushBack(animation);
    }
    return animation;
}

AnimTransform* Layout::CreateAnimTransform(const void* file, ResourceAccessor* accessor) {
    return CreateAnimTransform(AnimResource(file), accessor);
}

AnimTransform* Layout::CreateAnimTransform(const AnimResource& resource, ResourceAccessor* accessor) {
    const res::AnimationBlock* block = resource.GetResourceBlock();
    if (block == NULL) {
        return NULL;
    }
    AnimTransform* animation = CreateAnimTransform();
    if (animation != NULL) {
        animation->SetResource(block, accessor);
    }
    return animation;
}

void Layout::BindAnimation(AnimTransform* animation) {
    if (rootPane_ == NULL) {
        return;
    }
    rootPane_->BindAnimation(animation, true, false);
}

void Layout::UnbindAnimation(AnimTransform* animation) {
    if (rootPane_ == NULL) {
        return;
    }
    rootPane_->UnbindAnimation(animation, true);
}

void Layout::UnbindAllAnimation() {
    UnbindAnimation(NULL);
}

bool Layout::BindAnimationAuto(const AnimResource& resource, ResourceAccessor* accessor) {
    if (rootPane_ == NULL) {
        return false;
    }
    if (resource.GetResourceBlock() == NULL) {
        return false;
    }

    AnimTransform* animation = CreateAnimTransform();
    u16 groupCount = resource.GetGroupNum();
    u16 linkCount = 0;
    if (groupCount == 0) {
        animation->SetResource(resource.GetResourceBlock(), accessor, resource.GetResourceBlock()->contentCount);
        rootPane_->BindAnimation(animation, true, true);
    } else {
        const AnimationGroupRef* groups = resource.GetGroupArray();
        for (int i = 0; i < groupCount; i++) {
            Group* group = groups_->FindGroupByName(groups[i].GetName());
            linkCount += resource.CalcAnimationNum(group, resource.IsDescendingBind());
        }
        animation->SetResource(resource.GetResourceBlock(), accessor, linkCount);
        for (int i = 0; i < groupCount; i++) {
            Group* group = groups_->FindGroupByName(groups[i].GetName());
            lyt::BindAnimation(group, animation, resource.IsDescendingBind(), true);
        }
    }

    u16 shareCount = resource.GetAnimationShareInfoNum();
    if (shareCount != 0) {
        const AnimationShareInfo* shares = resource.GetAnimationShareInfoArray();
        for (int i = 0; i < shareCount; i++) {
            Pane* source = rootPane_->FindPaneByName(shares[i].GetSrcPaneName(), true);
            detail::AnimPaneTree tree = detail::AnimPaneTree(source, resource);
            if (tree.GetLinkNum() != 0) {
                Group* group = groups_->FindGroupByName(shares[i].GetTargetGroupName());
                PaneLinkList* panes = group->GetPaneList();
                for (PaneLinkList::Iterator it = panes->GetBeginIter(); it != panes->GetEndIter(); it++) {
                    if (it->pane != source) {
                        if (groupCount != 0) {
                            bool isIncluded = IsIncludeAnimationGroupRef(groups_, resource.GetGroupArray(), groupCount,
                                                                         resource.IsDescendingBind(), it->pane);
                            if (!isIncluded) {
                                continue;
                            }
                        }
                        tree.Bind(this, it->pane, accessor);
                    }
                }
            }
        }
    }
    return true;
}

void Layout::SetAnimationEnable(AnimTransform* animation, bool enable) {
    if (rootPane_ == NULL) {
        return;
    }
    rootPane_->SetAnimationEnable(animation, enable, true);
}

void Layout::CalculateMtx(const DrawInfo& info) {
    if (rootPane_ == NULL) {
        return;
    }
    rootPane_->CalculateMtx(info);
}

void Layout::Draw(const DrawInfo& info) {
    if (rootPane_ == NULL) {
        return;
    }
    rootPane_->Draw(info);
}

void Layout::Animate(u32 option) {
    if (rootPane_ == NULL) {
        return;
    }
    rootPane_->Animate(option);
}

ut::Rect Layout::GetLayoutRect() const {
    return ut::Rect(-size_.width / 2, size_.height / 2, size_.width / 2, -size_.height / 2);
}

void Layout::SetTagProcessor(ut::TagProcessorBase<wchar_t>* processor) {
    SetTagProcessorImpl(rootPane_, processor);
}

Pane* Layout::BuildPaneObj(s32 kind, const void* block, const ResBlockSet& blocks) {
    switch (kind) {
    case 'pan1': {
        const res::Pane* file = static_cast<const res::Pane*>(block);
        Pane* pane = NewObject<Pane>(file);
        return pane;
    }
    case 'pic1': {
        const res::Picture* file = static_cast<const res::Picture*>(block);
        Pane* pane = NewObject<Picture>(file, blocks);
        return pane;
    }
    case 'txt1': {
        const res::TextBox* file = static_cast<const res::TextBox*>(block);
        Pane* pane = NewObject<TextBox>(file, blocks);
        return pane;
    }
    case 'wnd1': {
        const res::Window* file = static_cast<const res::Window*>(block);
        Pane* pane = NewObject<Window>(file, blocks);
        return pane;
    }
    case 'bnd1': {
        const res::Bounding* file = static_cast<const res::Bounding*>(block);
        Pane* pane = NewObject<Bounding>(file, blocks);
        return pane;
    }
    default:
        return NULL;
    }
}

} // namespace lyt
} // namespace nw4r
