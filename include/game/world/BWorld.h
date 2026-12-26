#ifndef GAME_WORLD_BWORLD_H
#define GAME_WORLD_BWORLD_H

#include <list>
#include <memory>
#include <vector>

#include "game/graphics/CEffect.h"
#include "nw4r/g3d.h"
#include "nw4r/math.h"

class BModelObj;
class BWorldCamera;
class BWorldObj;
class CShadowCamera;
template <typename T> class CKDTree;

// Incomplete. It has the objects, the cameras and the lights of a scene.
class BWorld : public ICalcDraw, public std::tr1::enable_shared_from_this<BWorld> {
public:
    enum Flags {
        FLAG_CALC_DISABLED = 1 << 1,
        FLAG_STOPPED = 1 << 3, // For some frames, when an attack hits
        FLAG_PAUSED = 1 << 6,  // During an event
    };

    enum DrawType {
        DRAW_NORMAL,
        DRAW_OUTLINE,
        DRAW_2, // Not known
        DRAW_OUTLINE_ALPHA,
        DRAW_ALPHA,
    };

    // How to create a world
    class Desc {
    public:
        Desc();

        void SetDrawType(u32 type);
        void SetObjectCapacity(u32 capacity);
        void SetOutlineCapacity(u32 capacity);
        void SetModelCapacity(u32 capacity);
        void SetScnObjCapacity(u32 capacity);
        void SetEffectCapacity(u32 capacity);
        void SetCaptureEnable(bool isEnabled);
        void SetSoundListenerEnable(bool isEnabled);

        u32 GetDrawType() const { return drawType_; }
        u32 GetObjectCapacity() const { return objectCapacity_; }
        u32 GetOutlineCapacity() const { return outlineCapacity_; }
        u32 GetModelCapacity() const { return modelCapacity_; }
        u32 GetScnObjCapacity() const { return scnObjCapacity_; }
        u32 GetEffectCapacity() const { return effectCapacity_; }
        bool IsCaptureEnable() const { return isCaptureEnabled_; }
        bool IsSoundListenerEnable() const { return isSoundListenerEnabled_; }

    private:
        u32 drawType_;
        u32 objectCapacity_;
        u32 outlineCapacity_; // Objects with an outline
        u32 modelCapacity_;
        u32 scnObjCapacity_;
        u32 effectCapacity_;
        bool isCaptureEnabled_; // The effects can use the picture of the scene
        bool isSoundListenerEnabled_;
    };

    explicit BWorld(const Desc& desc);
    virtual ~BWorld();
    virtual void Calc();
    virtual void CalcMtx();
    virtual void CalcView();
    virtual void Draw();

    // Gives an ID to the object. False when the world has no space for it.
    bool Add(std::tr1::shared_ptr<BWorldObj> object);
    bool AddGround(std::tr1::shared_ptr<BWorldObj> ground);
    void Remove(std::tr1::shared_ptr<BWorldObj> object);
    BWorldObj* GetObject(u32 id); // NULL when it does not exist
    std::vector<BWorldObj*> GetObjects(u32 type);
    int CountObjects(u32 type);
    BWorldObj* FindNearestObject(u32 type, BWorldObj* object); // To this object
    // The height does not count. The angles are in degrees.
    std::list<BWorldObj*> FindObjectsInArc(u32 type, const nw4r::math::VEC3& center, float innerRadius,
                                           float outerRadius, float startAngle, float endAngle);
    std::list<BWorldObj*> FindObjectsInRing(u32 type, const nw4r::math::VEC3& center, float innerRadius,
                                            float outerRadius);
    std::list<BWorldObj*> FindObjectsInRect(u32 type, const nw4r::math::VEC3& center, float angle, float back,
                                            float front, float left, float right);
    BWorldObj* GetGround() { return ground_.lock().get(); }
    bool AddCamera(std::tr1::shared_ptr<BWorldCamera> camera, u32 index);
    int AddCamera(std::tr1::shared_ptr<BWorldCamera> camera);
    BWorldCamera* GetCamera(int index);
    BWorldCamera* GetCurrentCamera();
    void SetCurrentCamera(std::tr1::shared_ptr<BWorldCamera> camera);

    // They return NULL when there is no space for more effects
    CEffect* AddEffect(const CEffect::Param& param, const nw4r::math::VEC3& position, float angle);
    CEffect* AddEffect(const CEffect::Param& param, BWorldObj* object);
    CEffect* AddEffect(const CEffect::Param& param, BWorldObj* object, float angle);
    CEffect* AddEffectWithObjectAngle(const CEffect::Param& param, BWorldObj* object, float angle);
    CEffect* AddEffect(const CEffect::Param& param, BWorldObj* object, BWorldObj* target);
    CEffect* GetEffect(u32 id);
    nw4r::g3d::ScnRoot* GetScene() const { return scene_.get(); }
    nw4r::g3d::ScnGroup* GetOutlineGroup() const { return outlineGroup_.get(); }
    nw4r::g3d::ScnGroup* GetModelGroup() const { return modelGroup_.get(); }
    CKDTree<BModelObj>* GetModelTree() const { return modelTree_.get(); }
    bool HasOutlines() const { return outlineData_; }
    CShadowCamera* GetShadowCamera();

    void FinishEffects(BOOL now);

    void SetOutlineAlpha(u8 alpha);
    void SetOutlineWidth(int width);

    // Uses the lights of this animation
    bool LoadLights(const char* path, const char* name, bool background);

    void SetFlags(u32 flags, bool value) {
        if (value) {
            flags_ |= flags;
        } else {
            flags_ &= ~flags;
        }
    }
    bool TestFlags(u32 flags) const { return flags_ & flags; }
    // From the next frame on
    void Pause();
    void Resume();
    void SetCalcEnabled(bool isEnabled);
    bool IsCalcEnabled() const { return !(flags_ & FLAG_CALC_DISABLED); }

private:
    struct OutlineData;

    u32 flags_;
    u8 unk10[0xC];
    std::tr1::shared_ptr<nw4r::g3d::ScnRoot> scene_;
    std::tr1::shared_ptr<nw4r::g3d::ScnGroup> outlineGroup_; // The models with an outline
    std::tr1::shared_ptr<nw4r::g3d::ScnGroup> modelGroup_;
    u8 unk34[0x1C];
    std::tr1::weak_ptr<BWorldObj> ground_;
    u8 unk58[0x20];
    std::tr1::shared_ptr<CKDTree<BModelObj> > modelTree_;
    u8 unk80[8];
    std::tr1::shared_ptr<OutlineData> outlineData_; // Empty when the world has no outlines
};

#endif
