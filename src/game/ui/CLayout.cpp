#include "game/ui/CLayout.h"
#include "game/core/CFiber.h"
#include "game/graphics/Screen.h"
#include "nw4r/g3d.h"
#include "revolution/gx.h"
#include "revolution/os/OSError.h"
#include "revolution/sc.h"
#include "revolution/vi.h"

namespace G3DState = nw4r::g3d::G3DState;

namespace {

std::tr1::shared_ptr<CLayout::ErrorHandler> errorHandler;

extern nw4r::math::_VEC2 locationAdjustScale;
extern nw4r::math::_VEC2 defaultPixelScale;
extern const char* const TEXT_PANE_SUFFIXES[];

struct Viewport {
    void Set(float x, float y, float width, float height) {
        this->x = x;
        this->y = y;
        this->width = width;
        this->height = height;
    }
    void SetSize(float width, float height) { Set(x, y, width, height); }

    float x;
    float y;
    float width;
    float height;
};

struct ScissorBox {
    u32 x;
    u32 y;
    u32 width;
    u32 height;
};

nw4r::math::VEC2 GetWideScale() {
    if (SCGetAspectRatio() == SC_ASPECT_RATIO_16_9) {
        return nw4r::math::VEC2(0.75f, 1.0f);
    }
    return nw4r::math::VEC2(1.0f, 1.0f);
}

nw4r::math::VEC2 GetLocationAdjustScale() {
    if (locationAdjustScale.x < 0.0f) {
        locationAdjustScale = GetWideScale();
    }
    return nw4r::math::VEC2(locationAdjustScale.x, locationAdjustScale.y);
}

const nw4r::math::_VEC2& GetDefaultPixelScale() {
    if (defaultPixelScale.x < 0.0f) {
        u32 tvMode = G3DState::GetRenderModeObj()->viTVmode;
        u8 aspectRatio = SCGetAspectRatio();
        defaultPixelScale.x = Screen::GetPixelAspectRatio(tvMode, aspectRatio);
        defaultPixelScale.y = 1.0f;
        if (tvMode == VI_TVMODE(VI_PAL, VI_INTERLACE) || tvMode == VI_TVMODE(VI_PAL, VI_NON_INTERLACE)) {
            defaultPixelScale.x *= 0.83623695f;
            defaultPixelScale.y *= 0.83623695f;
        }
        if (SCGetAspectRatio() == SC_ASPECT_RATIO_16_9) {
            defaultPixelScale.x *= GetWideScale().x;
        }
    }
    return defaultPixelScale;
}

std::string get_what(int error, const char* path, const char* name, const std::tr1::shared_ptr<FontMap>& fonts) {
    std::string what;
    what += "CLayout.cpp: in ";
    what += __FUNCTION__;
    return what;
}

std::string get_what(int error, const char* const* paths, const char* name,
                     const std::tr1::shared_ptr<FontMap>& fonts) {
    std::string what;
    what += "CLayout.cpp: in ";
    what += __FUNCTION__;
    return what;
}

std::list<std::string> MakePathList(const char* path) {
    std::list<std::string> paths;
    paths.push_back(std::string(path));
    return paths;
}

std::list<std::string> MakePathList(const char** paths) {
    std::list<std::string> list;
    for (; *paths != NULL; paths++) {
        list.push_back(std::string(*paths));
    }
    return list;
}

TPLPalette* FindImage(nw4r::lyt::MultiArcResourceAccessor& accessor, const char* name) {
    void* image = accessor.GetResource('timg', name, NULL);
    if (image == NULL) {
        std::string file(name);
        file += ".tpl";
        image = accessor.GetResource('timg', file.c_str(), NULL);
    }
    return static_cast<TPLPalette*>(image);
}

} // namespace

CLayout::CInitializeException::CInitializeException(int error, const char* path, const char* name,
                                                    const std::tr1::shared_ptr<FontMap>& fonts)
    : std::runtime_error(get_what(error, path, name, fonts).c_str()), error_(error), paths_(MakePathList(path)),
      name_(name), fonts_(fonts) {}

CLayout::CInitializeException::CInitializeException(int error, const char* const* paths, const char* name,
                                                    const std::tr1::shared_ptr<FontMap>& fonts)
    : std::runtime_error(get_what(error, paths, name, fonts).c_str()), error_(error),
      paths_(MakePathList(const_cast<const char**>(paths))), name_(name), fonts_(fonts) {}

