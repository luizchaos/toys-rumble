#ifndef GAME_GRAPHICS_CMODEL_H
#define GAME_GRAPHICS_CMODEL_H

#include <map> // Comes before <vector>, because the compiler writes the functions of templates in the reverse order

#include "game/animation/AnmObjChrOverride.h"
#include "game/animation/AnmObjChrRootScale.h"
#include "game/graphics/NodeAim.h"
#include "game/graphics/ScnMdlSimpleData.h"
#include <functional>
#include <list>
#include <memory>
#include <string>
#include <vector>

// A model that plays the animations of its files. An animation can move the whole model or only a part of it, and
// each part has its own queue of motions.
class CModel : private nw4r::g3d::IScnObjCallback, private nw4r::g3d::ICalcWorldCallback {
public:
    // Not in the game, like the ones near the end. The order of the functions needs the type of its parameter here.
    void AddAnimation(std::tr1::shared_ptr<nw4r::g3d::AnmObj> animation);

    // An animation that is playing, or that waits in a queue
    class CMotionProgram {
    public:
        enum Flags {
            FLAG_HAS_NAME = 1 << 0, // Otherwise it has an index
            FLAG_UNUSABLE = 1 << 1, // The animation moves no node of the model
            FLAG_AIMS = 1 << 2,     // The animation decides where the aim node looks
            FLAG_NOTIFY = 1 << 3,

            FLAG_WAITING = 1 << 4,
            FLAG_PLAYING = 1 << 5,
            FLAG_LOOPED = 1 << 6, // Still playing, but not for the first time
            FLAG_FINISHED = 1 << 7,
            FLAG_STOPPED = 1 << 8, // Another motion took its place
            FLAGS_STATE = FLAG_WAITING | FLAG_PLAYING | FLAG_LOOPED | FLAG_FINISHED | FLAG_STOPPED,

            FLAG_PAUSED = 1 << 9,

            LOOP_COUNT_ONE = 1 << 16, // The high half counts the loops
        };

        CMotionProgram() : animation_(NULL) {}

        void Wait(); // Yields the fiber until the end of the motion

        u32 TestFlags(u32 flags) const;
        void SetFlags(u32 flags) { flags_ |= flags; }
        void SetFlags(u32 flags, bool value) {
            if (value) {
                flags_ |= flags;
            } else {
                flags_ &= ~flags;
            }
        }
        void SetState(u32 state) { flags_ = (flags_ & ~FLAGS_STATE) | state; }

        bool IsPlaying() const { return flags_ & (FLAG_PLAYING | FLAG_LOOPED); }
        bool IsOver() const { return flags_ & (FLAG_FINISHED | FLAG_STOPPED); }
        const void* GetUserData() const { return userData_; }
        void SetUserData(const void* data) { userData_ = data; }
        u32 GetID() const { return id_; }
        int GetLength() const { return length_; }
        float GetSpeed() const { return speed_; }
        u32 GetLoopCount() const { return flags_ >> 16; }
        bool IsStarted() const { return !(flags_ & FLAG_WAITING); }
        bool IsInFirstLoop() const { return (flags_ & FLAG_PLAYING) != 0; }
        bool HasEnded() const { return flags_ & (FLAG_LOOPED | FLAG_FINISHED | FLAG_STOPPED); }
        bool IsPaused() const { return (flags_ & FLAG_PAUSED) != 0; }
        void Pause() { flags_ |= FLAG_PAUSED; }
        void Resume() { flags_ &= ~FLAG_PAUSED; }
        bool AllowsAim() const { return !(flags_ & FLAG_AIMS); }

        float GetFrame() {
            if (flags_ & FLAG_WAITING) {
                return 0.0f;
            }
            if (flags_ & (FLAG_PLAYING | FLAG_LOOPED)) {
                return *frame_;
            }
            return length_;
        }
        // The same. The compiler reads the flags only once because of the const.
        float GetCurrentFrame() const {
            if (flags_ & FLAG_WAITING) {
                return 0.0f;
            }
            if (flags_ & (FLAG_PLAYING | FLAG_LOOPED)) {
                return *frame_;
            }
            return length_;
        }

