#include "game/toys/CPii.h"

#include "game/core/CFiber.h"
#include "game/core/MainLoop.h"
#include "game/core/Memory.h"
#include "game/script/CPpuEngine.h"
#include "game/toys/ToyMotions.h"
#include "game/ui/CHPBar.h"
#include "game/ui/CMiniMapMarker.h"
#include "game/world/BWorld.h"

using nw4r::g3d::AnmObjTexSrtRes;
using nw4r::g3d::G3dObj;
using nw4r::g3d::ResAnmTexSrt;
using nw4r::g3d::ResFile;
using nw4r::g3d::ResMat;
using nw4r::g3d::ResMdl;
using nw4r::g3d::ResNode;
using nw4r::g3d::ResPltt;
using nw4r::g3d::ResTex;
using nw4r::g3d::ResTexObj;
using nw4r::g3d::ResTexPlttInfo;
using nw4r::g3d::ResTexSrt;
using nw4r::g3d::ResTlutObj;
using nw4r::g3d::ScnMdl;
using nw4r::g3d::ScnMdlSimple;
using nw4r::g3d::ScnObj;
using nw4r::math::MTX34;
using nw4r::math::VEC3;

namespace {

enum {
    SPECIES_FOUR_ARMS = 68,
    SPECIES_SPOTS = 327,
    SPECIES_ALL_TYPES = 493, // Its form is its type
};

// By PiiSpeciesData::GetSize
const float sSizeScales[5] = {1.0f, 1.0f, 0.9f, 0.85f, 0.85f};

} // namespace

static std::tr1::shared_ptr<CFileData> LoadMotionData(const char* path, u32 flags);
static std::tr1::shared_ptr<CFileData> CreateMotionData(const char* path, u32 flags);

CPii::CPii(std::tr1::shared_ptr<CPiiPersonalData> data, u32 type)
    : BModelObj(type | TYPE), toyFlags_(0), data_(data), watchedNode_(NO_NODE) {}

CPii::~CPii() {}

void CPii::Load(bool background) {
    LoadModel(background);
}

bool CPii::LoadScript(const char* name, int mode, const std::tr1::shared_ptr<CPpuEnv>& environment) {
    engine_.reset(new CPpuEngine);
    return engine_->Load(this, name, mode, environment);
}

void CPii::LoadModel(bool background) {
    const PiiSpeciesData* speciesData = data_->GetSpeciesData();
    int species = speciesData->GetSpecies();
    bool hasRareColor = data_->HasRareColor();
    bool hasTypeColor = false;
    if (static_cast<u16>(species) == SPECIES_ALL_TYPES && static_cast<u8>(data_->GetSpeciesData()->GetForm())) {
        hasTypeColor = true;
    }

    std::tr1::shared_ptr<CModel> model(new CModel);
    std::string path("5:/pii_1-151_387-492.arc/");
    path += data_->GetSpeciesData()->GetModelName(data_->GetSex());
    path += ".brres";

    const char* paths[4] = {NULL, "5:/pii_1-151_387-492.arc/anim.brres",
                            "5:/pii_1-151_387-492.arc/textures_1-151_387-492.brres", NULL};
    paths[0] = path.c_str();
    enum {
        COLOR_OPTIONS = ScnMdl::BUFFER_RESTEXOBJ | ScnMdl::BUFFER_RESTLUTOBJ,
        OPTIONS = ScnMdl::BUFFER_RESTEXSRT | ScnMdl::BUFFER_RESMATPIX | ScnMdl::BUFFER_RESMATINDMTXSCALE,
    };
    CModel::LoadParams params = {
        paths, false, OPTIONS | ((hasRareColor || hasTypeColor) ? COLOR_OPTIONS : 0), 2, NULL,
    };
    if (!model->Load(params, background)) {
        CFiber::TerminateCurrent(1);
        return;
    }

    MoveSpots(model);
    if (hasRareColor) {
        ReplaceTextures(model->GetData(), "_C");
    }
    if (hasTypeColor) {
        static const char* sTypeSuffixes[18] = {
            NULL,     "_BATTLE", "_HIKOU", "_POISON", "_JIMEN", "_IWA",      "_MUSHI", "_GHOST", "_METAL",
            NULL,     "_FIRE",   "_WATER", "_KUSA",   "_ELECTRIC", "_SP",    "_KOORI", "_DRAGON", "_AKU",
        };
        const char* suffix = sTypeSuffixes[static_cast<u8>(data_->GetSpeciesData()->GetForm())];
        if (suffix) {
            ReplaceTextures(model->GetData(), suffix);
        }
    }

    if (!model->SetAimNode("HEAD")) {
        model->SetAimNode("BODY");
    }
    model->StopAim();
    if (static_cast<u16>(species) == SPECIES_FOUR_ARMS) {
        NodeAim::Parameters parameters = model->GetAim().GetParameters();
        parameters.yawMax = 0.6981317f;
        parameters.yawMin = -parameters.yawMax;
        model->GetAim().SetParameters(parameters);
    }
    model->GetSceneObject()->SetScnObjOption(ScnObj::OPTION_IGNORE_TRANSLATION, 1);
    model->SetMotionCallback(
        std::tr1::bind(&CPii::OnMotion, this, std::tr1::placeholders::_1, std::tr1::placeholders::_2));

    u32 modelFlags = 2;
    if (data_->IsBoss() && data_->GetSpeciesData()->IsScaledAsBoss()) {
        modelFlags |= 4;
    }
    ChangeModel(model, modelFlags);

    const char* shadowPath = GetShadowModelPath();
    if (shadowPath) {
        if (!shadowPath) {
            shadowPath = "5:/misc.arc/shadow.brres";
        }
        shadowModel_.Load(shadowPath, NULL, NULL, background);
        toyFlags_ |= FLAG_SHADOW_MOVED;
        toyFlags_ &= ~FLAG_SHADOW_HIDDEN;
        shadowModel_.GetModel()->SetPriorityDrawXlu(100);
        if (world_ && shadowModel_.IsLoaded()) {
            world_->GetModelGroup()->PushBack(shadowModel_.GetModel());
        }
    }

    float sizeScale = sSizeScales[data_->GetSpeciesData()->GetSize()];
    float scale = sizeScale * data_->GetSpeciesData()->GetModelScale();
    SetScale(VEC3(scale, scale, scale));
    gIgnoreLateFrame = true;
}

