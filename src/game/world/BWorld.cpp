#include <vector>

#include "game/world/BWorld.h"

#include <map>

#include "game/audio/Sound.h"
#include "game/core/MainLoop.h"
#include "game/core/Math.h"
#include "game/core/Memory.h"
#include "game/graphics/CEffect.h"
#include "game/graphics/Display.h"
#include "game/graphics/EffectGroupID.h"
#include "game/graphics/ScnMdlSimpleData.h"
#include "game/graphics/WorkBuffer.h"
#include "game/io/CFileData.h"
#include "game/world/BWorldCamera.h"
#include "game/world/CKDTree.h"
#include "game/world/CShadowCamera.h"
#include "revolution/gx.h"
#include "revolution/gx/GXVertex.h"
#include "revolution/mtx.h"

using nw4r::g3d::AnmScn;
using nw4r::g3d::AnmScnRes;
using nw4r::g3d::Camera;
using nw4r::g3d::CameraData;
namespace G3DState = nw4r::g3d::G3DState;
using nw4r::g3d::ResAnmScn;
using nw4r::g3d::ResFile;
using nw4r::g3d::ScnGroup;
using nw4r::g3d::ScnRoot;
using nw4r::math::MTX34;
using nw4r::math::VEC3;

namespace {

// The library of particles draws one of its textures, and the world puts another picture in it
class SavedTexture {
public:
    void Save(nw4r::ef::ResTexture texture);
    void Restore();

private:
    nw4r::ef::ResTexture texture_;
    u16 width_;
    u16 height_;
    u8 format_;
    bool hasPalette_;
    u8 paletteFormat_;
    u16 paletteEntryCount_;
    u8 hasMipmap_;
    u8* image_;
    u8* palette_;
};

} // namespace

struct BWorld::EffectData {
    u32 lastID;
    u32 group;
    u32 pausedGroup; // The effects of this group also run when the world is paused
    std::vector<std::tr1::shared_ptr<CEffect> > effects;
    bool hasCapture;
    COffScreenTexture capture;
    SavedTexture savedTexture;
    u32 captureGroup;
};

struct BWorld::OutlineData {
    COffScreenTexture texture; // The alpha has the number of the object
    int width;
    u8 alpha;
    nw4r::ut::Color color __attribute__((aligned(4)));
};

BWorld::Desc::Desc()
    : drawType_(0), objectCapacity_(0), outlineCapacity_(0), modelCapacity_(0), scnObjCapacity_(0), effectCapacity_(0),
      isCaptureEnabled_(false), isSoundListenerEnabled_(false) {}

void BWorld::Desc::SetDrawType(u32 type) {
    drawType_ = type;
}

void BWorld::Desc::SetObjectCapacity(u32 capacity) {
    objectCapacity_ = capacity;
}

void BWorld::Desc::SetOutlineCapacity(u32 capacity) {
    outlineCapacity_ = capacity;
}

void BWorld::Desc::SetModelCapacity(u32 capacity) {
    modelCapacity_ = capacity;
}

void BWorld::Desc::SetScnObjCapacity(u32 capacity) {
    scnObjCapacity_ = capacity;
}

void BWorld::Desc::SetEffectCapacity(u32 capacity) {
    effectCapacity_ = capacity;
}

void BWorld::Desc::SetCaptureEnable(bool isEnabled) {
    isCaptureEnabled_ = isEnabled;
}

void BWorld::Desc::SetSoundListenerEnable(bool isEnabled) {
    isSoundListenerEnabled_ = isEnabled;
}

void SavedTexture::Save(nw4r::ef::ResTexture texture) {
    if (!texture.IsValid()) {
        return;
    }
    texture_ = texture;
    width_ = texture.ptr()->width;
    height_ = texture.ptr()->height;
    format_ = texture.ptr()->format;
    hasPalette_ = texture.ptr()->format == GX_TF_C4 || texture.ptr()->format == GX_TF_C8 ||
                  texture.ptr()->format == GX_TF_C14X2;
    hasMipmap_ = texture.ptr()->hasMipmap;
    image_ = texture.ptr()->image;
    if (hasPalette_) {
        paletteFormat_ = texture.ptr()->paletteFormat;
        paletteEntryCount_ = texture.ptr()->paletteEntryCount;
        palette_ = texture.ptr()->palette;
    }
}

void SavedTexture::Restore() {
    if (!texture_.IsValid()) {
        return;
    }
    texture_.SetWidth(width_);
    texture_.SetHeight(height_);
    texture_.SetFormat(format_);
    texture_.SetMipmap(hasMipmap_);
    texture_.SetTexture(image_);
    if (hasPalette_) {
        texture_.SetTlutFormat(paletteFormat_);
        texture_.SetTlutEntries(paletteEntryCount_);
        texture_.SetTlut(palette_);
    }
}

BWorld::BWorld(const Desc& desc)
    : flags_(0), lastID_(0), frameCount_(0), drawType_(desc.GetDrawType()), entries_(desc.GetObjectCapacity()),
      first_(NULL), last_(NULL), modelTree_(new CKDTree<BModelObj>) {
    SetCalcEnabled(true);

    scene_.reset(ScnRoot::Construct(GetGameAllocator(), NULL, 16, desc.GetScnObjCapacity()), DestroyG3dObj);
    outlineGroup_.reset(ScnGroup::Construct(GetGameAllocator(), NULL, desc.GetOutlineCapacity()), DestroyG3dObj);
    modelGroup_.reset(ScnGroup::Construct(GetGameAllocator(), NULL, desc.GetModelCapacity()), DestroyG3dObj);

    if (desc.GetEffectCapacity() != 0) {
        u32 group = AllocEffectGroupID();
        if (group != NO_EFFECT_GROUP) {
            effectData_.reset(new EffectData);
            effectData_->group = group;
            effectData_->pausedGroup = AllocEffectGroupID();
            effectData_->lastID = 0;
            effectData_->effects.resize(desc.GetEffectCapacity());
            effectData_->hasCapture = false;
            effectData_->captureGroup = NO_EFFECT_GROUP;

            if (desc.IsCaptureEnable()) {
                nw4r::ef::ResTexture texture = nw4r::ef::Resource::GetInstance()->FindTexture("dummy_capture", NULL);
                if (texture.IsValid()) {
                    const GXRenderModeObj* mode = G3DState::GetRenderModeObj();
                    effectData_->capture.Init(GetWorkBuffer(0)->GetMemory(), GetWorkBuffer(0)->GetSize(), mode->fbWidth,
                                              mode->efbHeight, GX_TF_RGB565, GX_CLAMP, GX_LINEAR);
                    effectData_->savedTexture.Save(nw4r::ef::ResTexture(texture));
                    texture.SetWidth(effectData_->capture.GetWidth());
                    texture.SetHeight(effectData_->capture.GetHeight());
                    texture.SetFormat(effectData_->capture.GetFormat());
                    texture.SetMipmap(false);
                    texture.SetTexture(effectData_->capture.GetImage());
                    effectData_->hasCapture = true;
                    effectData_->captureGroup = AllocEffectGroupID();
                }
            }
        }
    }

    if (drawType_ == DRAW_OUTLINE || drawType_ == DRAW_OUTLINE_ALPHA) {
        outlineData_.reset(new OutlineData);
        const GXRenderModeObj* mode = G3DState::GetRenderModeObj();
        outlineData_->texture.Init(GetWorkBuffer(0)->GetMemory(), GetWorkBuffer(0)->GetSize(), mode->fbWidth,
                                   mode->efbHeight, GX_TF_I8, GX_CLAMP, GX_NEAR);
        outlineData_->width = 1;
        outlineData_->alpha = 255;
        outlineData_->color = 0xFF000000;
    }

    SetFlags(FLAG_MOVES_SOUND_LISTENER, desc.IsSoundListenerEnable());
}

