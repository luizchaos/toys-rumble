#include "nw4r/lyt_animation.h"

#include "nw4r/lyt_group.h"
#include "revolution/os/OSFastCast.h"

namespace nw4r {
namespace lyt {

namespace {

bool IsNear(float a, float b, float tolerance) {
    float difference = a - b;
    return -tolerance < difference && difference < tolerance;
}

// The value changes at once in each key
u16 GetStepCurveValue(float frame, const res::StepKey* keys, u32 count) {
    if (count == 1 || frame <= keys[0].frame) {
        return keys[0].value;
    }
    if (frame >= keys[count - 1].frame) {
        return keys[count - 1].value;
    }

    int left = 0;
    int right = count - 1;
    while (left != right - 1 && left != right) {
        int middle = (left + right) / 2;
        const res::StepKey& key = keys[middle];
        if (frame < key.frame) {
            right = middle;
        } else {
            left = middle;
        }
    }
    if (IsNear(frame, keys[right].frame, 0.001f)) {
        return keys[right].value;
    } else {
        return keys[left].value;
    }
}

float GetHermiteCurveValue(float frame, const res::HermiteKey* keys, u32 count) {
    if (count == 1 || frame <= keys[0].frame) {
        return keys[0].value;
    }
    if (frame >= keys[count - 1].frame) {
        return keys[count - 1].value;
    }

    int left = 0;
    int right = count - 1;
    while (left != right - 1 && left != right) {
        int middle = (left + right) / 2;
        if (frame <= keys[middle].frame) {
            right = middle;
        } else {
            left = middle;
        }
    }

    const res::HermiteKey& key0 = keys[left];
    const res::HermiteKey& key1 = keys[right];
    if (IsNear(frame, key1.frame, 0.001f)) {
        // Two keys in the same frame make a jump
        if (right < count - 1 && key1.frame == keys[right + 1].frame) {
            return keys[right + 1].value;
        } else {
            return key1.value;
        }
    }

    float t = frame - key0.frame;
    float s = 1.0f / (key1.frame - key0.frame);
    float value0 = key0.value;
    float value1 = key1.value;
    float slope0 = key0.slope;
    float slope1 = key1.slope;
    float tts = t * t * s;
    float ttss = tts * s;
    float tttss = t * ttss;
    float tttsss = tttss * s;
    return value0 * (2.0f * tttsss - 3.0f * ttss + 1.0f) + value1 * (-2.0f * tttsss + 3.0f * ttss) +
           slope0 * (t + (tttss - 2.0f * tts)) + slope1 * (tttss - tts);
}

void AnimatePaneSRT(Pane* pane, const res::AnimationInfo* info, const u32* targets, float frame) {
    for (int i = 0; i < info->targetCount; i++) {
        const res::AnimationTarget* target = detail::AtOffset<res::AnimationTarget>(info, targets[i]);
        const res::HermiteKey* keys = detail::AtOffset<res::HermiteKey>(target, target->keysOffset);
        pane->SetSRTElement(target->target, GetHermiteCurveValue(frame, keys, target->keyCount));
    }
}

void AnimateVisibility(Pane* pane, const res::AnimationInfo* info, const u32* targets, float frame) {
    for (int i = 0; i < info->targetCount; i++) {
        const res::AnimationTarget* target = detail::AtOffset<res::AnimationTarget>(info, targets[i]);
        const res::StepKey* keys = detail::AtOffset<res::StepKey>(target, target->keysOffset);
        pane->SetVisible(GetStepCurveValue(frame, keys, target->keyCount) != 0);
    }
}

void AnimateVertexColor(Pane* pane, const res::AnimationInfo* info, const u32* targets, float frame) {
    for (int i = 0; i < info->targetCount; i++) {
        const res::AnimationTarget* target = detail::AtOffset<res::AnimationTarget>(info, targets[i]);
        const res::HermiteKey* keys = detail::AtOffset<res::HermiteKey>(target, target->keysOffset);
        float value = GetHermiteCurveValue(frame, keys, target->keyCount);
        value += 0.5f;
        u8 element;
        OSf32tou8(&value, &element);
        pane->SetColorElement(target->target, element);
    }
}

void AnimateMaterialColor(Material* material, const res::AnimationInfo* info, const u32* targets, float frame) {
    for (int i = 0; i < info->targetCount; i++) {
        const res::AnimationTarget* target = detail::AtOffset<res::AnimationTarget>(info, targets[i]);
        const res::HermiteKey* keys = detail::AtOffset<res::HermiteKey>(target, target->keysOffset);
        float value = GetHermiteCurveValue(frame, keys, target->keyCount);
        value += 0.5f;
        s16 element;
        OSf32tos16(&value, &element);
        element = ut::Min<s16>(ut::Max<s16>(element, -1024), 1023);
        material->SetColorElement(target->target, element);
    }
}

void AnimateTextureSRT(Material* material, const res::AnimationInfo* info, const u32* targets, float frame) {
    for (int i = 0; i < info->targetCount; i++) {
        const res::AnimationTarget* target = detail::AtOffset<res::AnimationTarget>(info, targets[i]);
        if (target->id < material->GetTexSRTCap()) {
            const res::HermiteKey* keys = detail::AtOffset<res::HermiteKey>(target, target->keysOffset);
            material->SetTexSRTElement(target->id, target->target,
                                       GetHermiteCurveValue(frame, keys, target->keyCount));
        }
    }
}

void AnimateTexturePattern(Material* material, const res::AnimationInfo* info, const u32* targets, float frame,
                           void** files) {
    for (int i = 0; i < info->targetCount; i++) {
        const res::AnimationTarget* target = detail::AtOffset<res::AnimationTarget>(info, targets[i]);
        if (target->id < material->GetTextureNum()) {
            const res::StepKey* keys = detail::AtOffset<res::StepKey>(target, target->keysOffset);
            u16 file = GetStepCurveValue(frame, keys, target->keyCount);
            if (files[file] != NULL) {
                material->GetTexturePtr(target->id)->ReplaceImage(static_cast<TPLPalette*>(files[file]), 0);
            }
        }
    }
}

void AnimateIndTexSRT(Material* material, const res::AnimationInfo* info, const u32* targets, float frame) {
    for (int i = 0; i < info->targetCount; i++) {
        const res::AnimationTarget* target = detail::AtOffset<res::AnimationTarget>(info, targets[i]);
        if (target->id < material->GetIndTexSRTCap()) {
            const res::HermiteKey* keys = detail::AtOffset<res::HermiteKey>(target, target->keysOffset);
            material->SetIndTexSRTElement(target->id, target->target,
                                          GetHermiteCurveValue(frame, keys, target->keyCount));
        }
    }
}

} // namespace

AnimTransform::AnimTransform() : node_(), block_(NULL), frame_(0.0f) {}

AnimTransform::~AnimTransform() {}

u16 AnimTransform::GetFrameSize() const {
    return block_->frameSize;
}

bool AnimTransform::IsLoopData() const {
    return block_->isLoop;
}

AnimTransformBasic::AnimTransformBasic() : files_(NULL), links_(NULL), linkCount_(0) {}

AnimTransformBasic::~AnimTransformBasic() {
    Layout::DeletePrimitives(links_);
    Layout::DeletePrimitives(files_);
}

void AnimTransformBasic::SetResource(const res::AnimationBlock* block, ResourceAccessor* accessor) {
    SetResource(block, accessor, block->contentCount);
}

void AnimTransformBasic::SetResource(const res::AnimationBlock* block, ResourceAccessor* accessor, u16 linkCount) {
    block_ = block;
    files_ = NULL;
    if (block_->fileCount != 0) {
        files_ = Layout::NewArray<void*>(block_->fileCount);
        if (files_ != NULL) {
            const u32* names = detail::AtOffset<u32>(block_, sizeof(*block_));
            for (int i = 0; i < block_->fileCount; i++) {
                const char* name = detail::GetStrTableStr(names, i);
                files_[i] = accessor->GetResource('timg', name, NULL);
            }
        }
    }
    links_ = Layout::NewArray<AnimationLink>(linkCount);
    if (links_ != NULL) {
        linkCount_ = linkCount;
    }
}

void AnimTransformBasic::Bind(Pane* pane, bool recursive, bool disable) {
    AnimationLink* link = NULL;
    const u32* contents = detail::AtOffset<u32>(block_, block_->contentTableOffset);
    for (u16 i = 0; i < block_->contentCount; i++) {
        const res::AnimationContent& content = *detail::AtOffset<res::AnimationContent>(block_, contents[i]);
        if (content.type == res::AnimationContent::TYPE_PANE) {
            Pane* target = pane->FindPaneByName(content.name, recursive);
            if (target != NULL) {
                link = Bind(target, link, i, disable);
                if (link == NULL) {
                    break;
                }
            }
        } else {
            Material* target = pane->FindMaterialByName(content.name, recursive);
            if (target != NULL) {
                link = Bind(target, link, i, disable);
                if (link == NULL) {
                    break;
                }
            }
        }
    }
}

void AnimTransformBasic::Bind(Material* material, bool disable) {
    AnimationLink* link = NULL;
    const u32* contents = detail::AtOffset<u32>(block_, block_->contentTableOffset);
    for (u16 i = 0; i < block_->contentCount; i++) {
        const res::AnimationContent& content = *detail::AtOffset<res::AnimationContent>(block_, contents[i]);
        if (content.type == res::AnimationContent::TYPE_MATERIAL) {
            if (detail::EqualsMaterialName(material->GetName(), content.name)) {
                link = Bind(material, link, i, disable);
                if (link == NULL) {
                    break;
                }
            }
        }
    }
}

void AnimTransformBasic::Animate(u32 index, Pane* pane) {
    u32 offset = detail::AtOffset<u32>(block_, block_->contentTableOffset)[index];
    const res::AnimationContent* content = detail::AtOffset<res::AnimationContent>(block_, offset);
    const u32* infos = detail::AtOffset<u32>(content, sizeof(res::AnimationContent));
    for (int i = 0; i < content->infoCount; i++) {
        const res::AnimationInfo* info = detail::AtOffset<res::AnimationInfo>(content, infos[i]);
        const u32* targets = detail::AtOffset<u32>(info, sizeof(res::AnimationInfo));
        switch (info->kind) {
        case 'RLPA':
            AnimatePaneSRT(pane, info, targets, frame_);
            break;
        case 'RLVI':
            AnimateVisibility(pane, info, targets, frame_);
            break;
        case 'RLVC':
            AnimateVertexColor(pane, info, targets, frame_);
            break;
        }
    }
}

void AnimTransformBasic::Animate(u32 index, Material* material) {
    u32 offset = detail::AtOffset<u32>(block_, block_->contentTableOffset)[index];
    const res::AnimationContent* content = detail::AtOffset<res::AnimationContent>(block_, offset);
    const u32* infos = detail::AtOffset<u32>(content, sizeof(res::AnimationContent));
    for (int i = 0; i < content->infoCount; i++) {
        const res::AnimationInfo* info = detail::AtOffset<res::AnimationInfo>(content, infos[i]);
        const u32* targets = detail::AtOffset<u32>(info, sizeof(res::AnimationInfo));
        switch (info->kind) {
        case 'RLMC':
            AnimateMaterialColor(material, info, targets, frame_);
            break;
        case 'RLTS':
            AnimateTextureSRT(material, info, targets, frame_);
            break;
        case 'RLTP':
            if (files_ != NULL) {
                AnimateTexturePattern(material, info, targets, frame_, files_);
            }
            break;
        case 'RLIM':
            AnimateIndTexSRT(material, info, targets, frame_);
            break;
        }
    }
}

AnimationLink* AnimTransformBasic::FindUnbindLink(AnimationLink* link) const {
    if (link == NULL) {
        link = links_;
    }
    while (link < &links_[linkCount_]) {
        if (link->GetAnimTransform() == NULL) {
            return link;
        }
        link++;
    }
    return NULL;
}

template <typename T>
AnimationLink* AnimTransformBasic::Bind(T* target, AnimationLink* link, u16 index, bool disable) {
    link = FindUnbindLink(link);
    if (link == NULL) {
        return NULL;
    }
    link->Set(this, index, disable);
    target->AddAnimationLink(link);
    link++;
    return link;
}

AnimResource::AnimResource() {
    Init();
}

void AnimResource::Set(const void* file) {
    Init();
    const res::BinaryFileHeader* header = static_cast<const res::BinaryFileHeader*>(file);
    if (detail::TestFileHeader(*header, 'RLAN')) {
        if (detail::TestFileVersion(*header)) {
            file_ = header;
            const res::DataBlockHeader* block = detail::AtOffset<res::DataBlockHeader>(file_, file_->headerSize);
            for (int i = 0; i < file_->blockCount; i++) {
                switch (detail::GetSignatureInt(reinterpret_cast<const char*>(&block->kind))) {
                case 'pat1':
                    tag_ = reinterpret_cast<const res::AnimationTagBlock*>(block);
                    break;
                case 'pah1':
                    share_ = reinterpret_cast<const res::AnimationShareBlock*>(block);
                    break;
                case 'pai1':
                    block_ = reinterpret_cast<const res::AnimationBlock*>(block);
                    break;
                }
                block = detail::AtOffset<res::DataBlockHeader>(block, block->size);
            }
        }
    }
}

void AnimResource::Init() {
    file_ = NULL;
    block_ = NULL;
    tag_ = NULL;
    share_ = NULL;
}

u16 AnimResource::GetGroupNum() const {
    if (tag_ != NULL) {
        return tag_->groupCount;
    }
    return 0;
}

const AnimationGroupRef* AnimResource::GetGroupArray() const {
    if (tag_ != NULL) {
        const AnimationGroupRef* groups = detail::AtOffset<AnimationGroupRef>(tag_, tag_->groupsOffset);
        return groups;
    }
    return NULL;
}

bool AnimResource::IsDescendingBind() const {
    if (tag_ != NULL) {
        return detail::TestBit(tag_->flags, 0);
    }
    return false;
}

u16 AnimResource::GetAnimationShareInfoNum() const {
    if (share_ != NULL) {
        return share_->count;
    }
    return 0;
}

const AnimationShareInfo* AnimResource::GetAnimationShareInfoArray() const {
    if (share_ != NULL) {
        return detail::AtOffset<AnimationShareInfo>(share_, share_->infoOffset);
    }
    return NULL;
}

u16 AnimResource::CalcAnimationNum(Pane* pane, bool recursive) const {
    u16 count = 0;
    const u32* contents = detail::AtOffset<u32>(block_, block_->contentTableOffset);
    for (u16 i = 0; i < block_->contentCount; i++) {
        const res::AnimationContent& content = *detail::AtOffset<res::AnimationContent>(block_, contents[i]);
        if (content.type == res::AnimationContent::TYPE_PANE) {
            Pane* target = pane->FindPaneByName(content.name, recursive);
            if (target != NULL) {
                count++;
            }
        } else {
            Material* target = pane->FindMaterialByName(content.name, recursive);
            if (target != NULL) {
                count++;
            }
        }
    }
    return count;
}

u16 AnimResource::CalcAnimationNum(Group* group, bool recursive) const {
    u16 count = 0;
    PaneLinkList* panes = group->GetPaneList();
    for (PaneLinkList::Iterator it = panes->GetBeginIter(); it != panes->GetEndIter(); it++) {
        count += CalcAnimationNum(it->pane, recursive);
    }
    return count;
}

namespace detail {

u16 AnimPaneTree::FindAnimContent(const res::AnimationBlock* block, const char* name, u8 type) {
    const u32* contents = detail::AtOffset<u32>(block, block->contentTableOffset);
    for (u16 i = 0; i < block->contentCount; i++) {
        const res::AnimationContent* content = detail::AtOffset<res::AnimationContent>(block, contents[i]);
        if (content->type == type && EqualsMaterialName(content->name, name)) {
            return i;
        }
    }
    return -1;
}

void AnimPaneTree::Init() {
    linkCount_ = 0;
    paneContent_ = 0;
    materialCount_ = 0;
    for (u8 i = 0; i < MAX_MATERIALS; i++) {
        materialContents_[i] = 0;
    }
}

void AnimPaneTree::Set(Pane* pane, const AnimResource& resource) {
    u16 linkCount = 0;
    const res::AnimationBlock* block = resource.GetResourceBlock();
    u16 paneContent = FindAnimContent(block, pane->GetName(), res::AnimationContent::TYPE_PANE);
    if (paneContent != CONTENT_NONE) {
        linkCount++;
    }

    u8 materialCount = pane->GetMaterialNum();
    u16 materialContents[MAX_MATERIALS];
    for (u8 i = 0; i < materialCount; i++) {
        materialContents[i] =
            FindAnimContent(block, pane->GetMaterial(i)->GetName(), res::AnimationContent::TYPE_MATERIAL);
        if (materialContents[i] != CONTENT_NONE) {
            linkCount++;
        }
    }

    if (linkCount != 0) {
        resource_ = resource;
        paneContent_ = paneContent;
        materialCount_ = materialCount;
        for (u8 i = 0; i < materialCount; i++) {
            materialContents_[i] = materialContents[i];
        }
        linkCount_ = linkCount;
    }
}

AnimTransform* AnimPaneTree::Bind(Layout* layout, Pane* pane, ResourceAccessor* accessor) const {
    AnimTransformBasic* animation = static_cast<AnimTransformBasic*>(layout->CreateAnimTransform());
    animation->SetResource(resource_.GetResourceBlock(), accessor, linkCount_);

    AnimationLink* link = NULL;
    if (paneContent_ != CONTENT_NONE) {
        link = animation->Bind(pane, NULL, paneContent_, true);
    }
    u8 materialCount = ut::Min<u8>(materialCount_, pane->GetMaterialNum());
    for (u8 i = 0; i < materialCount; i++) {
        if (materialContents_[i] != CONTENT_NONE) {
            Material* material = pane->GetMaterial(i);
            link = animation->Bind(material, link, materialContents_[i], true);
        }
    }
    return animation;
}

AnimationLink* FindAnimationLink(AnimationLinkList* links, AnimTransform* animation) {
    for (AnimationLinkList::Iterator it = links->GetBeginIter(); it != links->GetEndIter(); it++) {
        if (animation == it->GetAnimTransform()) {
            return &*it;
        }
    }
    return NULL;
}

AnimationLink* FindAnimationLink(AnimationLinkList* links, const AnimResource& resource) {
    for (AnimationLinkList::Iterator it = links->GetBeginIter(); it != links->GetEndIter(); it++) {
        if (resource.GetResourceBlock() == it->GetAnimTransform()->GetAnimResource()) {
            return &*it;
        }
    }
    return NULL;
}

void UnbindAnimationLink(AnimationLinkList* links, AnimTransform* animation) {
    AnimationLinkList::Iterator it = links->GetBeginIter();
    while (it != links->GetEndIter()) {
        AnimationLinkList::Iterator current = it++;
        if (animation == NULL || current->GetAnimTransform() == animation) {
            links->Erase(current);
            current->Reset();
        }
    }
}

} // namespace detail

} // namespace lyt
} // namespace nw4r
