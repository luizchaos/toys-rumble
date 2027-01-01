#include "nw4hbm/lyt_animation.h"

#include "revolution/os/OSFastCast.h"
#include <string.h>

namespace nw4hbm {
namespace lyt {

namespace {

inline bool IsNear(float a, float b, float tolerance) {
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
        if (right < count - 1 && keys[right + 1].frame == key1.frame) {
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
           slope0 * (tttss - 2.0f * tts + t) + slope1 * (tttss - tts);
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
        if (target->id < material->GetTextureNum() && target->target == 0) {
            const res::StepKey* keys = detail::AtOffset<res::StepKey>(target, target->keysOffset);
            u16 file = GetStepCurveValue(frame, keys, target->keyCount);
            material->SetTextureNoWrap(target->id, static_cast<TPLPalette*>(files[file]));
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

u16 AnimTransform::GetFrameSize() const {
    return block_->frameSize;
}

AnimTransformBasic::AnimTransformBasic() : files_(NULL), links_(NULL), linkCount_(0) {}

AnimTransformBasic::~AnimTransformBasic() {
    if (links_ != NULL) {
        Layout::FreeMemory(links_);
    }
    if (files_ != NULL) {
        Layout::FreeMemory(files_);
    }
}

void AnimTransformBasic::SetResource(const res::AnimationBlock* block, ResourceAccessor* accessor) {
    block_ = block;
    files_ = NULL;
    if (block->fileCount != 0) {
        files_ = static_cast<void**>(Layout::AllocMemory(block->fileCount * sizeof(void*)));
        if (files_ != NULL) {
            const u32* names = detail::AtOffset<u32>(block_, sizeof(*block_));
            for (int i = 0; i < block_->fileCount; i++) {
                files_[i] = accessor->GetResource('timg', detail::GetStrTableStr(names, i), NULL);
            }
        }
    }
    links_ = static_cast<AnimationLink*>(Layout::AllocMemory(block->contentCount * sizeof(AnimationLink)));
    if (links_ != NULL) {
        linkCount_ = block->contentCount;
        memset(links_, 0, block->contentCount * sizeof(AnimationLink));
        for (u16 i = 0; i < block->contentCount; i++) {
            new (&links_[i]) AnimationLink();
        }
    }
}

// Each content has its own link
void AnimTransformBasic::Bind(Pane* pane, bool recursive) {
    const u32* contents = detail::AtOffset<u32>(block_, block_->contentTableOffset);
    for (u16 i = 0; i < block_->contentCount; i++) {
        const res::AnimationContent* content = detail::AtOffset<res::AnimationContent>(block_, contents[i]);
        if (content->type == res::AnimationContent::TYPE_PANE) {
            Pane* target = pane->FindPaneByName(content->name, recursive);
            if (target != NULL) {
                links_[i].Set(this, i);
                target->AddAnimationLink(&links_[i]);
            }
        } else {
            Material* target = pane->FindMaterialByName(content->name, recursive);
            if (target != NULL) {
                links_[i].Set(this, i);
                target->AddAnimationLink(&links_[i]);
            }
        }
    }
}

void AnimTransformBasic::Bind(Material* material) {
    const u32* contents = detail::AtOffset<u32>(block_, block_->contentTableOffset);
    for (u16 i = 0; i < block_->contentCount; i++) {
        const res::AnimationContent* content = detail::AtOffset<res::AnimationContent>(block_, contents[i]);
        if (content->type != res::AnimationContent::TYPE_MATERIAL) {
            continue;
        }
        if (detail::EqualsMaterialName(material->GetName(), content->name)) {
            links_[i].Set(this, i);
            material->AddAnimationLink(&links_[i]);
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

namespace detail {

AnimationLink* FindAnimationLink(AnimationLinkList* links, AnimTransform* animation) {
    for (AnimationLinkList::Iterator it = links->GetBeginIter(); it != links->GetEndIter(); ++it) {
        if (animation == it->GetAnimTransform()) {
            return &*it;
        }
    }
    return NULL;
}

} // namespace detail

} // namespace lyt
} // namespace nw4hbm