BWorld::~BWorld() {
    for (std::vector<BWorldEntry>::iterator entry = entries_.begin(); entry != entries_.end(); ++entry) {
        Remove(entry->object);
    }

    if (HasEffects()) {
        FinishEffects(TRUE);
        if (effectData_->hasCapture) {
            effectData_->savedTexture.Restore();
        }
        if (effectData_->captureGroup != NO_EFFECT_GROUP) {
            FreeEffectGroupID(effectData_->captureGroup);
        }
        if (effectData_->pausedGroup != NO_EFFECT_GROUP) {
            FreeEffectGroupID(effectData_->pausedGroup);
        }
        FreeEffectGroupID(effectData_->group);
        effectData_.reset();
    }
}

void BWorld::SetCalcEnabled(bool isEnabled) {
    if (!isEnabled) {
        flags_ |= FLAG_CALC_DISABLED;
    } else {
        flags_ &= ~FLAG_CALC_DISABLED;
    }
}

void BWorld::Pause() {
    flags_ = (flags_ & ~FLAG_WILL_RESUME) | FLAG_WILL_PAUSE;
}

void BWorld::Resume() {
    flags_ = (flags_ & ~FLAG_WILL_PAUSE) | FLAG_WILL_RESUME;
}

BWorldCamera* BWorld::GetCamera(int index) {
    if (index < 0 || cameras_.size() <= static_cast<u32>(index)) {
        return NULL;
    }
    return cameras_[index].lock().get();
}

bool BWorld::AddCamera(std::tr1::shared_ptr<BWorldCamera> camera, u32 index) {
    if (!AddObject(camera)) {
        return false;
    }
    SetCamera(camera, index);
    return true;
}

void BWorld::SetCamera(std::tr1::shared_ptr<BWorldCamera> camera, u32 index) {
    ClearCamera(index);
    if (index >= cameras_.size()) {
        cameras_.resize(index + 1);
    }
    cameras_[index] = camera;
    camera->SetIndex(index);
    if (std::tr1::shared_ptr<CShadowCamera> shadowCamera = DynamicCast<CShadowCamera>(camera)) {
        shadowCamera_ = shadowCamera;
    }
    camera->OnIndexChange(-1);
}

int BWorld::AddCamera(std::tr1::shared_ptr<BWorldCamera> camera) {
    if (!AddObject(camera)) {
        return -1;
    }
    return AttachCamera(camera);
}

int BWorld::AttachCamera(std::tr1::shared_ptr<BWorldCamera> camera) {
    if (camera->GetIndex() >= 0 && GetCamera(camera->GetIndex()) == camera.get()) {
        return camera->GetIndex();
    }

    int index;
    for (index = 0; index < static_cast<int>(cameras_.size()); index++) {
        if (!cameras_[index].lock()) {
            break;
        }
    }
    if (index < 32) {
        SetCamera(camera, index);
        return index;
    }
    return -1;
}

void BWorld::RemoveCamera(std::tr1::shared_ptr<BWorldCamera> camera) {
    if (camera) {
        ClearCamera(camera->GetIndex());
    }
}

void BWorld::ClearCamera(u32 index) {
    if (index >= cameras_.size()) {
        return;
    }
    std::tr1::shared_ptr<BWorldCamera> camera = cameras_[index].lock();
    cameras_[index].reset();
    if (camera) {
        camera->SetIndex(-1);
        camera->OnIndexChange(index);
    }
    if (camera.get() == currentCamera_.lock().get()) {
        currentCamera_.reset();
    }
    if (IsKindOf<CShadowCamera>(camera) && camera.get() == shadowCamera_.lock().get()) {
        shadowCamera_.reset();
    }
}

CShadowCamera* BWorld::GetShadowCamera() {
    return shadowCamera_.lock().get();
}

void BWorld::SetCurrentCamera(std::tr1::shared_ptr<BWorldCamera> camera) {
    currentCamera_ = camera;
}

BWorldCamera* BWorld::GetCurrentCamera() {
    return currentCamera_.lock().get();
}

Camera BWorld::GetG3dCamera() {
    BWorldCamera* camera = currentCamera_.lock().get();
    if (camera) {
        return camera->GetG3dCamera();
    }
    return scene_->GetCamera(0);
}

void BWorld::SetOutlineAlpha(u8 alpha) {
    if (outlineData_) {
        outlineData_->alpha = alpha;
    }
}

void BWorld::SetOutlineWidth(int width) {
    if (outlineData_) {
        outlineData_->width = width;
    }
}

