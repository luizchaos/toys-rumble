#include "nw4hbm/lyt.h"
#include "nw4hbm/lyt_animation.h"
#include "nw4hbm/lyt_group.h"
#include "nw4hbm/lyt_window.h"

namespace nw4hbm {
namespace lyt {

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

template <typename T> T* CreateObject() {
    void* memory = Layout::AllocMemory(sizeof(T));
    if (memory != NULL) {
        return new (memory) T();
    }
    return NULL;
}

template <typename T, typename A> T* CreateObject(A a) {
    void* memory = Layout::AllocMemory(sizeof(T));
    if (memory != NULL) {
        return new (memory) T(a);
    }
    return NULL;
}

template <typename T, typename A, typename B> T* CreateObject(A a, B b) {
    void* memory = Layout::AllocMemory(sizeof(T));
    if (memory != NULL) {
        return new (memory) T(a, b);
    }
    return NULL;
}

} // namespace

MEMAllocator* Layout::sAllocator;

Layout::Layout() : rootPane_(NULL), groups_(NULL), size_(0.0f, 0.0f), originType_(ORIGIN_LEFT_TOP) {}

Layout::~Layout() {
    if (groups_ != NULL) {
        groups_->~GroupContainer();
        FreeMemory(groups_);
    }
    if (rootPane_ != NULL && !rootPane_->IsUserAllocated()) {
        rootPane_->~Pane();
        FreeMemory(rootPane_);
    }
    for (ut::LinkList<AnimTransform, 4>::Iterator it = animations_.GetBeginIter(); it != animations_.GetEndIter();) {
        ut::LinkList<AnimTransform, 4>::Iterator current = it++;
        animations_.Erase(current);
        current->~AnimTransform();
        FreeMemory(&*current);
    }
}

bool Layout::Build(const void* file, ResourceAccessor* accessor) {
    const res::BinaryFileHeader* header = static_cast<const res::BinaryFileHeader*>(file);
    if (!detail::TestFileHeader(*header, 'RLYT')) {
        return false;
    }

    ResBlockSet blocks = {};
    blocks.accessor = accessor;
    Pane* parent = NULL;
    Pane* last = NULL;
    bool hasRootGroup = false;
    int groupLevel = 0;
    const void* data = detail::AtOffset<void>(file, header->headerSize);
    for (int i = 0; i < header->blockCount; i++) {
        const res::DataBlockHeader* block = static_cast<const res::DataBlockHeader*>(data);
        switch (block->kind) {
        case 'lyt1': {
            const res::Layout* layout = static_cast<const res::Layout*>(data);
            originType_ = layout->originType != ORIGIN_LEFT_TOP ? ORIGIN_CENTER : ORIGIN_LEFT_TOP;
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
                groups_ = CreateObject<GroupContainer>();
            } else if (groups_ != NULL && groupLevel == 1) {
                Group* group = CreateObject<Group>(reinterpret_cast<const res::Group*>(block), rootPane_);
                if (group != NULL) {
                    groups_->AppendGroup(group);
                }
            }
            break;
        case 'grs1':
            groupLevel++;
            break;
        case 'gre1':
            groupLevel--;
            break;
        }
        data = detail::AtOffset<void>(data, block->size);
    }
    return true;
}

AnimTransform* Layout::CreateAnimTransform(const void* file, ResourceAccessor* accessor) {
    const res::BinaryFileHeader* header = static_cast<const res::BinaryFileHeader*>(file);
    if (!detail::TestFileHeader(*header)) {
        return NULL;
    }
    const res::DataBlockHeader* block = detail::AtOffset<res::DataBlockHeader>(header, header->headerSize);
    AnimTransform* animation = NULL;
    for (int i = 0; i < header->blockCount; i++) {
        switch (block->kind) {
        case 'pai1':
            switch (detail::GetSignatureInt(header->signature)) {
            case 'RLAN':
            // The old files had only one kind of value
            case 'RLPA':
            case 'RLVI':
            case 'RLVC':
            case 'RLMC':
            case 'RLTS':
            case 'RLTP':
                AnimTransformBasic* newAnimation = CreateObject<AnimTransformBasic>();
                if (newAnimation != NULL) {
                    newAnimation->SetResource(reinterpret_cast<const res::AnimationBlock*>(block), accessor);
                    animation = newAnimation;
                }
                break;
            }
            if (animation != NULL) {
                animations_.PushBack(animation);
            }
            break;
        }
        block = detail::AtOffset<res::DataBlockHeader>(block, block->size);
    }
    return animation;
}

void Layout::BindAnimation(AnimTransform* animation) {
    if (rootPane_ != NULL) {
        rootPane_->BindAnimation(animation, true);
    }
}

void Layout::UnbindAnimation(AnimTransform* animation) {
    if (rootPane_ != NULL) {
        rootPane_->UnbindAnimation(animation, true);
    }
}

void Layout::UnbindAllAnimation() {
    UnbindAnimation(NULL);
}

void Layout::SetAnimationEnable(AnimTransform* animation, bool enable) {
    if (rootPane_ != NULL) {
        rootPane_->SetAnimationEnable(animation, enable, true);
    }
}

void Layout::CalculateMtx(const DrawInfo& info) {
    if (rootPane_ != NULL) {
        rootPane_->CalculateMtx(info);
    }
}

void Layout::Draw(const DrawInfo& info) {
    if (rootPane_ != NULL) {
        rootPane_->Draw(info);
    }
}

void Layout::Animate(u32 option) {
    if (rootPane_ != NULL) {
        rootPane_->Animate(option);
    }
}

ut::Rect Layout::GetLayoutRect() const {
    if (originType_ == ORIGIN_CENTER) {
        return ut::Rect(-size_.width / 2, size_.height / 2, size_.width / 2, -size_.height / 2);
    }
    return ut::Rect(0.0f, 0.0f, size_.width, size_.height);
}

void Layout::SetTagProcessor(ut::TagProcessorBase<wchar_t>* processor) {
    SetTagProcessorImpl(rootPane_, processor);
}

Pane* Layout::BuildPaneObj(s32 kind, const void* block, const ResBlockSet& blocks) {
    switch (kind) {
    case 'pan1': {
        const res::Pane* file = static_cast<const res::Pane*>(block);
        Pane* pane = CreateObject<Pane>(file);
        return pane;
    }
    case 'pic1': {
        const res::Picture* file = static_cast<const res::Picture*>(block);
        Pane* pane = CreateObject<Picture>(file, blocks);
        return pane;
    }
    case 'txt1': {
        const res::TextBox* file = static_cast<const res::TextBox*>(block);
        Pane* pane = CreateObject<TextBox>(file, blocks);
        return pane;
    }
    case 'wnd1': {
        const res::Window* file = static_cast<const res::Window*>(block);
        Pane* pane = CreateObject<Window>(file, blocks);
        return pane;
    }
    case 'bnd1': {
        const res::Bounding* file = static_cast<const res::Bounding*>(block);
        Pane* pane = CreateObject<Bounding>(file, blocks);
        return pane;
    }
    default:
        return NULL;
    }
}

} // namespace lyt
} // namespace nw4hbm