void CPii::MoveSpots(std::tr1::shared_ptr<CModel> model) {
    u16 species = data_->GetSpeciesData()->GetSpecies();
    if (species == SPECIES_SPOTS) {
        u32 seed = data_->GetSeed();
        ScnMdlSimple* object = model->GetSceneObject();
        ScnMdl* scnMdl = object ? G3dObj::DynamicCast<ScnMdl>(object) : NULL;
        ResMat material = scnMdl->GetResMdl().GetResMat("FACE");
        if (material.IsValid()) {
            ScnMdl::CopiedMatAccess access(scnMdl, material.GetID());
            if (access.IsValid()) {
                ResTexSrt srt = access.GetResTexSrt(false);
                srt.ref().flags &= 0xFFFF0000;
                const s8 centers[4][2] = {{-78, -78}, {77, -78}, {-35, 29}, {30, 29}};
                for (int i = 0; i < 4; i++) {
                    float s = 0.01953125f * centers[i][0];
                    float t = -0.015625f * centers[i][1];
                    int spot = seed >> (i * 8);
                    s += 0.08928572f * ((spot & 0xF) - 8);
                    t += -0.08928572f * (((spot >> 4) & 0xF) - 8);
                    srt.ref().transforms[i].translationS = s;
                    srt.ref().transforms[i].translationT = t;
                    srt.ref().transforms[i].rotation = 0.0f;
                    srt.ref().transforms[i].scaleS = 1.0f;
                    srt.ref().transforms[i].scaleT = 1.0f;
                    srt.ref().flags |= 7 << (4 * i);
                }
            }
        }
    }
}