// The texture has the number of an object in each pixel. The outline goes where the pixel to the right or the one
// below is of another object.
void BWorld::DrawOutline() {
    Display::ResetState();
    u16 width = outlineData_->texture.GetWidth();
    u16 height = outlineData_->texture.GetHeight();
    GXPixModeSync();
    GXInvalidateTexAll();
    GXLoadTexObj(&outlineData_->texture.GetTexObj(), GX_TEXMAP0);

    Mtx44 projection;
    C_MTXOrtho(projection, 0.0f, height, 0.0f, width, 0.0f, 1.0f);
    GXSetProjection(projection, GX_ORTHOGRAPHIC);
    Mtx identity;
    PSMTXIdentity(identity);
    GXLoadPosMtxImm(identity, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetViewport(0.0f, 0.0f, width, height, 0.1f, 1000.0f);

    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT7, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT7, GX_VA_TEX0, GX_TEX_ST, GX_U8, 0);
    GXSetNumChans(0);
    GXSetNumTexGens(3);
    GXSetNumTevStages(3);
    GXSetNumIndStages(0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_COLOR1A1, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);

    Mtx rightMtx;
    PSMTXIdentity(rightMtx);
    rightMtx[0][3] = static_cast<float>(outlineData_->width) / width;
    GXLoadTexMtxImm(rightMtx, GX_TEXMTX0, GX_MTX2x4);
    Mtx downMtx;
    PSMTXIdentity(downMtx);
    downMtx[1][3] = static_cast<float>(outlineData_->width) / height;
    GXLoadTexMtxImm(downMtx, GX_TEXMTX1, GX_MTX2x4);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTexCoordGen2(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX0, GX_FALSE, GX_PTIDENTITY);
    GXSetTexCoordGen2(GX_TEXCOORD2, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX1, GX_FALSE, GX_PTIDENTITY);

    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);

    GXColor color = outlineData_->color;
    color.a = outlineData_->alpha;
    GXSetTevColor(GX_TEVREG1, color);
    GXSetTevColor(GX_TEVREG2, nw4r::ut::Color(0x82828201));

    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_TEXA, GX_CC_C2, GX_CC_C1, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_COMP_R8_EQ, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVREG0);

    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD1, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE1);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_TEXA, GX_CC_C2, GX_CC_C1, GX_CC_CPREV);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_COMP_R8_EQ, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_TEXA, GX_CA_A0, GX_CA_A2, GX_CA_ZERO);
    GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_COMP_A8_EQ, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);

    GXSetTevOrder(GX_TEVSTAGE2, GX_TEXCOORD2, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE2);
    GXSetTevColorIn(GX_TEVSTAGE2, GX_CC_TEXA, GX_CC_C2, GX_CC_C1, GX_CC_CPREV);
    GXSetTevColorOp(GX_TEVSTAGE2, GX_TEV_COMP_R8_EQ, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE2, GX_CA_TEXA, GX_CA_A0, GX_CA_APREV, GX_CA_A1);
    GXSetTevAlphaOp(GX_TEVSTAGE2, GX_TEV_COMP_A8_EQ, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);

    GXSetAlphaCompare(GX_EQUAL, color.a, GX_AOP_OR, GX_NEVER, 0);
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    GXSetZCompLoc(GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_COPY);
    GXSetZMode(GX_FALSE, GX_NEVER, GX_FALSE);

    GXBegin(GX_QUADS, GX_VTXFMT7, 4);
    GXPosition3f32(0.0f, 0.0f, 0.0f);
    GXTexCoord2u8(0, 0);
    GXPosition3f32(width, 0.0f, 0.0f);
    GXTexCoord2u8(1, 0);
    GXPosition3f32(width, height, 0.0f);
    GXTexCoord2u8(1, 1);
    GXPosition3f32(0.0f, height, 0.0f);
    GXTexCoord2u8(0, 1);
    GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_OR, GX_ALWAYS, 0);
    GXSetZMode(GX_FALSE, GX_NEVER, GX_FALSE);
}

static inline bool SetLights(const std::tr1::shared_ptr<ScnRoot>& scene, ResAnmScn animation) {
    if (!animation.IsValid() || !animation.Bind() || !animation.HasResLightSet()) {
        return false;
    }
    std::tr1::shared_ptr<AnmScnRes> player(AnmScnRes::Construct(GetGameAllocator(), NULL, animation, true),
                                           DestroyG3dObj);
    player->SetFrame(0.0f);
    if (player->GetLightSetMaxRefNumber() != 0) {
        player->GetLightSetting(&scene->GetLightSetting());
    }
    return true;
}

inline std::tr1::shared_ptr<CFileData> LoadFile(const char* path, u32 flags, int background) {
    return CreateFileData(path, flags, background);
}

bool BWorld::LoadLights(const char* path, const char* name, bool background) {
    std::tr1::shared_ptr<CFileData> file = LoadFile(path, 0, background);
    if (!file) {
        return false;
    }
    ResFile resource(file->GetData());
    ResAnmScn animation = resource.GetResAnmScn(name);
    return SetLights(scene_, animation);
}

bool BWorld::AddGround(std::tr1::shared_ptr<BWorldObj> ground) {
    if (!AddObject(ground)) {
        return false;
    }
    SetGround(ground);
    return true;
}

void BWorld::SetGround(std::tr1::shared_ptr<BWorldObj> ground) {
    ground_ = ground;
}

bool BWorld::Add(std::tr1::shared_ptr<BWorldObj> object) {
    if (!AddObject(object)) {
        return false;
    }
    if (IsKindOf<BWorldCamera>(object)) {
        AttachCamera(DynamicCast<BWorldCamera>(object));
    }
    return true;
}

bool BWorld::AddObject(std::tr1::shared_ptr<BWorldObj> object) {
    if (object) {
        if (object->world_ != NULL) {
            return true;
        }

        u32 capacity = entries_.size();
        for (u32 i = 1; i <= capacity; i++) {
            u32 id = lastID_ + i;
            if (id & 0x80000000) {
                return false;
            }
            u32 index = id % capacity;
            if (!entries_[index].object) {
                lastID_ = id;
                object->world_ = this;
                object->id_ = lastID_;

                BWorldEntry* entry;
                BWorldEntry* entries = reinterpret_cast<BWorldEntry*>(reinterpret_cast<u32>(&entries_[0]));
                entry = entries + index;
                entry->object = object;
                u32 type = object->type_;
                entry->flags = type | BWorldEntry::IS_NEW;

                if (first_ == NULL) {
                    last_ = entry;
                    first_ = entry;
                    entry->previous = 0;
                    entry->next = 0;
                } else if (type & TYPES_CALCULATED_FIRST) {
                    BWorldEntry* next = first_;
                    first_ = entry;
                    entry->next = next - entries + 1;
                    entry->previous = 0;
                    next->previous = entry - entries + 1;
                } else {
                    BWorldEntry* previous = last_;
                    last_ = entry;
                    entry->next = 0;
                    entry->previous = previous - entries + 1;
                    previous->next = entry - entries + 1;
                }

                object->OnEnterWorld();
                if (flags_ & FLAG_PAUSED) {
                    object->Pause();
                }
                return true;
            }
        }
    }
    return false;
}