float CLayout::CMotionProgram::GetFrame() const {
    switch (state_) {
        case STATE_WAITING:
            return 0.0f;
        case STATE_PLAYING:
        case STATE_LOOPED:
            return pane_->frame_;
        default:
            return length_;
    }
}

void CLayout::CMotionProgram::Wait() {
    while (state_ != STATE_FINISHED) {
        CFiber::Yield();
    }
}

void CLayout::CMotionProgram::WaitStart() {
    while (state_ == STATE_WAITING) {
        CFiber::Yield();
    }
}

CLayout::CLayout() : flags_(FLAG_VISIBLE), depthCompare_(GX_NEVER) {
    drawInfo_.SetLocationAdjust(true);
    SetViewScale(GetLocationAdjustScale());
    pixelScale_ = GetDefaultPixelScale();
    UpdateViewRect();
}

void CLayout::UpdateViewRect() {
    const GXRenderModeObj* mode = G3DState::GetRenderModeObj();
    viewRect_.right = 0.5f * (mode->viWidth * pixelScale_.x);
    viewRect_.top = 0.5f * (mode->viHeight * pixelScale_.y);
    viewRect_.left = -viewRect_.right;
    viewRect_.bottom = -viewRect_.top;
}

CLayout::~CLayout() {
    for (PaneMap::iterator pane = panes_.begin(); pane != panes_.end(); ++pane) {
        for (MotionList::iterator motion = (*pane).second->motions_.begin(); motion != (*pane).second->motions_.end();
             ++motion) {
            (*motion)->Finish();
        }
    }
    DetachChildren();
    Detach();
}

void CLayout::Load(const char* path, const char* name, const std::tr1::shared_ptr<FontMap>& fonts, int background) {
    int error = LoadFile(path, name, fonts, background);
    if (error != LOAD_OK) {
        OnError(CInitializeException(error, path, name, fonts));
    }
}

void CLayout::Load(const char* const* paths, const char* name, const std::tr1::shared_ptr<FontMap>& fonts,
                   int background) {
    int error = LoadFiles(paths, name, fonts, background);
    if (error != LOAD_OK) {
        OnError(CInitializeException(error, paths, name, fonts));
    }
}

int CLayout::LoadFile(const char* path, const char* name, const std::tr1::shared_ptr<FontMap>& fonts,
                      int background) {
    std::tr1::shared_ptr<CFileData> file = LoadResourceFile(path, 0, background);
    if (!file || !file->IsLoaded()) {
        return LOAD_ERROR_NO_FILE;
    }
    files_.push_back(file);

    std::tr1::shared_ptr<nw4r::lyt::ArcResourceLink> archive(new nw4r::lyt::ArcResourceLink);
    archive->Set(file->GetData(), "arc");
    archives_.reserve(1);
    archives_.push_back(archive);
    accessor_.Attach(archive.get());
    return Build(name, fonts);
}

int CLayout::LoadFiles(const char* const* paths, const char* name, const std::tr1::shared_ptr<FontMap>& fonts,
                       int background) {
    std::list<std::tr1::shared_ptr<CFileData> > files;
    for (; *paths != NULL; paths++) {
        std::tr1::shared_ptr<CFileData> file = LoadResourceFile(*paths, 0, background);
        if (!file || !file->IsLoaded()) {
            return LOAD_ERROR_NO_FILE;
        }
        files.push_back(file);
    }
    if (files.size() == 0) {
        return LOAD_ERROR_EMPTY_LIST;
    }
    files_.swap(files);

    archives_.reserve(files_.size());
    for (std::list<std::tr1::shared_ptr<CFileData> >::const_iterator file = files_.begin(); file != files_.end();
         ++file) {
        std::tr1::shared_ptr<nw4r::lyt::ArcResourceLink> archive(new nw4r::lyt::ArcResourceLink);
        archive->Set((*file)->GetData(), "arc");
        accessor_.Attach(archive.get());
        archives_.push_back(archive);
    }
    return Build(name, fonts);
}

