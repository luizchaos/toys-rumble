#ifndef GAME_TOYS_CPII_H
#define GAME_TOYS_CPII_H

#include "game/graphics/ScnMdlSimpleData.h"
#include "game/toys/CPiiPersonalData.h"
#include "game/world/BModelObj.h"

class CHPBar;
class CPpuEnv;
struct ToyMotion;

namespace nw4r {
namespace g3d {
class AnmObjTexSrtRes;
} // namespace g3d
} // namespace nw4r

// A toy in a world
class CPii : public BModelObj {
public:
    enum { TYPE = TYPE_TOY };

    CPii(std::tr1::shared_ptr<CPiiPersonalData> data, u32 type);
    virtual ~CPii();
    virtual void Calc();
    virtual void CalcMtx();
    virtual void SetPosition(const nw4r::math::VEC3& position);
    virtual nw4r::math::VEC3 GetPosition();
    virtual CPpuEngine* GetEngine() const { return engine_.get(); }
    virtual void SetMapMarkerEnabled(bool isEnabled) {
        if (isEnabled) {
            toyFlags_ |= FLAG_MAP_MARKER;
        } else {
            toyFlags_ &= ~FLAG_MAP_MARKER;
        }
    }
    virtual CMiniMapMarker* GetMapMarker() const {
        if ((toyFlags_ & FLAG_MAP_MARKER) != 0) {
            return mapMarker_.get();
        }
        return NULL;
    }
    virtual void OnEnterWorld();
    virtual void OnLeaveWorld(BWorld* world);
    virtual void UpdateVisibility();
    virtual void Move(const nw4r::math::VEC3& position, const nw4r::math::VEC3& velocity);
    virtual void SetBaseMtx(const nw4r::math::MTX34& mtx);
    virtual void Load(bool background);
    virtual const char* GetShadowModelPath() const;
    virtual bool IsVisible() const;
    virtual void UpdateShadowMtx();

    void Load() { Load(false); }
    std::tr1::shared_ptr<CHPBar> GetHPBar() { return hpBar_; }
    void SetHPBar(std::tr1::shared_ptr<CHPBar> hpBar);
    void SetMapMarker(std::tr1::shared_ptr<CMiniMapMarker> marker);
    std::tr1::shared_ptr<CPiiPersonalData> GetData() { return data_; }

    bool LoadScript(const char* name, int mode, const std::tr1::shared_ptr<CPpuEnv>& environment);
    bool LoadScript(const char* name, const std::tr1::shared_ptr<CPpuEnv>& environment) {
        return LoadScript(name, 0, environment);
    }

    // Motions by index, for the names that the type of bones has
    int GetToyMotionLength(int motion);
    CModel::MotionPtr PlayToyMotion(int motion, float frame, float speed);
    CModel::MotionPtr PlayNextToyMotion(int motion, float frame, float speed);
    CModel::MotionPtr EnqueueToyMotion(int motion, float frame, float speed);
    CModel::MotionPtr PlayToyMotionFor(int motion, float frame, float length);
    CModel::MotionPtr PlayNextToyMotionFor(int motion, float frame, float length);
    CModel::MotionPtr EnqueueToyMotionFor(int motion, float frame, float length);
    bool IsPlayingToyMotion(int motion);

    // Where the head looks
    void LookForward();
    void LookAt(const nw4r::math::VEC3& target);
    void LookAt(BWorldObj* target);
    void LookAt(BModelObj* target, const char* nodeName);

private:
    enum ToyFlags {
        FLAG_SHADOW_MOVED = 1 << 0,
        FLAG_SHADOW_HIDDEN = 1 << 1,
        FLAG_MAP_MARKER = 1 << 2,
    };

    static const u32 NO_NODE = 0xFFFFFFFF;

    void LoadModel(bool background);
    void MoveSpots(std::tr1::shared_ptr<CModel> model); // The spots of one species are different in each toy
    void ReplaceTextures(ScnMdlSimpleData& model, const char* suffix); // With the ones that end with the suffix
    bool SetTextureAnimation(const char* name);
    bool OnMotion(CModel* model, const CModel::MotionPtr& motion);

    const ToyMotion& GetToyMotion(int index);
    void LoadMotionFile(const ToyMotion& info);
    CModel::MotionPtr SetupToyMotion(const CModel::MotionPtr& motion, const ToyMotion& info);

    u32 toyFlags_;
    std::tr1::shared_ptr<CPiiPersonalData> data_;
    std::tr1::shared_ptr<nw4r::g3d::AnmObjTexSrtRes> textureAnimation_;
    float textureFrame_;
    float textureSpeed_;
    std::tr1::shared_ptr<CPpuEngine> engine_;
    std::tr1::shared_ptr<CHPBar> hpBar_;
    std::tr1::weak_ptr<BWorldObj> watched_; // The head turns to this object
    u32 watchedNode_;
    std::tr1::shared_ptr<CMiniMapMarker> mapMarker_;
    ScnMdlSimpleData shadowModel_;
};

#endif