void CPii::ReplaceTextures(ScnMdlSimpleData& model, const char* suffix) {
    if (!model.IsLoaded()) {
        return;
    }
    ScnMdl* scnMdl = G3dObj::DynamicCast<ScnMdl>(model.GetModel());
    if (scnMdl == NULL) {
        return;
    }

    ResMdl resMdl = scnMdl->GetResMdl();
    u32 materialCount = resMdl.GetResMatNumEntries();
    for (u32 i = 0; i < materialCount; i++) {
        ResMat material = resMdl.GetResMat(i);
        u32 textureCount = material.GetNumResTexPlttInfo();
        ScnMdl::CopiedMatAccess access(scnMdl, i);
        ResTexObj textures = access.GetResTexObj(false);
        ResTlutObj palettes = access.GetResTlutObj(false);
        for (u32 j = 0; j < textureCount; j++) {
            const ResTexPlttInfo info = material.GetResTexPlttInfo(j);
            std::string name(info.GetTexResName().GetName());
            name += suffix;

            ResFile file;
            ResTex texture;
            for (u32 k = 0; k < model.GetFiles().size(); k++) {
                file = ResFile(model.GetFiles()[k]->GetData());
                texture = file.GetResTex(name.c_str(), name.size());
                if (texture.IsValid()) {
                    goto found;
                }
            }
            continue;

        found:
            if (info.HasPalette() != texture.HasPalette()) {
                continue;
            }
            ResPltt palette;
            if (info.HasPalette()) {
                std::string paletteName(info.GetPlttResName().GetName());
                paletteName += suffix;
                palette = file.GetResPltt(paletteName.c_str(), paletteName.size());
                if (!palette.IsValid()) {
                    continue;
                }
            }

            GXTexObj* object = textures.GetTexObj(info.ref().map);
            void* image;
            u16 width;
            u16 height;
            float minLod;
            float maxLod;
            GXBool mipmap;
            if (info.HasPalette()) {
                GXCITexFmt format;
                texture.GetTexObjCIParam(&image, &width, &height, &format, &minLod, &maxLod, &mipmap);
                GXInitTexObjCI(object, image, width, height, format, info.ref().wrapS, info.ref().wrapT, mipmap,
                               info.ref().tlut);
            } else {
                GXTexFmt format;
                texture.GetTexObjParam(&image, &width, &height, &format, &minLod, &maxLod, &mipmap);
                GXInitTexObj(object, image, width, height, format, info.ref().wrapS, info.ref().wrapT, mipmap);
            }
            GXInitTexObjLOD(object, info.ref().minFilter, info.ref().magFilter, minLod, maxLod, info.ref().lodBias,
                            info.ref().clampsBias, info.ref().hasEdgeLod, info.ref().anisotropy);
            textures.Validate(info.ref().map);

            if (info.HasPalette()) {
                GXTlutObj* tlut = palettes.GetTlut(static_cast<GXTlut>(info.ref().map));
                GXInitTlutObj(tlut, palette.GetPlttData(), palette.GetFmt(), palette.GetNumEntries());
                palettes.Validate(static_cast<GXTlut>(info.ref().map));
            }
        }
    }
}

const char* CPii::GetShadowModelPath() const {
    return NULL;
}

bool CPii::IsVisible() const {
    return BWorldObj::IsVisible();
}

void CPii::SetPosition(const VEC3& position) {
    BModelObj::SetPosition(position);
    toyFlags_ |= FLAG_SHADOW_MOVED;
}

void CPii::Move(const VEC3& position, const VEC3& velocity) {
    BModelObj::Move(position, velocity);
    toyFlags_ |= FLAG_SHADOW_MOVED;
}

void CPii::SetBaseMtx(const MTX34& mtx) {
    BModelObj::SetBaseMtx(mtx);
    toyFlags_ |= FLAG_SHADOW_MOVED;
}

void CPii::UpdateShadowMtx() {
    if ((toyFlags_ & FLAG_SHADOW_MOVED) && shadowModel_.IsLoaded() && GetModel()) {
        toyFlags_ &= ~FLAG_SHADOW_MOVED;
        MTX34 mtx(1.0f, 0.0f, 0.0f, BWorldObj::position_.x, 0.0f, 1.0f, 0.0f, 0.01f, 0.0f, 0.0f, 1.0f,
                  BWorldObj::position_.z);
        shadowModel_.GetModel()->SetMtx(ScnObj::MTX_LOCAL, mtx);
    }
}

void CPii::SetHPBar(std::tr1::shared_ptr<CHPBar> hpBar) {
    hpBar_ = hpBar;
    AddStat(hpBar_);
}

void CPii::SetMapMarker(std::tr1::shared_ptr<CMiniMapMarker> marker) {
    mapMarker_ = marker;
    SetMapMarkerEnabled(true);
}

bool CPii::SetTextureAnimation(const char* name) {
    if (name == NULL) {
        textureAnimation_.reset();
        return false;
    }

    CModel* model = GetModel().get();
    ScnMdlSimpleData::FileVector::iterator file = model->GetData().GetFiles().begin();
    ResAnmTexSrt animation;
    for (; file != model->GetData().GetFiles().end(); ++file) {
        animation = ResFile((*file)->GetData()).GetResAnmTexSrt(name);
        if (animation.IsValid()) {
            goto found;
        }
    }
    return false;

found:
    ResMdl resMdl = GetModel()->GetSceneObject()->GetResMdl();
    textureAnimation_.reset(AnmObjTexSrtRes::Construct(GetGameAllocator(), NULL, animation, resMdl, false),
                            DestroyG3dObj);
    textureFrame_ = 0.0f;
    textureSpeed_ = 1.0f;
    textureAnimation_->SetFrame(textureFrame_);
    if (textureAnimation_->Bind(resMdl)) {
        if (GetModel()->GetSceneObject()->SetAnmObj(textureAnimation_.get(), ScnMdlSimple::ANMOBJTYPE_NOT_SPECIFIED)) {
            return true;
        }
    }
    textureAnimation_.reset();
    return false;
}