int CLayout::LoadFromMemory(void* data, const char* name, const std::tr1::shared_ptr<FontMap>& fonts) throw() {
    std::tr1::shared_ptr<nw4r::lyt::ArcResourceLink> archive(new nw4r::lyt::ArcResourceLink);
    archive->Set(data, "arc");
    archives_.reserve(1);
    archives_.push_back(archive);
    accessor_.Attach(archive.get());
    return Build(name, fonts);
}

int CLayout::Build(const char* name, const std::tr1::shared_ptr<FontMap>& fonts) throw() {
    typedef std::vector<std::tr1::shared_ptr<nw4r::lyt::FontRefLink> > FontLinks;

    FontLinks links;
    if (fonts) {
        fonts_ = fonts;
        links.reserve(fonts_->size());
        for (FontMap::iterator font = fonts_->begin(); font != fonts_->end(); ++font) {
            std::tr1::shared_ptr<nw4r::lyt::FontRefLink> link(new nw4r::lyt::FontRefLink);
            link->Set((*font).first.c_str(), (*font).second.get());
            links.push_back(link);
            accessor_.RegistFont(link.get());
        }
    }

    layout_.reset(new nw4r::lyt::Layout);
    void* file = accessor_.GetResource('blyt', (std::string(name) + ".brlyt").c_str(), NULL);
    if (!layout_->Build(file, &accessor_)) {
        return LOAD_ERROR_NO_LAYOUT;
    }
    nw4r::ut::Rect rect = layout_->GetLayoutRect();
    drawInfo_.SetViewRect(rect);

    if (fonts) {
        for (FontLinks::iterator link = links.begin(); link != links.end(); ++link) {
            accessor_.UnregistFont(link->get());
        }
    }

    name_ = std::string(name) + "_";
    SetFlags(FLAG_MOVED | FLAG_LOADED);
    SetVisible(HasFlags(FLAG_VISIBLE));
    return LOAD_OK;
}

namespace {

// Negative until the first use
nw4r::math::_VEC2 defaultPixelScale = {-1.0f, -1.0f};
nw4r::math::_VEC2 locationAdjustScale = {-1.0f, -1.0f};

} // namespace

void SetLayoutErrorHandler(const CLayout::ErrorHandler& handler) {
    if (handler) {
        errorHandler.reset(new CLayout::ErrorHandler(handler));
    } else {
        errorHandler.reset();
    }
}

void CLayout::OnError(const CInitializeException& error) {
    if (errorHandler) {
        (*errorHandler)(error);
        OSPanic("CLayout.cpp", 337, error.what());
    } else {
        throw error;
    }
}

void CLayout::SetVisible(bool visible) {
    if (flags_ & FLAG_LOADED) {
        SetVisible(layout_->GetRootPane(), visible);
    } else if (visible) {
        flags_ |= FLAG_VISIBLE;
    } else {
        flags_ &= ~FLAG_VISIBLE;
    }
}

inline void CLayout::BindMotions() {
    for (PaneMap::iterator pane = panes_.begin(); pane != panes_.end(); ++pane) {
        const std::tr1::shared_ptr<PaneMP>& motions = (*pane).second;
        if (!motions->motions_.empty()) {
            const MotionPtr& motion = motions->motions_.front();
            motions->pane_->UnbindAnimation(motion->animation_, true);
            motions->pane_->BindAnimation(motion->animation_, true, false);
            // The motions of the children stay on top of this one
            for (std::set<nw4r::lyt::Pane*>::const_iterator child = motions->children_.begin();
                 child != motions->children_.end(); ++child) {
                (*child)->UnbindAnimation(motion->animation_, true);
            }
        }
    }
}

bool CLayout::IsVisible() const {
    if (HasFlags(FLAG_LOADED)) {
        return layout_->GetRootPane()->IsVisible();
    }
    return HasFlags(FLAG_VISIBLE);
}

void CLayout::SetViewScale(const nw4r::math::VEC2& scale) {
    drawInfo_.SetLocationAdjustScale(scale);
    UpdateViewRect();
}

nw4r::math::_VEC2 CLayout::GetViewScale() const {
    return drawInfo_.GetLocationAdjustScale();
}

CLayout::MotionPtr CLayout::PlayMotion(const char* name, nw4r::lyt::Pane* pane, float startFrame, float speed) {
    const MotionPtr& motion = CreateMotion(name, pane, startFrame, speed);
    if (!motion) {
        return motion;
    }
    return PlayMotion(motion);
}