        u32 flags_;
        u32 id_;
        float startFrame_; // Negative to go on from the frame of the previous motion
        float speed_;
        const void* userData_;
        std::string name_;
        int index_;
        float* frame_; // Of the part of the model
        nw4r::g3d::ResAnmChr animation_;
        int length_;
    };

    typedef std::tr1::shared_ptr<CMotionProgram> MotionPtr;
    typedef std::list<MotionPtr> MotionList;
    // Called when a motion starts
    typedef std::tr1::function<void(CModel*, const MotionPtr&)> MotionCallback;

    struct LoadParams {
        const char** paths;   // See ScnMdlSimpleData::LoadParams
        bool hasExactOptions;
        u32 bufferOptions;
        int viewCount;
        const char* modelName;
    };

    // The motions of a part of the model. The first one of the list is playing.
    class BPartialAnm {
    public:
        bool IsLastMotionOver();

        std::tr1::shared_ptr<nw4r::g3d::AnmObjChrRes> animation_;
        MotionList motions_;
        float frame_;

        BPartialAnm();
        virtual ~BPartialAnm();

        // These return false when the model has to create its other animations again
        virtual bool Play(CModel* model, const MotionPtr& motion) = 0;     // At once
        virtual bool PlayNext(CModel* model, const MotionPtr& motion) = 0; // After the current one
        virtual bool Enqueue(CModel* model, const MotionPtr& motion) = 0;  // After all the others

        // Creates the object of the first motion. Returns false when it already exists, or when it is not possible.
        bool CreateAnimObj(nw4r::g3d::ResMdl model);

        void Stop() {
            animation_.reset();
            StopMotions();
        }

        size_t GetMotionCount() const { return motions_.size(); }
        void StopMotions() {
            for (MotionList::iterator motion = motions_.begin(); motion != motions_.end(); ++motion) {
                (*motion)->SetState(CMotionProgram::FLAG_STOPPED);
            }
            motions_.clear();
        }
    };

    // The motions of the whole model stay in the last frame at the end. The others go away.
    template <bool IsMain> class TPartialAnm : public BPartialAnm {
    public:
        virtual bool Play(CModel* model, const MotionPtr& motion);
        virtual bool PlayNext(CModel* model, const MotionPtr& motion);
        virtual bool Enqueue(CModel* model, const MotionPtr& motion);

        bool Update(CModel* model, float frames);

        // Without a motion that has to end first
        bool IsFree();
    };

    typedef std::tr1::shared_ptr<TPartialAnm<false> > PartialAnmPtr;
    typedef std::map<u32, PartialAnmPtr> PartialAnmMap;

    // The parts of the model that have their own motions, by the id of their first node
    class PartialAnmManager {
    public:
        std::tr1::shared_ptr<nw4r::g3d::AnmObjChrOverride> animation_; // Joins all of them to the main one
        PartialAnmMap parts_;
    };

    CModel();
    virtual ~CModel();

    bool Load(const LoadParams& params, bool background);
    // For animations that are not in the file of the model
    void AddResourceFile(std::tr1::shared_ptr<CFileData> file);
    nw4r::g3d::ResFile GetResFile() const;
    nw4r::g3d::ScnMdlSimple* GetSceneObject() const { return data_.GetModel(); }
    nw4r::g3d::ResMdl GetResMdl() const { return data_.GetModel()->GetResMdl(); }

    // The first node that the animation moves tells which part of the model it is for. The result is empty when the
    // animation does not exist.
    MotionPtr Play(const char* name, float startFrame, float speed);
    MotionPtr Play(int index, float startFrame, float speed);
    MotionPtr PlayNext(const char* name, float startFrame, float speed);
    MotionPtr Enqueue(const char* name, float startFrame, float speed);

    void Stop();
    void Pause(bool paused);
    void UpdateFrame(float frames);

    MotionPtr GetCurrentMotion();
    MotionPtr FindMotion(u32 id);
    int GetMotionLength(const char* name) const; // In frames. 0 when the animation does not exist.
    void SetMotionCallback(const MotionCallback& callback);