void BWorld::Remove(std::tr1::shared_ptr<BWorldObj> object) {
    if (!object || object->world_ == NULL) {
        return;
    }

    BWorldEntry* entries = &entries_[0];
    BWorldEntry* entry = &entries_[object->id_ % entries_.size()];
    entry->object.reset();
    entry->flags = 0;

    BWorldEntry* next = reinterpret_cast<BWorldEntry*>(reinterpret_cast<u32>(entry->GetNext(entries)));
    BWorldEntry* previous = entry->GetPrevious(entries);
    if (entry->previous == 0) {
        if (entry->next == 0) {
            last_ = NULL;
            first_ = NULL;
        } else {
            first_ = next;
            next->previous = 0;
        }
    } else if (entry->next == 0) {
        last_ = previous;
        previous->next = 0;
    } else {
        previous->next = next - entries + 1;
        next->previous = previous - entries + 1;
    }

    if (std::tr1::shared_ptr<BWorldCamera> camera = DynamicCast<BWorldCamera>(object)) {
        RemoveCamera(camera);
    }
    bool isGround = object.get() == ground_.lock().get();
    if (isGround) {
        ground_.reset();
    }

    object->world_ = NULL;
    object->OnLeaveWorld(this);
    if (flags_ & FLAG_CALC_RUNS) {
        removedObjects_.insert(object);
    }
}

BWorldObj* BWorld::GetObject(u32 id) {
    if (id == 0) {
        return NULL;
    }
    return entries_[id % entries_.size()].object.get();
}

std::vector<BWorldObj*> BWorld::GetObjects(u32 type) {
    std::vector<BWorldObj*> objects;
    objects.reserve(entries_.size());
    u32 skippedTypes = GetSkippedTypes(type);
    for (BWorldEntry* entry = first_; entry != NULL; entry = GetNext(entry)) {
        u32 entryType = entry->GetType();
        if (!(entryType & type)) {
            if (entryType & skippedTypes) {
                continue;
            }
            break;
        }
        objects.push_back(entry->object.get());
    }
    return objects;
}

int BWorld::CountObjects(u32 type) {
    int count = 0;
    u32 skippedTypes = -1;
    if ((type & ~TYPES_CALCULATED_FIRST) == 0) {
        skippedTypes = TYPES_CALCULATED_FIRST;
    }
    for (BWorldEntry* entry = first_; entry != NULL; entry = GetNext(entry)) {
        u32 entryType = entry->GetType();
        if (!(entryType & type)) {
            if (entryType & skippedTypes) {
                continue;
            }
            break;
        }
        count++;
    }
    return count;
}

BWorldObj* BWorld::FindNearestObject(u32 type, BWorldObj* object) {
    BWorldObj* nearest = NULL;
    float nearestDistance = 0.0f; // Squared
    u32 skippedTypes = -1;
    if ((type & ~TYPES_CALCULATED_FIRST) == 0) {
        skippedTypes = TYPES_CALCULATED_FIRST;
    }
    for (BWorldEntry* entry = first_; entry != NULL; entry = GetNext(entry)) {
        u32 entryType = entry->GetType();
        if (!(entryType & type)) {
            if (entryType & skippedTypes) {
                continue;
            }
            break;
        }
        BWorldObj* other = entry->object.get();
        if (other != object && other->IsVisible()) {
            VEC3 difference = other->position_ - object->position_;
            float distance = difference.LenSq();
            if (nearest == NULL || distance < nearestDistance) {
                nearest = other;
                nearestDistance = distance;
            }
        }
    }
    return nearest;
}

namespace {

// A circle on the ground
struct Circle {
    VEC3 center;
    float radius;
};

// A line on the ground, as a plane without height
struct Line {
    float GetOffset() const { return -d; }

    // 0 when the line crosses the circle, and negative behind the line
    float GetDistance(const Circle& circle) const {
        float distance = circle.center.z * normal.z;
        distance = distance + circle.center.x * normal.x;
        distance = distance - GetOffset();
        if (circle.radius <= distance) {
            return distance - circle.radius;
        }
        if (distance <= -circle.radius) {
            return distance + circle.radius;
        }
        return 0.0f;
    }

    VEC3 normal;
    float d;
};

} // namespace

std::list<BWorldObj*> BWorld::FindObjectsInArc(u32 type, const VEC3& center, float innerRadius, float outerRadius,
                                               float startAngle, float endAngle) {
    std::list<BWorldObj*> objects;
    VEC3 origin(center.x, 0.0f, center.z);
    float sin;
    float cos;

    Line start;
    nw4r::math::SinCosDeg(&sin, &cos, startAngle + 90.0f);
    start.normal.x = sin;
    start.normal.z = cos;
    start.normal.y = 0.0f;
    start.d = -start.normal.Dot(origin);

    Line end;
    nw4r::math::SinCosDeg(&sin, &cos, endAngle - 90.0f);
    end.normal.x = sin;
    end.normal.z = cos;
    end.normal.y = 0.0f;
    end.d = -end.normal.Dot(origin);

    float range = WrapAngle(endAngle - startAngle);
    bool isNarrow = range <= 180.0f;
    Line middle;
    if (isNarrow) {
        float half = range;
        half *= 0.5f;
        nw4r::math::SinCosDeg(&sin, &cos, startAngle + half);
        middle.normal.x = sin;
        middle.normal.z = cos;
        middle.normal.y = 0.0f;
        middle.d = -middle.normal.Dot(origin);
    }

    u32 skippedTypes = -1;
    if ((type & ~TYPES_CALCULATED_FIRST) == 0) {
        skippedTypes = TYPES_CALCULATED_FIRST;
    }
    for (BWorldEntry* entry = first_; entry != NULL; entry = GetNext(entry)) {
        u32 entryType = entry->GetType();
        if (!(entryType & type)) {
            if (entryType & skippedTypes) {
                continue;
            }
            break;
        }

        BWorldObj* const& object = entry->object.get();
        VEC3 position = object->position_;
        VEC3 difference = position - origin;
        float distance = difference.z * difference.z + difference.x * difference.x;
        float radius = object->GetSize().z;
        float outer = outerRadius + radius;
        outer *= outer;
        if (outer < distance) {
            continue;
        }
        float inner = innerRadius - radius;
        if (0.0f < inner) {
            inner *= inner;
            if (distance < inner) {
                continue;
            }
        }

        Circle circle;
        circle.center.z = position.z;
        circle.center.x = position.x;
        circle.center.y = 0.0f;
        circle.radius = object->GetSize().z;
        if (isNarrow) {
            if (!(0.0f <= start.GetDistance(circle)) || !(0.0f <= end.GetDistance(circle)) ||
                !(0.0f <= middle.GetDistance(circle))) {
                continue;
            }
        } else if (start.GetDistance(circle) < 0.0f && end.GetDistance(circle) < 0.0f) {
            continue;
        }
        objects.insert(objects.end(), object);
    }
    return objects;
}