CLayout::MotionPtr CLayout::PlayMotion(const MotionPtr& motion) {
    PaneMP* pane = motion->pane_;
    if (!pane->motions_.empty()) {
        pane->pane_->UnbindAnimation(pane->motions_.front()->animation_, true);
        for (MotionList::iterator other = pane->motions_.begin(); other != pane->motions_.end(); ++other) {
            (*other)->Finish();
        }
        pane->motions_.clear();
    }
    pane->motions_.push_back(motion);
    motion->state_ = CMotionProgram::STATE_PLAYING;
    SetFlags(FLAG_HAS_NEW_FRAMES);
    pane->hasNewFrame_ = true;
    BindMotions();
    if (0.0 <= motion->startFrame_) {
        pane->frame_ = motion->startFrame_;
    } else {
        UpdateMotions(pane, 0.0f);
    }
    return motion;
}

CLayout::MotionPtr CLayout::PlayMotion(const char* name, const char* paneName, float startFrame, float speed) {
    nw4r::lyt::Pane* pane = FindPane(paneName);
    if (pane != NULL) {
        return PlayMotion(name, pane, startFrame, speed);
    }
    return MotionPtr();
}

CLayout::MotionPtr CLayout::PlayMotionNext(const char* name, nw4r::lyt::Pane* pane, float startFrame, float speed) {
    const MotionPtr& motion = CreateMotion(name, pane, startFrame, speed);
    if (!motion) {
        return motion;
    }
    return PlayMotionNext(motion);
}

CLayout::MotionPtr CLayout::PlayMotionNext(const MotionPtr& motion) {
    PaneMP* pane = motion->pane_;
    if (pane->motions_.empty()) {
        return PlayMotion(motion);
    }
    MotionList::iterator next = ++pane->motions_.begin();
    for (MotionList::iterator other = next; other != pane->motions_.end(); ++other) {
        (*other)->Finish();
    }
    pane->motions_.erase(next, pane->motions_.end());
    pane->motions_.push_back(motion);
    return motion;
}

CLayout::MotionPtr CLayout::PlayMotionNext(const char* name, const char* paneName, float startFrame, float speed) {
    nw4r::lyt::Pane* pane = FindPane(paneName);
    if (pane != NULL) {
        return PlayMotionNext(name, pane, startFrame, speed);
    }
    return MotionPtr();
}

CLayout::MotionPtr CLayout::EnqueueMotion(const char* name, nw4r::lyt::Pane* pane, float startFrame, float speed) {
    const MotionPtr& motion = CreateMotion(name, pane, startFrame, speed);
    if (!motion) {
        return motion;
    }
    return EnqueueMotion(motion);
}

CLayout::MotionPtr CLayout::EnqueueMotion(const MotionPtr& motion) {
    PaneMP* pane = motion->pane_;
    if (pane->motions_.empty()) {
        return PlayMotion(motion);
    }
    if (pane->motions_.size() == 1) {
        return PlayMotionNext(motion);
    }
    pane->motions_.push_back(motion);
    return motion;
}

CLayout::MotionPtr CLayout::EnqueueMotion(const char* name, const char* paneName, float startFrame, float speed) {
    nw4r::lyt::Pane* pane = FindPane(paneName);
    if (pane != NULL) {
        return EnqueueMotion(name, pane, startFrame, speed);
    }
    return MotionPtr();
}

void CLayout::StopMotions(nw4r::lyt::Pane* pane) {
    if (pane == NULL) {
        pane = layout_->GetRootPane();
    }
    PaneMap::iterator found = panes_.find(pane);
    if (found != panes_.end()) {
        const std::tr1::shared_ptr<PaneMP>& motions = (*found).second;
        if (!motions->motions_.empty()) {
            MotionList::iterator current = motions->motions_.begin();
            (*current)->animation_->SetFrame(motions->frame_);
            motions->pane_->Animate(0);
            motions->pane_->UnbindAnimation((*current)->animation_, true);
            for (MotionList::iterator motion = motions->motions_.begin(); motion != motions->motions_.end();
                 ++motion) {
                (*motion)->Finish();
            }
            motions->motions_.clear();
            motions->hasNewFrame_ = false;
            SetMoved();
        }
    }
}