    // The game does not have these. The order of the others shows that the source file had more functions, which the
    // linker removed because nothing used them. These are a guess that gives the same order.
    MotionPtr GetCurrentMotion(u32 node);
    int GetMotionCount() const;
    size_t GetPartCount() const;

    void SetRootScale(const std::tr1::shared_ptr<nw4r::g3d::AnmObjChrRootScale>& rootScale);

    // The node looks at the camera, or at a point after SetAimTarget. With `atOnce`, it does not turn little by little.
    bool SetAimNode(const char* name);
    void SetAimTarget(const nw4r::math::VEC3& target, bool atOnce);
    void StopAim();
    NodeAim& GetAim() { return aim_; }
    ScnMdlSimpleData& GetData() { return data_; }
    const nw4r::math::AABB& GetBounds() const { return bounds_; }
    const std::tr1::shared_ptr<nw4r::g3d::AnmObjChrRootScale>& GetRootScale() const { return rootScale_; }

private:
    friend void SetMotionNotify(const MotionPtr& motion, bool notify, CModel* model);
    template <bool IsMain> friend class TPartialAnm;

    virtual void ExecCallback_CALC_WORLD(nw4r::g3d::ScnObj::Timing timing, nw4r::g3d::ScnObj* object, u32 param,
                                         void* info);
    virtual void ExecCallbackA(nw4r::g3d::ChrAnmResult* result, nw4r::g3d::ResMdl model,
                               nw4r::g3d::FuncObjCalcWorld* function);
    virtual void ExecCallback_CALC_VIEW(nw4r::g3d::ScnObj::Timing timing, nw4r::g3d::ScnObj* object, u32 param,
                                        void* info);
    virtual void ExecCallback_DRAW_XLU(nw4r::g3d::ScnObj::Timing timing, nw4r::g3d::ScnObj* object, u32 param,
                                       void* info);
    virtual void ExecCallback_DRAW_OPA(nw4r::g3d::ScnObj::Timing timing, nw4r::g3d::ScnObj* object, u32 param,
                                       void* info);
    virtual void ExecCallback_CALC_MAT(nw4r::g3d::ScnObj::Timing timing, nw4r::g3d::ScnObj* object, u32 param,
                                       void* info);

    void Unload();

    // `part` receives where the motion goes
    MotionPtr CreateMotion(const char* name, float startFrame, float speed, BPartialAnm** part);
    MotionPtr CreateMotion(int index, float startFrame, float speed, BPartialAnm** part);
    MotionPtr SetupMotion(MotionPtr& motion, float startFrame, float speed, BPartialAnm** part);
    BPartialAnm* GetPartialAnm(u32 node); // Creates it when needed

    // Makes the objects of the library follow the motions
    void UpdateAnimations();
    nw4r::g3d::ResAnmVis FindVis(const char* name) const;
    nw4r::g3d::ResAnmVis FindVis(int index) const;
    template <typename Traits, typename Key>
    std::tr1::shared_ptr<typename Traits::Object> CreateAnimObj(Key key, float frame);

    // Gets the box of the "COLL" value of the root node, or the one that the library uses. False without any.
    static bool LoadBounds(nw4r::math::AABB* bounds, const nw4r::g3d::ResMdl& model);

    ScnMdlSimpleData data_;
    std::tr1::shared_ptr<nw4r::g3d::AnmObjChrRootScale> rootScale_;
    // Colors, textures, shapes and visibility, with the same name as the motion of the whole model
    std::vector<std::tr1::shared_ptr<nw4r::g3d::AnmObj> > otherAnimations_;
    u32 nextMotionId_;
    TPartialAnm<true> main_;
    std::tr1::shared_ptr<PartialAnmManager> partials_; // Empty when only `main_` has motions
    bool rootChanged_;                                 // The model needs another animation object
    MotionCallback callback_;
    bool motionAims_; // A motion decides where the aim node looks
    bool hasTarget_;
    NodeAim aim_;
    nw4r::math::VEC3 target_;
    bool aimAtOnce_;
    nw4r::math::AABB bounds_;
};

// Tells whether the callback of the model wants to know about the motion. If it is already playing, calls it now.
void SetMotionNotify(const CModel::MotionPtr& motion, bool notify, CModel* model);

#endif