std::list<BWorldObj*> BWorld::FindObjectsInRing(u32 type, const VEC3& center, float innerRadius, float outerRadius) {
    std::list<BWorldObj*> objects;
    VEC3 origin(center.x, 0.0f, center.z);
    u32 skippedTypes = GetSkippedTypes(type);
    for (BWorldEntry* entry = first_; entry != NULL; entry = GetNext(entry)) {
        u32 entryType = entry->GetType();
        if (!(entryType & type)) {
            if (entryType & skippedTypes) {
                continue;
            }
            break;
        }

        BWorldObj* const& object = entry->object.get();
        VEC3 position = object->position_;
        VEC3 difference = position - origin;
        float distance = difference.z * difference.z + difference.x * difference.x;
        float radius = object->GetSize().z;
        float outer = outerRadius + radius;
        outer *= outer;
        if (outer < distance) {
            continue;
        }
        float inner = innerRadius - radius;
        if (0.0f < inner) {
            inner *= inner;
            if (distance < inner) {
                continue;
            }
        }
        objects.insert(objects.end(), object);
    }
    return objects;
}

// To a rectangle with its center in the origin and without rotation
static inline void GetRectMtx(MTX34* mtx, const VEC3& translation, float angle) {
    MTX34 translate(1.0f, 0.0f, 0.0f, translation.x, 0.0f, 1.0f, 0.0f, translation.y, 0.0f, 0.0f, 1.0f, translation.z);
    float sin;
    float cos;
    nw4r::math::SinCosDeg(&sin, &cos, -angle);
    MTX34 rotate(cos, 0.0f, sin, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, -sin, 0.0f, cos, 0.0f);
    PSMTXConcat(rotate, translate, *mtx);
}

std::list<BWorldObj*> BWorld::FindObjectsInRect(u32 type, const VEC3& center, float angle, float back, float front,
                                                float left, float right) {
    std::list<BWorldObj*> objects;
    VEC3 origin(center.x, 0.0f, center.z);
    MTX34 mtx;
    GetRectMtx(&mtx, -origin, angle);
    u32 skippedTypes = GetSkippedTypes(type);
    for (BWorldEntry* entry = first_; entry != NULL; entry = GetNext(entry)) {
        u32 entryType = entry->GetType();
        if (!(entryType & type)) {
            if (entryType & skippedTypes) {
                continue;
            }
            break;
        }

        BWorldObj* const& object = entry->object.get();
        VEC3 position;
        PSMTXMultVec(mtx, entry->object->position_, position);
        float radius = object->GetSize().z;
        float maxZ = front + radius;
        float minZ = back - radius;
        float maxX = right + radius;
        float minX = left - radius;
        if (minZ <= position.z && position.z <= maxZ && minX <= position.x && position.x <= maxX) {
            objects.insert(objects.end(), object);
        }
    }
    return objects;
}

CEffect* BWorld::GetEffect(u32 id) {
    if (!effectData_ || id == 0) {
        return NULL;
    }
    return effectData_->effects[id % effectData_->effects.size()].get();
}

u32 BWorld::GetEffectGroup() const {
    if (!HasEffects()) {
        return NO_EFFECT_GROUP;
    }
    if (((flags_ & FLAG_PAUSED) || (flags_ & FLAG_SCREEN_IS_OPEN)) && effectData_->pausedGroup != NO_EFFECT_GROUP) {
        return effectData_->pausedGroup;
    }
    return effectData_->group;
}

u32 BWorld::GetCaptureEffectGroup() const {
    if (!HasEffects()) {
        return NO_EFFECT_GROUP;
    }
    if (((flags_ & FLAG_PAUSED) || (flags_ & FLAG_SCREEN_IS_OPEN)) && effectData_->pausedGroup != NO_EFFECT_GROUP) {
        return effectData_->pausedGroup;
    }
    if (effectData_->captureGroup != NO_EFFECT_GROUP) {
        return effectData_->captureGroup;
    }
    return effectData_->group;
}

CEffect* BWorld::AddEffect(const EffectParam& param, const VEC3& position, float angle) {
    if (!HasEffects()) {
        return NULL;
    }
    std::tr1::shared_ptr<CEffect> effect(new CEffect);
    effect->Create(this, param, position, angle);
    return AddEffect(effect);
}

CEffect* BWorld::AddEffect(const EffectParam& param, BWorldObj* object) {
    if (!HasEffects()) {
        return NULL;
    }
    std::tr1::shared_ptr<CEffect> effect(new CEffect);
    effect->Create(this, param, object);
    return AddEffect(effect);
}

CEffect* BWorld::AddEffect(const EffectParam& param, BWorldObj* object, float angle) {
    if (!HasEffects()) {
        return NULL;
    }
    std::tr1::shared_ptr<CEffect> effect(new CEffect);
    effect->Create(this, param, object, angle);
    return AddEffect(effect);
}

CEffect* BWorld::AddEffectWithObjectAngle(const EffectParam& param, BWorldObj* object, float angle) {
    if (!HasEffects()) {
        return NULL;
    }
    std::tr1::shared_ptr<CEffect> effect(new CEffect);
    effect->CreateWithObjectAngle(this, param, object, angle);
    return AddEffect(effect);
}