u16 CLayout::GetMotionLength(const char* name) {
    if (name != NULL) {
        nw4r::lyt::AnimTransform* animation = FindAnimation(name);
        if (animation != NULL) {
            return animation->GetFrameSize();
        }
    }
    return 0;
}

nw4r::lyt::AnimTransform* CLayout::FindAnimation(const char* name) {
    AnimationMap::iterator animation = animations_.find(std::string(name));
    if (animation == animations_.end()) {
        void* file = accessor_.GetResource('anim', name, NULL);
        if (file != NULL) {
            animation = animations_.insert(AnimationMap::value_type(
                                               std::string(name), layout_->CreateAnimTransform(file, &accessor_)))
                            .first;
        } else {
            std::string path = name_ + name + ".brlan";
            file = accessor_.GetResource('anim', path.c_str(), NULL);
            if (file != NULL) {
                animation = animations_.insert(AnimationMap::value_type(
                                                   std::string(name), layout_->CreateAnimTransform(file, &accessor_)))
                                .first;
            } else {
                return NULL;
            }
        }
    }
    return (*animation).second;
}

CLayout::MotionPtr CLayout::CreateMotion(const char* name, nw4r::lyt::Pane* pane, float startFrame, float speed) {
    if (name == NULL) {
        return MotionPtr();
    }
    nw4r::lyt::AnimTransform* animation = FindAnimation(name);
    if (animation != NULL) {
        MotionPtr motion(new CMotionProgram);
        motion->startFrame_ = startFrame;
        motion->speed_ = speed;
        motion->animation_ = animation;
        motion->pane_ = GetPaneMotions(pane);
        motion->length_ = motion->animation_->GetFrameSize();
        if (!motion->animation_->IsLoopData()) {
            motion->length_--;
        }
        motion->state_ = CMotionProgram::STATE_WAITING;
        return motion;
    }
    return MotionPtr();
}

CLayout::PaneMP* CLayout::GetPaneMotions(nw4r::lyt::Pane* pane) {
    typedef std::set<nw4r::lyt::Pane*> PaneSet;

    if (pane == NULL) {
        pane = layout_->GetRootPane();
    }
    std::tr1::shared_ptr<PaneMP>& entry = panes_[pane];
    if (!entry) {
        entry.reset(new PaneMP);
        entry->pane_ = pane;
        entry->frame_ = 0.0f;
        entry->hasNewFrame_ = false;

        for (PaneMap::iterator it = panes_.begin(); it != panes_.end(); ++it) {
            nw4r::lyt::Pane* child = (*it).first;
            for (nw4r::lyt::Pane* parent = child->GetParent(); parent != NULL; parent = parent->GetParent()) {
                PaneMap::iterator found = panes_.find(parent);
                if (found != panes_.end()) {
                    PaneSet::iterator inserted = (*found).second->children_.insert(child).first;
                }
            }
        }

        // Only the nearest ones are necessary
        for (PaneMap::iterator it = panes_.begin(); it != panes_.end(); ++it) {
            PaneSet& children = (*it).second->children_;
        restart:
            PaneSet::iterator child;
            for (child = children.begin(); child != children.end(); ++child) {
                for (nw4r::lyt::Pane* parent = (*child)->GetParent(); parent != NULL; parent = parent->GetParent()) {
                    PaneSet::const_iterator found = children.find(parent);
                    if (found != children.end()) {
                        children.erase(child);
                        goto restart;
                    }
                }
            }
        }
    }
    return entry.get();
}

void CLayout::UpdateMotions(PaneMP* pane, float frames) {
    if (pane->motions_.empty()) {
        pane->frame_ += frames;
        return;
    }
    for (;;) {
        MotionList::iterator motion = pane->motions_.begin();
        float length = (*motion)->length_;
        pane->frame_ += frames * (*motion)->speed_;
        if (pane->frame_ < length) {
            pane->hasNewFrame_ = true;
            return;
        }
        pane->frame_ -= length;
        if (pane->motions_.size() >= 2) {
            frames = pane->frame_ / (*motion)->speed_;
            pane->pane_->UnbindAnimation((*motion)->animation_, true);
            (*motion)->Finish();
            pane->motions_.pop_front();

            float startFrame = (*pane->motions_.begin())->startFrame_;
            pane->frame_ = startFrame < 0.0f ? 0.0f : startFrame;
            (*pane->motions_.begin())->state_ = CMotionProgram::STATE_PLAYING;
            BindMotions();
        } else if ((*motion)->animation_->IsLoopData()) {
            (*motion)->state_ = CMotionProgram::STATE_LOOPED;
            frames = 0.0f;
        } else {
            pane->frame_ /= (*motion)->speed_;
            (*motion)->animation_->SetFrame((*motion)->animation_->GetFrameSize());
            pane->pane_->Animate(0);
            pane->pane_->UnbindAnimation((*motion)->animation_, true);
            (*motion)->Finish();
            pane->motions_.pop_front();
            pane->hasNewFrame_ = false;
            SetMoved();
            return;
        }
    }
}