bool CPii::OnMotion(CModel*, const CModel::MotionPtr& motion) {
    if (motion->IsPlaying() && motion->GetUserData() &&
        static_cast<const ToyMotion*>(motion->GetUserData())->hasTexture) {
        SetTextureAnimation(static_cast<const ToyMotion*>(motion->GetUserData())->name);
        textureFrame_ = motion->GetCurrentFrame();
        textureSpeed_ = motion->GetSpeed();
        return true;
    }
    return false;
}

inline const ToyMotion& CPii::GetToyMotion(int index) {
    if (index >= TOY_MOTION_SET_COUNT) {
        return gSharedToyMotions[index];
    }
    return gToyMotionSets[data_->GetSpeciesData()->GetBoneType()].motions[index];
}

inline void CPii::LoadMotionFile(const ToyMotion& info) {
    if (info.path) {
        std::tr1::shared_ptr<CFileData> file = LoadMotionData(info.path, 0);
        if (file && file->IsLoaded()) {
            GetModel()->AddResourceFile(file);
        }
    }
}

int CPii::GetToyMotionLength(int motion) {
    const ToyMotion& info = GetToyMotion(motion);
    LoadMotionFile(info);
    return GetModel()->GetMotionLength(info.name);
}

CModel::MotionPtr CPii::SetupToyMotion(const CModel::MotionPtr& motion, const ToyMotion& info) {
    if (motion) {
        motion->SetUserData(&info);
        motion->SetFlags(CModel::CMotionProgram::FLAG_AIMS, info.loopsTexture);
        if (info.hasTexture) {
            SetMotionNotify(motion, true, GetModel().get());
        }
    }
    return motion;
}

static std::tr1::shared_ptr<CFileData> LoadMotionData(const char* path, u32 flags) {
    return CreateMotionData(path, flags | 0x2000);
}

static std::tr1::shared_ptr<CFileData> CreateMotionData(const char* path, u32 flags) {
    return CreateFileData(path, flags, false);
}

CModel::MotionPtr CPii::PlayToyMotion(int motion, float frame, float speed) {
    const ToyMotion& info = GetToyMotion(motion);
    LoadMotionFile(info);
    if (motion == TOY_MOTION_WAIT) {
        speed *= data_->GetSpeciesData()->GetMotionRate();
    }
    return SetupToyMotion(GetModel()->Play(info.name, frame, speed), info);
}

CModel::MotionPtr CPii::PlayNextToyMotion(int motion, float frame, float speed) {
    const ToyMotion& end = GetToyMotion(TOY_MOTION_WALK_END);
    LoadMotionFile(end);
    do {
        if (end.name == NULL) {
            break;
        }
        CModel::MotionPtr current = GetModel()->GetCurrentMotion();
        if (!current) {
            break;
        }
        if (!current->IsPlaying()) {
            break;
        }
        const ToyMotion* currentInfo = static_cast<const ToyMotion*>(current->GetUserData());
        if (currentInfo == NULL || currentInfo->id != TOY_MOTION_WALK) {
            break;
        }
        float currentFrame = current->GetCurrentFrame();
        if (GetModel()->GetMotionLength(end.name) <= currentFrame) {
            break;
        }
        SetupToyMotion(GetModel()->Play(end.name, currentFrame, current->GetSpeed()), end);
    } while (false);

    const ToyMotion& info = GetToyMotion(motion);
    LoadMotionFile(info);
    if (motion == TOY_MOTION_WAIT) {
        speed *= data_->GetSpeciesData()->GetMotionRate();
    }
    return SetupToyMotion(GetModel()->PlayNext(info.name, frame, speed), info);
}

CModel::MotionPtr CPii::EnqueueToyMotion(int motion, float frame, float speed) {
    const ToyMotion& info = GetToyMotion(motion);
    LoadMotionFile(info);
    if (motion == TOY_MOTION_WAIT) {
        speed *= data_->GetSpeciesData()->GetMotionRate();
    }
    return SetupToyMotion(GetModel()->Enqueue(info.name, frame, speed), info);
}

CModel::MotionPtr CPii::PlayToyMotionFor(int motion, float frame, float length) {
    const ToyMotion& info = GetToyMotion(motion);
    LoadMotionFile(info);
    float speed = GetMotionSpeed(info.name, frame, length);
    return SetupToyMotion(GetModel()->Play(info.name, frame, speed), info);
}