CEffect* BWorld::AddEffect(const EffectParam& param, BWorldObj* object, BWorldObj* target) {
    if (!HasEffects()) {
        return NULL;
    }
    std::tr1::shared_ptr<CEffect> effect(new CEffect);
    effect->Create(this, param, object, target);
    return AddEffect(effect);
}

void BWorld::FinishEffects(BOOL now) {
    if (!HasEffects()) {
        return;
    }
    for (std::vector<std::tr1::shared_ptr<CEffect> >::iterator effect = effectData_->effects.begin();
         effect != effectData_->effects.end(); ++effect) {
        if (*effect) {
            (*effect)->Finish(now);
            effect->reset();
        }
    }

    if (now == TRUE) {
        nw4r::ef::EffectSystem* system = nw4r::ef::EffectSystem::GetInstance();
        if (effectData_->captureGroup != NO_EFFECT_GROUP) {
            system->RetireParticleAll(effectData_->captureGroup);
            system->RetireEmitterAll(effectData_->captureGroup);
            system->RetireEffectAll(effectData_->captureGroup);
        }
        if (effectData_->pausedGroup != NO_EFFECT_GROUP) {
            system->RetireParticleAll(effectData_->pausedGroup);
            system->RetireEmitterAll(effectData_->pausedGroup);
            system->RetireEffectAll(effectData_->pausedGroup);
        }
        system->RetireParticleAll(effectData_->group);
        system->RetireEmitterAll(effectData_->group);
        system->RetireEffectAll(effectData_->group);
    }
}

bool BWorld::FinishOldestEffect(bool now) {
    if (!HasEffects()) {
        return false;
    }
    std::map<u32, CEffect*> effects; // By ID
    for (std::vector<std::tr1::shared_ptr<CEffect> >::iterator effect = effectData_->effects.begin();
         effect != effectData_->effects.end(); ++effect) {
        if (*effect && !(*effect)->IsFinished() && !(*effect)->IsEndless()) {
            effects.insert(std::map<u32, CEffect*>::value_type((*effect)->GetID(), effect->get()));
        }
    }
    if (effects.empty()) {
        return false;
    }
    effects.begin()->second->Finish(now);
    return true;
}

CEffect* BWorld::AddEffect(std::tr1::shared_ptr<CEffect> effect) {
    if (effect && !effect->IsFinished()) {
        u32 capacity = effectData_->effects.size();
        for (u32 i = 1; i <= capacity; i++) {
            u32 id = effectData_->lastID + i;
            if (id & 0x80000000) {
                return NULL;
            }
            u32 index = id % capacity;
            if (!effectData_->effects[index] || effectData_->effects[index]->IsFinished()) {
                effectData_->lastID = id;
                effectData_->effects[index] = effect;
                effect->SetID(id);
                return effect.get();
            }
        }
    }
    return NULL;
}

void BWorld::Calc() {
    if (flags_ & FLAG_CALC_DISABLED) {
        return;
    }

    if ((flags_ & FLAG_WILL_PAUSE) && !(flags_ & FLAG_PAUSED)) {
        for (BWorldEntry* entry = first_; entry != NULL; entry = GetNext(entry)) {
            entry->object->Pause();
        }
    } else if ((flags_ & FLAG_WILL_RESUME) && (flags_ & FLAG_PAUSED)) {
        for (BWorldEntry* entry = first_; entry != NULL; entry = GetNext(entry)) {
            entry->object->Resume();
        }
    }

    frameCount_++;
    flags_ = (flags_ & ~(FLAG_WILL_PAUSE | FLAG_WILL_RESUME)) | FLAG_CALC_RUNS;
    u32 stoppedFlags = GetStoppedFlags();

    std::vector<BWorldEntry>::iterator entry = entries_.begin();
    u32 lastID = lastID_;
    for (; entry != entries_.end(); ++entry) {
        BWorldObj* object = entry->object.get();
        if (object != NULL && !(object->flags_ & stoppedFlags)) {
            object->Calc();
            entry->flags &= ~BWorldEntry::IS_NEW;
        }
    }
    // The objects that the others added
    while (lastID != lastID_) {
        lastID = lastID_;
        for (std::vector<BWorldEntry>::iterator entry = entries_.begin(); entry != entries_.end(); ++entry) {
            BWorldObj* object = entry->object.get();
            if (object != NULL && !(object->flags_ & stoppedFlags) && (entry->flags & BWorldEntry::IS_NEW)) {
                object->Calc();
                entry->flags &= ~BWorldEntry::IS_NEW;
            }
        }
    }

    flags_ &= ~FLAG_CALC_RUNS;
    removedObjects_.clear();

    if (flags_ & FLAG_MOVES_SOUND_LISTENER) {
        std::tr1::shared_ptr<BWorldCamera> camera = currentCamera_.lock();
        if (camera) {
            MTX34 mtx;
            camera->GetG3dCamera().GetCameraMtx(&mtx);
            GetSound3DListener().SetMatrix(mtx);
        }
    }
}