__declspec(noinline) void CLayout::ApplyNewFrames() {
    if (HasFlags(FLAG_LOADED | FLAG_HAS_NEW_FRAMES) && !panes_.empty()) {
        for (PaneMap::iterator pane = panes_.begin(); pane != panes_.end(); ++pane) {
            if ((*pane).second->hasNewFrame_ && !(*pane).second->motions_.empty()) {
                (*(*pane).second->motions_.begin())->animation_->SetFrame((*pane).second->frame_);
                (*pane).second->pane_->Animate(0);
                (*pane).second->hasNewFrame_ = false;
            }
        }
        flags_ &= ~FLAG_HAS_NEW_FRAMES;
        SetMoved();
    }
}

nw4r::lyt::Pane* CLayout::FindPane(const char* name) {
    return layout_->GetRootPane()->FindPaneByName(name, true);
}

inline void CLayout::SetMoved() {
    if (!(flags_ & FLAG_MOVED)) {
        flags_ |= FLAG_MOVED;
        if (attach_ && !attach_->children_.empty()) {
            for (std::set<CLayout*>::const_iterator child = attach_->children_.begin();
                 child != attach_->children_.end(); ++child) {
                (*child)->SetMoved();
            }
        }
    }
}

void CLayout::CalculateMtx(bool force) {
    if (HasFlags(FLAG_LOADED)) {
        ApplyNewFrames();
        if (force) {
            SetMoved();
        }
        if (HasFlags(FLAG_MOVED)) {
            if (attach_ && attach_->parent_ != NULL) {
                CalculateAttachedMtx();
            } else {
                layout_->CalculateMtx(drawInfo_);
            }
            flags_ &= ~FLAG_MOVED;
        }
    }
}

inline float CLayout::GetLayoutAlpha() {
    return GetFinalAlpha(GetRootPane());
}

void CLayout::CalculateAttachedMtx() {
    attach_->parent_->CalculateMtx(false);
    const nw4r::lyt::Pane* place = attach_->pane_;
    nw4r::lyt::Pane* root = layout_->GetRootPane();
    if (!place->IsVisible()) {
        root->SetVisible(false);
        return;
    }
    float alpha = GetLayoutAlpha();
    if (alpha == 0.0f) {
        root->SetVisible(false);
        return;
    }

    root->SetVisible(true);
    root->SetGlobalMtx(attach_->pane_->GetGlobalMtx());
    root->SetAlpha(attach_->pane_->GetAlpha());
    root->SetGlobalAlpha(attach_->pane_->GetGlobalAlpha());

    float previousAlpha = drawInfo_.GetGlobalAlpha();
    bool previousInfluenced = drawInfo_.IsInfluencedAlpha();
    if (alpha < 1.0f) {
        drawInfo_.SetGlobalAlpha(alpha);
        drawInfo_.SetInfluencedAlpha(true);
    }
    for (nw4r::lyt::Pane::PaneList::Iterator child = root->GetChildList().GetBeginIter();
         child != root->GetChildList().GetEndIter(); ++child) {
        child->CalculateMtx(drawInfo_);
    }
    drawInfo_.SetGlobalAlpha(previousAlpha);
    drawInfo_.SetInfluencedAlpha(previousInfluenced);
}

void CLayout::SetVisible(nw4r::lyt::Pane* pane, bool visible) {
    if (pane == NULL) {
        pane = layout_->GetRootPane();
    }
    pane->SetVisible(visible);
    if (attach_ && attach_->pane_ != NULL && pane == layout_->GetRootPane()) {
        attach_->parent_->SetVisible(attach_->pane_, visible);
    } else if (visible) {
        SetMoved();
    }
}