CModel::MotionPtr CPii::PlayNextToyMotionFor(int motion, float frame, float length) {
    const ToyMotion& info = GetToyMotion(motion);
    LoadMotionFile(info);
    float speed = GetMotionSpeed(info.name, frame, length);
    return SetupToyMotion(GetModel()->PlayNext(info.name, frame, speed), info);
}

CModel::MotionPtr CPii::EnqueueToyMotionFor(int motion, float frame, float length) {
    const ToyMotion& info = GetToyMotion(motion);
    LoadMotionFile(info);
    float speed = GetMotionSpeed(info.name, frame, length);
    return SetupToyMotion(GetModel()->Enqueue(info.name, frame, speed), info);
}

bool CPii::IsPlayingToyMotion(int motion) {
    CModel::MotionPtr current = GetModel()->GetCurrentMotion();
    if (current && current->IsPlaying()) {
        const ToyMotion* info = static_cast<const ToyMotion*>(current->GetUserData());
        if (info && info->id == motion) {
            return true;
        }
    }
    return false;
}

void CPii::LookForward() {
    watched_.reset();
    GetModel()->StopAim();
}

void CPii::LookAt(const VEC3& target) {
    watched_.reset();
    GetModel()->SetAimTarget(target, false);
}

void CPii::LookAt(BWorldObj* target) {
    if (target) {
        watched_ = target->shared_from_this();
        watchedNode_ = NO_NODE;
    } else {
        LookForward();
    }
}

void CPii::LookAt(BModelObj* target, const char* nodeName) {
    if (target) {
        watched_ = target->shared_from_this();
        watchedNode_ = NO_NODE;
        if (target->GetModel()) {
            ResMdl model = target->GetModel()->GetSceneObject()->GetResMdl();
            if (model.IsValid()) {
                ResNode node = model.GetResNode(nodeName);
                if (node.IsValid()) {
                    watchedNode_ = node.GetID();
                }
            }
        }
    } else {
        LookForward();
    }
}

VEC3 CPii::GetPosition() {
    VEC3 size = GetSize();
    return VEC3(BWorldObj::position_.x, BWorldObj::position_.y + 1.3333334f * size.y, BWorldObj::position_.z);
}

void CPii::Calc() {
    BModelObj::Calc();
    if (engine_) {
        engine_->Calc();
    }

    std::tr1::shared_ptr<BWorldObj> watched = LockInWorld(watched_);
    if (watched) {
        VEC3 position = watched->GetPosition();
        if (watchedNode_ != NO_NODE) {
            std::tr1::shared_ptr<BModelObj> object = DynamicCast<BModelObj>(watched);
            if (object) {
                MTX34 mtx;
                object->GetModel()->GetSceneObject()->GetScnMtxPos(&mtx, ScnObj::MTX_WORLD, watchedNode_);
                position = VEC3(mtx.m[0][3], mtx.m[1][3], mtx.m[2][3]);
            }
        }
        GetModel()->SetAimTarget(position, false);
    } else {
        watched_.reset();
    }
}

void CPii::CalcMtx() {
    BModelObj::CalcMtx();
    if (textureAnimation_) {
        textureFrame_ += textureSpeed_ * gFramesPerPicture;
    }

    bool isVisible = IsVisible();
    if (shadowModel_.IsLoaded()) {
        ScnMdlSimple* shadow = shadowModel_.GetModel();
        if (isVisible) {
            if (toyFlags_ & FLAG_SHADOW_HIDDEN) {
                toyFlags_ &= ~FLAG_SHADOW_HIDDEN;
                SetScnObjEnabled(shadow, true);
            }
        } else if (!(toyFlags_ & FLAG_SHADOW_HIDDEN)) {
            toyFlags_ |= FLAG_SHADOW_HIDDEN;
            SetScnObjEnabled(shadow, false);
        }
    }
    if (isVisible) {
        UpdateShadowMtx();
    }
}

void CPii::UpdateVisibility() {
    if (textureAnimation_) {
        textureAnimation_->SetFrame(textureFrame_);
    }
}

void CPii::OnEnterWorld() {
    BModelObj::OnEnterWorld();
    if (world_ && shadowModel_.IsLoaded()) {
        world_->GetModelGroup()->PushBack(shadowModel_.GetModel());
    }
}

void CPii::OnLeaveWorld(BWorld* world) {
    if (shadowModel_.IsLoaded()) {
        world->GetModelGroup()->Remove(shadowModel_.GetModel());
    }
    BModelObj::OnLeaveWorld(world);
    if (engine_) {
        engine_->Reset();
    }
}
