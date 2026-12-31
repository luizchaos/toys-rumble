#ifndef GAME_WORLD_BWORLD_H
#define GAME_WORLD_BWORLD_H

#include <list>
#include <memory>
#include <set>
#include <vector>

#include "game/world/BWorldObj.h" // First, because the order changes where the compiler writes the templates
#include "game/graphics/COffScreenTexture.h"
#include "game/graphics/EffectInfo.h"
#include "nw4r/ef.h"
#include "nw4r/g3d.h"
#include "nw4r/math.h"
#include "nw4r/ut.h"

class BModelObj;
class BWorldCamera;
class CEffect;
class CShadowCamera;
template <typename T> class CKDTree;

// The place of an object. The entries in use are in a list, with the toys first.
struct BWorldEntry {
    enum { IS_NEW = 1 << 18 }; // The object did not run yet

    BWorldEntry() : flags(0) {}

    u32 GetType() const { return flags & ~IS_NEW; }
    BWorldEntry* GetNext(BWorldEntry* entries) const { return next != 0 ? entries + next - 1 : NULL; }
    BWorldEntry* GetPrevious(BWorldEntry* entries) const { return previous != 0 ? entries + previous - 1 : NULL; }

    u32 flags; // The type of the object and IS_NEW
    u16 next;  // The index plus one
    u16 previous;
    std::tr1::shared_ptr<BWorldObj> object;
};

// It has the objects, the cameras and the lights of a scene.
class BWorld : public ICalcDraw, public std::tr1::enable_shared_from_this<BWorld> {
public:
    enum Flags {
        FLAG_CALC_RUNS = 1 << 0,
        FLAG_CALC_DISABLED = 1 << 1,
        FLAG_SCREEN_IS_OPEN = 1 << 2,
        FLAG_STOPPED = 1 << 3, // For some frames, when an attack hits
        FLAG_WILL_PAUSE = 1 << 4,
        FLAG_WILL_RESUME = 1 << 5,
        FLAG_PAUSED = 1 << 6, // During an event
        FLAG_MOVES_SOUND_LISTENER = 1 << 7,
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

private:
    struct EffectData;
    struct OutlineData;

    enum {
        TYPES_CALCULATED_FIRST = BWorldObj::TYPE_PLAYER_TOY | BWorldObj::TYPE_ENEMY_TOY,
    };

    u32 flags_;
    u32 lastID_;
    int frameCount_; // Since the last picture
    int drawType_;
    std::tr1::shared_ptr<nw4r::g3d::ScnRoot> scene_;
    std::tr1::shared_ptr<nw4r::g3d::ScnGroup> outlineGroup_; // The models with an outline
    std::tr1::shared_ptr<nw4r::g3d::ScnGroup> modelGroup_;
    std::vector<std::tr1::weak_ptr<BWorldCamera> > cameras_;
    std::tr1::weak_ptr<BWorldCamera> currentCamera_;
    std::tr1::weak_ptr<CShadowCamera> shadowCamera_;
    std::tr1::weak_ptr<BWorldObj> ground_;
    std::vector<BWorldEntry> entries_;
    BWorldEntry* first_;
    BWorldEntry* last_;
    std::set<std::tr1::shared_ptr<BWorldObj> > removedObjects_; // They live until the end of Calc
    std::tr1::shared_ptr<CKDTree<BModelObj> > modelTree_;
    std::tr1::shared_ptr<EffectData> effectData_;   // Empty when the world has no effects
    std::tr1::shared_ptr<OutlineData> outlineData_; // Empty when the world has no outlines

public:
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
    void SetGround(std::tr1::shared_ptr<BWorldObj> ground);
    BWorldObj* GetGround() { return ground_.lock().get(); }
    bool AddCamera(std::tr1::shared_ptr<BWorldCamera> camera, u32 index);
    int AddCamera(std::tr1::shared_ptr<BWorldCamera> camera);
    BWorldCamera* GetCamera(int index);
    void RemoveCamera(std::tr1::shared_ptr<BWorldCamera> camera);
    BWorldCamera* GetCurrentCamera();
    void SetCurrentCamera(std::tr1::shared_ptr<BWorldCamera> camera);
    nw4r::g3d::Camera GetG3dCamera(); // The current one

    // They return NULL when there is no space for more effects
    CEffect* AddEffect(const EffectParam& param, const nw4r::math::VEC3& position, float angle);
    CEffect* AddEffect(const EffectParam& param, BWorldObj* object);
    CEffect* AddEffect(const EffectParam& param, BWorldObj* object, float angle);
    CEffect* AddEffectWithObjectAngle(const EffectParam& param, BWorldObj* object, float angle);
    CEffect* AddEffect(const EffectParam& param, BWorldObj* object, BWorldObj* target);
    CEffect* GetEffect(u32 id);
    u32 GetEffectGroup() const;
    // For the effects that use the picture of the scene
    u32 GetCaptureEffectGroup() const;
    nw4r::g3d::ScnRoot* GetScene() const { return scene_.get(); }
    nw4r::g3d::ScnGroup* GetOutlineGroup() const { return outlineGroup_.get(); }
    nw4r::g3d::ScnGroup* GetModelGroup() const { return modelGroup_.get(); }
    CKDTree<BModelObj>* GetModelTree() const { return modelTree_.get(); }
    bool HasOutlines() const { return outlineData_; }
    CShadowCamera* GetShadowCamera();

    void FinishEffects(BOOL now);
    bool FinishOldestEffect(bool now); // False when there are only endless effects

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
    BWorldEntry* GetNext(const BWorldEntry* entry) { return entry->GetNext(&entries_[0]); }
    // The flags of the objects that do not run now
    u32 GetStoppedFlags() const {
        u32 flags = 0;
        if (flags_ & FLAG_SCREEN_IS_OPEN) {
            BWorldObj::Flags none = BWorldObj::Flags();
            flags = none | BWorldObj::FLAG_WAITS_FOR_SCREENS;
        }
        if (flags_ & FLAG_STOPPED) {
            flags |= BWorldObj::FLAG_STOPS_WITH_HITS;
        }
        if (flags_ & FLAG_PAUSED) {
            flags |= BWorldObj::FLAG_PAUSED;
        }
        return flags;
    }
    bool HasEffects() const { return effectData_; }

    // When only toys are wanted, a search ends at the first object that is not a toy
    static u32 GetSkippedTypes(u32 type) { return (type & ~TYPES_CALCULATED_FIRST) == 0 ? TYPES_CALCULATED_FIRST : -1; }

    bool AddObject(std::tr1::shared_ptr<BWorldObj> object);
    void SetCamera(std::tr1::shared_ptr<BWorldCamera> camera, u32 index);
    int AttachCamera(std::tr1::shared_ptr<BWorldCamera> camera);
    void ClearCamera(u32 index);
    CEffect* AddEffect(std::tr1::shared_ptr<CEffect> effect);
    bool DrawShadow(nw4r::ut::Color clearColor, GXPixelFmt pixelFormat);
    void DrawOutline();
};

#endif