void CLayout::SetVisible(const char* paneName, bool visible) {
    nw4r::lyt::Pane* pane = FindPane(paneName);
    if (pane != NULL) {
        SetVisible(pane, visible);
    }
}

bool CLayout::SetTexture(nw4r::lyt::Pane* pane, const nw4r::lyt::TexMap& texture, int index) {
    if (pane == NULL) {
        return false;
    }
    nw4r::lyt::Material* material = pane->GetMaterial();
    if (index < 0) {
        const nw4r::lyt::res::ExtUserData* userData = pane->FindExtUserDataByName("REPLACE_TEXTURE");
        if (userData != NULL && userData->GetType() == nw4r::lyt::res::ExtUserData::TYPE_INT) {
            bool isReplaced = false;
            for (u16 i = 0; i < userData->count; i++) {
                int textureIndex = userData->GetIntArray()[i];
                if (textureIndex < material->GetTexCoordGenNum()) {
                    *material->GetTexturePtr(textureIndex) = texture;
                    isReplaced = true;
                }
            }
            return isReplaced;
        }
        index = 0;
    }
    if (index < material->GetTexCoordGenNum()) {
        *material->GetTexturePtr(index) = texture;
        return true;
    }
    return false;
}

bool CLayout::SetTexture(const char* paneName, const nw4r::lyt::TexMap& texture, int index) {
    nw4r::lyt::Pane* pane = FindPane(paneName);
    if (pane != NULL) {
        return SetTexture(pane, texture, index);
    }
    return false;
}

bool CLayout::SetImage(const char* paneName, const char* imageName, int index) {
    nw4r::lyt::Pane* pane = FindPane(paneName);
    if (pane != NULL) {
        TPLPalette* image = FindImage(accessor_, imageName);
        if (image == NULL) {
            return false;
        }
        nw4r::lyt::TexMap texture(image, 0);
        texture.SetBiasClampEnable(false);
        texture.SetAnisotropy(GX_ANISO_1);
        return SetTexture(pane, texture, index);
    }
    return false;
}

bool CLayout::AttachLayout(nw4r::lyt::Pane* pane, CLayout* layout) {
    if (layout->attach_) {
        if (layout->attach_->parent_ != NULL) {
            return false;
        }
    } else {
        layout->attach_.reset(new CAttach);
    }
    layout->attach_->parent_ = this;
    layout->attach_->pane_ = pane;
    if (!attach_) {
        attach_.reset(new CAttach);
    }
    std::set<CLayout*>::iterator child = attach_->children_.insert(layout).first;
    return true;
}

bool CLayout::AttachLayout(const char* paneName, CLayout* layout) {
    nw4r::lyt::Pane* pane = FindPane(paneName);
    if (pane != NULL) {
        return AttachLayout(pane, layout);
    }
    return false;
}

bool CLayout::Detach() {
    if (!attach_ || attach_->parent_ == NULL) {
        return false;
    }
    CLayout* parent = attach_->parent_;
    attach_->parent_ = NULL;
    attach_->pane_ = NULL;
    if (attach_->children_.empty()) {
        attach_.reset();
    }
    parent->attach_->children_.erase(this);
    if (parent->attach_->children_.empty() && parent->attach_->parent_ == NULL) {
        parent->attach_.reset();
    }
    return true;
}

void CLayout::DetachChildren() {
    if (attach_) {
        // A copy, because Detach changes the original
        std::set<CLayout*> children(attach_->children_);
        for (std::set<CLayout*>::const_iterator child = children.begin(); child != children.end(); ++child) {
            (*child)->Detach();
        }
    }
}

float CLayout::GetFinalAlpha(nw4r::lyt::Pane* pane) {
    if (pane == layout_->GetRootPane()) {
        nw4r::lyt::Pane* place = static_cast<CLayout*>(this)->attach_->pane_;
        if (place != NULL) {
            return static_cast<CLayout*>(this)->attach_->parent_->GetFinalAlpha(place);
        }
    }
    if (pane != NULL) {
        if (!pane->IsVisible()) {
            return 0.0f;
        }
        float alpha = GetFinalAlpha(pane->GetParent());
        u8 paneAlpha = pane->GetAlpha();
        if (paneAlpha != 255) {
            return alpha * paneAlpha * (1.0f / 255.0f);
        }
        return alpha;
    }
    return 1.0f;
}