namespace {

// The number of frames of a world replaces the one of the game for some time
class FramesPerPictureScope {
public:
    FramesPerPictureScope() : previous_(gFramesPerPicture) {}
    ~FramesPerPictureScope() { gFramesPerPicture = previous_; }

private:
    int previous_;
};

inline void SetClearColor(GXColor color, GXPixelFmt pixelFormat) {
    Display::SetClearColor(color, 0xFFFFFF, pixelFormat);
}

inline GXColor GetClearColor() {
    GXColor color = {0, 0, 0, 0};
    return color;
}

inline void SetFlatColor(nw4r::ut::Color color) {
    GXSetNumTexGens(0);
    GXSetNumChans(1);
    GXSetNumTevStages(1);
    GXSetNumIndStages(0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_COLOR1A1, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanAmbColor(GX_COLOR0A0, color);
    GXSetChanMatColor(GX_COLOR0A0, color);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetBlendMode(GX_BM_NONE, GX_BL_ZERO, GX_BL_ZERO, GX_LO_COPY);
}

} // namespace

void BWorld::CalcMtx() {
    if (frameCount_ == 0) {
        return;
    }
    FramesPerPictureScope scope;
    gFramesPerPicture = frameCount_;
    u32 stoppedFlags = GetStoppedFlags();
    for (std::vector<BWorldEntry>::iterator entry = entries_.begin(); entry != entries_.end(); ++entry) {
        BWorldObj* object = entry->object.get();
        if (object != NULL && !(object->flags_ & stoppedFlags)) {
            object->CalcMtx();
        }
    }

    scene_->Clear();
    scene_->PushBack(modelGroup_.get());
    scene_->PushBack(outlineGroup_.get());
    nw4r::g3d::FrameCtrl::SetBaseUpdateRate(60.0f * gFramesPerPicture / 60.0f);
    if (AnmScn* animation = scene_->GetAnmScn()) {
        animation->UpdateFrame();
    }
    scene_->CalcWorld();
    scene_->CalcVtx();
    scene_->CalcMaterial();

    if (HasEffects()) {
        for (std::vector<std::tr1::shared_ptr<CEffect> >::iterator effect = effectData_->effects.begin();
             effect != effectData_->effects.end(); ++effect) {
            if (*effect) {
                (*effect)->CalcMtx();
                if ((*effect)->IsFinished()) {
                    effect->reset();
                }
            }
        }
    }
}

void BWorld::CalcView() {
    FramesPerPictureScope scope;
    gFramesPerPicture = frameCount_;
    frameCount_ = 0;
    for (BWorldEntry* entry = first_; entry != NULL; entry = GetNext(entry)) {
        entry->object->UpdateVisibility();
    }
}

namespace {

void DrawFrame(int width, int height);
void DrawTexture(int width, int height, const GXTexObj* texture);

} // namespace

void BWorld::Draw() {
    Display::ResetState();

    GXPixelFmt pixelFormat;
    switch (drawType_) {
    default:
        pixelFormat = GX_PF_RGB8_Z24;
        break;
    case DRAW_OUTLINE:
    case DRAW_OUTLINE_ALPHA:
    case DRAW_ALPHA:
        pixelFormat = GX_PF_RGBA6_Z24;
        break;
    }
    GXColor black = {0, 0, 0, 0};
    DrawShadow(black, pixelFormat);
    Display::SetPixelFormat(pixelFormat, GX_ZC_LINEAR);

    int cameraIndex = 0;
    BWorldCamera* currentCamera = currentCamera_.lock().get();
    if (currentCamera != NULL) {
        cameraIndex = currentCamera->GetIndex();
    }
    Camera camera = scene_->GetCamera(cameraIndex);
    scene_->SetCurrentCamera(cameraIndex);
    scene_->Clear();
    scene_->PushBack(modelGroup_.get());
    scene_->PushBack(outlineGroup_.get());
    scene_->CalcView();

    // First the models with an outline
    scene_->Clear();
    scene_->PushBack(outlineGroup_.get());
    scene_->GatherDrawScnObj();
    scene_->ZSort();
    GXSetColorUpdate(GX_TRUE);
    switch (drawType_) {
    default:
        GXSetAlphaUpdate(GX_FALSE);
        break;
    case DRAW_OUTLINE:
    case DRAW_OUTLINE_ALPHA:
    case DRAW_ALPHA:
        GXSetAlphaUpdate(GX_TRUE);
        break;
    }
    G3DState::Invalidate();
    scene_->DrawOpa();
    if (outlineData_) {
        outlineData_->texture.CopyFromEFB(GX_CTF_A8, false);
    }
    scene_->DrawXlu();

    scene_->Clear();
    scene_->PushBack(modelGroup_.get());
    scene_->GatherDrawScnObj();
    scene_->ZSort();
    GXSetColorUpdate(GX_TRUE);
    switch (drawType_) {
    default:
        GXSetAlphaUpdate(GX_FALSE);
        break;
    case DRAW_ALPHA:
        GXSetAlphaUpdate(GX_TRUE);
        break;
    }
    G3DState::Invalidate();
    scene_->DrawOpa();
    scene_->DrawXlu();

    if (outlineData_) {
        DrawOutline();
    }

    if (HasEffects()) {
        camera.GXSetViewport();
        camera.GXSetProjection();
        camera.GXSetScissor();
        camera.GXSetScissorBoxOffset();

        MTX34 cameraMtx;
        camera.GetCameraMtx(&cameraMtx);
        VEC3 cameraPosition;
        camera.GetPosition(&cameraPosition);
        nw4r::ef::EffectSystem* system = nw4r::ef::EffectSystem::GetInstance();
        system->SetProcessCamera(cameraPosition, cameraMtx, camera.ref().near, camera.ref().far);

        int frameCount = gFramesPerPicture * 60 / 60;
        if (!(flags_ & FLAG_STOPPED)) {
            for (int i = 0; i < frameCount; i++) {
                if (!(flags_ & FLAG_PAUSED) && !(flags_ & FLAG_SCREEN_IS_OPEN)) {
                    system->Calc(effectData_->group, 0);
                    if (effectData_->captureGroup != NO_EFFECT_GROUP) {
                        system->Calc(effectData_->captureGroup, 0);
                    }
                }
                if (effectData_->pausedGroup != NO_EFFECT_GROUP) {
                    system->Calc(effectData_->pausedGroup, 0);
                }
            }
        }

        GXLoadPosMtxImm(cameraMtx, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
        camera.GXSetProjection();
        nw4r::ef::DrawInfo info;
        MTX34 viewMtx;
        camera.GetCameraMtx(&viewMtx);
        info.SetViewMtx(viewMtx);

        const CameraData& data = camera.ref();
        switch (data.flags & (CameraData::FLAG_FRUSTUM | CameraData::FLAG_PERSPECTIVE | CameraData::FLAG_ORTHO)) {
        case CameraData::FLAG_FRUSTUM: {
            MTX34 projection;
            float near = data.near;
            float right = data.right;
            float left = data.left;
            float bottom = data.bottom;
            float top = data.top;
            C_MTXLightFrustum(projection, top, bottom, left, right, near, 0.5f, -0.5f, 0.5f, 0.5f);
            info.SetProjMtx(projection);
            break;
        }
        case CameraData::FLAG_PERSPECTIVE: {
            MTX34 projection;
            float aspect = data.aspect;
            float fovY = data.fovY;
            C_MTXLightPerspective(projection, fovY, aspect, 0.5f, -0.5f, 0.5f, 0.5f);
            info.SetProjMtx(projection);
            break;
        }
        }

        system->Draw(info, effectData_->group);
        if (effectData_->pausedGroup != NO_EFFECT_GROUP) {
            system->Draw(info, effectData_->pausedGroup);
        }
        if (effectData_->hasCapture) {
            effectData_->capture.CopyFromEFB(false);
        }
        if (effectData_->captureGroup != NO_EFFECT_GROUP) {
            system->Draw(info, effectData_->captureGroup);
        }
    }

    SetClearColor(GXColor(), GX_PF_RGBA6_Z24);
}

namespace {

// The border of the texture has no shadow, because it repeats outside
void DrawFrame(int width, int height) {
    CameraData data;
    Camera camera(&data);
    camera.Init();
    camera.SetOrtho(0.0f, height, 0.0f, width, 0.0f, -1.0f);
    camera.SetViewport(0.0f, 0.0f, width, height);
    camera.GXSetViewport();
    camera.GXSetProjection();
    camera.GXSetScissor();
    camera.GXSetScissorBoxOffset();

    SetFlatColor(nw4r::ut::Color(0));
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    Mtx identity;
    PSMTXIdentity(identity);
    GXLoadPosMtxImm(identity, GX_PNMTX0);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT7, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetLineWidth(6, GX_TO_ZERO);

    float bottom = height;
    float right = width;
    GXSetCurrentMtx(GX_PNMTX0);
    GXBegin(GX_LINESTRIP, GX_VTXFMT7, 5);
    GXPosition3f32(0.5f, 0.5f, 0.0f);
    GXPosition3f32(right, 0.5f, 0.0f);
    GXPosition3f32(right, bottom, 0.0f);
    GXPosition3f32(0.5f, bottom, 0.0f);
    GXPosition3f32(0.5f, 0.5f, 0.0f);
}

void DrawTexture(int width, int height, const GXTexObj* texture) {
    CameraData data;
    Camera camera(&data);
    camera.Init();
    camera.SetOrtho(0.0f, height, 0.0f, width, 0.0f, -1.0f);
    camera.SetViewport(0.0f, 0.0f, width, height);
    camera.GXSetViewport();
    camera.GXSetProjection();
    camera.GXSetScissor();
    camera.GXSetScissorBoxOffset();

    GXSetNumChans(1);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetNumTexGens(1);
    GXLoadTexObj(texture, GX_TEXMAP0);
    GXSetNumTevStages(1);
    GXSetNumIndStages(0);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetBlendMode(GX_BM_NONE, GX_BL_ZERO, GX_BL_ZERO, GX_LO_COPY);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    Mtx identity;
    PSMTXIdentity(identity);
    GXLoadPosMtxImm(identity, GX_PNMTX0);
    GXSetVtxAttrFmt(GX_VTXFMT7, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT7, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);

    float bottom = height;
    float right = width;
    GXSetCurrentMtx(GX_PNMTX0);
    GXBegin(GX_TRIANGLEFAN, GX_VTXFMT7, 4);
    GXPosition3f32(0.0f, 0.0f, 0.0f);
    GXTexCoord2f32(0.0f, 0.0f);
    GXPosition3f32(right, 0.0f, 0.0f);
    GXTexCoord2f32(1.0f, 0.0f);
    GXPosition3f32(right, bottom, 0.0f);
    GXTexCoord2f32(1.0f, 1.0f);
    GXPosition3f32(0.0f, bottom, 0.0f);
    GXTexCoord2f32(0.0f, 1.0f);
}

} // namespace

// Draws what the light sees, and smaller copies of it to make the shadow soft
bool BWorld::DrawShadow(nw4r::ut::Color clearColor, GXPixelFmt pixelFormat) {
    CShadowCamera* camera = shadowCamera_.lock().get();
    if (camera == NULL || !camera->IsVisible()) {
        return false;
    }

    Display::SetPixelFormat(GX_PF_RGBA6_Z24, GX_ZC_LINEAR);
    scene_->SetCurrentCamera(camera->GetIndex());
    GXSetColorUpdate(GX_FALSE);
    GXSetAlphaUpdate(GX_TRUE);
    scene_->Clear();
    scene_->PushBack(outlineGroup_.get());
    scene_->CalcView();
    scene_->GatherDrawScnObj();
    scene_->ZSort();
    if (camera->UsesAlpha()) {
        scene_->DrawXlu();
        scene_->DrawOpa();
    } else {
        scene_->ForceDrawMode(true, nw4r::g3d::RESMDL_DRAWMODE_IGNORE_MATERIAL);
        nw4r::ut::Color color(0, 0, 0, camera->GetAlpha());
        SetFlatColor(color);
        scene_->DrawXlu();
        scene_->DrawOpa();
        scene_->ForceDrawMode(false, nw4r::g3d::RESMDL_DRAWMODE_DEFAULT);
    }

    COffScreenTexture& firstTexture = camera->GetTexture(0);
    DrawFrame(firstTexture.GetWidth(), firstTexture.GetHeight());

    const GXRenderModeObj* mode = G3DState::GetRenderModeObj();
    GXSetCopyFilter(GX_FALSE, NULL, GX_FALSE, NULL);
    int textureCount = camera->GetTextureCount();
    if (textureCount == 1) {
        Display::SetClearColor(GXColor(clearColor), 0xFFFFFF, pixelFormat);
    } else {
        SetClearColor(GetClearColor(), GX_PF_RGBA6_Z24);
    }
    camera->GetTexture(0).CopyFromEFB(GX_CTF_A8, true);
    GXInvalidateTexAll();

    for (int i = 1; i < textureCount; i++) {
        COffScreenTexture& texture = camera->GetTexture(i);
        u16 width = texture.GetWidth();
        u16 height = texture.GetHeight();
        DrawTexture(width, height, &camera->GetTexture(i - 1).GetTexObj());
        if (i == textureCount - 1) {
            DrawFrame(width, height);
            Display::SetClearColor(GXColor(clearColor), 0xFFFFFF, pixelFormat);
        } else {
            SetClearColor(GetClearColor(), GX_PF_RGBA6_Z24);
        }
        texture.CopyFromEFB(GX_CTF_A8, true);
        GXInvalidateTexAll();
    }

    GXSetCopyFilter(mode->aa, mode->sample_pattern, GX_TRUE, mode->vfilter);
    return true;
}