namespace {

const char* const TEXT_PANE_SUFFIXES[] = {"_nw", "_n", "_ne", "_w", "_e", "_sw", "_s", "_se", "_c", "", NULL};

} // namespace

nw4r::lyt::TextBox* CLayout::SetText(const char* paneName, const wchar_t* text) {
    nw4r::lyt::TextBox* last = NULL;
    int length = wcslen(text);
    for (const char* const* suffix = TEXT_PANE_SUFFIXES; *suffix != NULL; suffix++) {
        nw4r::lyt::Pane* pane = FindPane((std::string(paneName) + *suffix).c_str());
        if (pane != NULL) {
            nw4r::lyt::TextBox* textBox = nw4r::ut::DynamicCast<nw4r::lyt::TextBox*>(pane);
            if (textBox != NULL) {
                textBox->AllocStringBuffer(length);
                textBox->SetString(text, 0);
                last = textBox;
            }
        }
    }
    return last;
}

nw4r::math::_VEC2 CLayout::NormalizePosition(const nw4r::math::VEC2& position) {
    nw4r::math::_VEC2 result;
    result.y = -2.0f * ((position.y - viewRect_.bottom) / (viewRect_.top - viewRect_.bottom) - 0.5f);
    result.x = 2.0f * ((position.x - viewRect_.left) / (viewRect_.right - viewRect_.left) - 0.5f);
    return result;
}

void CLayout::Calc() {
    if (!panes_.empty()) {
        for (PaneMap::iterator pane = panes_.begin(); pane != panes_.end(); ++pane) {
            UpdateMotions((*pane).second.get(), 1.0f);
        }
    }
}

inline void CLayout::SetProjection(Mtx44 projection) {
    const GXRenderModeObj* mode = G3DState::GetRenderModeObj();
    nw4r::ut::Rect rect = viewRect_;
    C_MTXOrtho(projection, rect.top, rect.bottom, rect.left, rect.right, 0.0f, 500.0f);
    GXSetProjection(projection, GX_ORTHOGRAPHIC);
    Viewport viewport = {0.0f, 0.0f, 0.0f, 0.0f};
    float width = mode->fbWidth;
    float height = mode->efbHeight;
    viewport.SetSize(width, height);
    ScissorBox scissor = {0, 0, mode->fbWidth, mode->efbHeight};
    GXSetViewport(viewport.x, viewport.y, viewport.width, viewport.height, 0.0f, 1.0f);
    GXSetScissor(scissor.x, scissor.y, scissor.width, scissor.height);
}

void CLayout::Draw() {
    if (HasFlags(FLAG_LOADED)) {
        CalculateMtx(false);
        if (IsVisible()) {
            Mtx44 projection;
            SetProjection(projection);
            drawInfo_.SetViewMtx(
                nw4r::math::MTX34(1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, -250.0f));
            GXSetZMode(depthCompare_ != GX_NEVER, depthCompare_, depthCompare_ != GX_NEVER);
            GXSetCullMode(GX_CULL_NONE);
            layout_->Draw(drawInfo_);
            G3DState::Invalidate();
        }
    }
}

void CLayout::Draw(const nw4r::math::VEC2& size) {
    if (HasFlags(FLAG_LOADED)) {
        CalculateMtx(false);
        Mtx44 projection;
        C_MTXOrtho(projection, size.y / 2.0f, -size.y / 2.0f, -size.x / 2.0f, size.x / 2.0f, 0.0f, 500.0f);
        GXSetProjection(projection, GX_ORTHOGRAPHIC);
        GXSetViewport(0.0f, 0.0f, size.x, size.y, 0.0f, 1.0f);
        GXSetScissor(0, 0, size.x, size.y);
        nw4r::math::MTX34 viewMatrix;
        nw4r::math::MTX34Identity(&viewMatrix);
        drawInfo_.SetViewMtx(viewMatrix);
        GXSetZMode(depthCompare_ != GX_NEVER, depthCompare_, depthCompare_ != GX_NEVER);
        GXSetCullMode(GX_CULL_NONE);
        layout_->Draw(drawInfo_);
        G3DState::Invalidate();
    }
}
