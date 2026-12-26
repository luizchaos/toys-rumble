#ifndef GAME_WORLD_CNULLOBJ_H
#define GAME_WORLD_CNULLOBJ_H

#include <list>
#include <memory>
#include <string>

#include "game/world/BWorldObj.h"
#include "nw4r/g3d.h"

class CFileData;

// An object without a model. It gives a place that can move, for the camera or for an effect.
class CNullObj : public BWorldObj {
public:
    enum { TYPE = TYPE_NULL };

    // One playback of an animation
    class CMotionProgram {
    public:
        enum Flags {
            FLAG_CREATED = 1 << 0,
            FLAG_WAITING = 1 << 1,
            FLAG_PLAYING = 1 << 2,
            FLAG_LOOPED = 1 << 3, // Still playing, but not for the first time
            FLAG_FINISHED = 1 << 4,
            FLAG_STOPPED = 1 << 5, // At its end, or because another motion took its place
            FLAG_PAUSED = 1 << 6,
            FLAG_IGNORES_AIM = 1 << 7,
            STATE_MASK = FLAG_WAITING | FLAG_PLAYING | FLAG_LOOPED | FLAG_FINISHED | FLAG_STOPPED,
            LOOP_COUNT_UNIT = 1 << 16,
        };

        void SetState(u32 state) { flags_ = (flags_ & ~STATE_MASK) | state; }
        u32 GetID() const { return id_; }
        int GetLength() const { return length_; }
        float GetSpeed() const { return speed_; }
        u32 GetLoopCount() const { return flags_ >> 16; }
        bool IsStarted() const { return !(flags_ & FLAG_WAITING); }
        bool IsPlaying() const { return (flags_ & (FLAG_PLAYING | FLAG_LOOPED)) != 0; }
        bool IsInFirstLoop() const { return (flags_ & FLAG_PLAYING) != 0; }
        bool IsOver() const { return (flags_ & (FLAG_FINISHED | FLAG_STOPPED)) != 0; }
        bool HasEnded() const { return (flags_ & (FLAG_LOOPED | FLAG_FINISHED | FLAG_STOPPED)) != 0; }
        bool IsPaused() const { return (flags_ & FLAG_PAUSED) != 0; }
        float GetFrame() const {
            if (flags_ & FLAG_WAITING) {
                return 0.0f;
            }
            if (flags_ & (FLAG_PLAYING | FLAG_LOOPED)) {
                return *frame_;
            }
            return length_;
        }
        void SetPaused(bool isPaused) {
            if (isPaused) {
                flags_ |= FLAG_PAUSED;
            } else {
                flags_ &= ~FLAG_PAUSED;
            }
        }
        void SetIgnoresAim(bool ignoresAim) {
            if (ignoresAim) {
                flags_ |= FLAG_IGNORES_AIM;
            } else {
                flags_ &= ~FLAG_IGNORES_AIM;
            }
        }

        u32 flags_;
        u32 id_;
        float startFrame_;
        float speed_;
        u32 unk10;
        std::string name_;
        u32 unk20;
        float* frame_;
        nw4r::g3d::ResAnmChr animation_;
        int length_;
    };
    typedef std::tr1::shared_ptr<CMotionProgram> MotionPtr;
    typedef std::list<MotionPtr> MotionList;

    explicit CNullObj(u32 type);
    virtual ~CNullObj();
    virtual void Calc();

    MotionPtr GetMotion(); // The one that plays
    MotionPtr FindMotion(u32 id);
    MotionPtr PlayMotion(const char* name, float frame, float speed);
    // Plays it after the end of the last loop of the current motion
    MotionPtr RequestMotion(const char* name, float frame, float speed);
    MotionPtr RequestNextMotion(const char* name, float frame, float speed);
    void StopMotion();
    void PauseMotion(bool isPaused);
    int GetMotionLength(const char* name);

    void SetTarget(const std::tr1::shared_ptr<BWorldObj>& target);
    bool LoadAnimations(const char* path, bool background);

private:
    bool SetAnimations(const std::tr1::shared_ptr<CFileData>& file);
    MotionPtr PlayMotion(MotionPtr& motion);
    MotionPtr RequestMotion(MotionPtr& motion);
    MotionPtr RequestNextMotion(MotionPtr& motion);
    MotionPtr CreateMotion(MotionPtr& motion, float frame, float speed);
    MotionPtr CreateMotion(const char* name, float frame, float speed);
    void Advance(float frameCount);
    void Apply();

    u32 nextMotionID_;
    std::tr1::shared_ptr<CFileData> file_;
    MotionList motions_; // The first one plays
    float frame_;
    std::tr1::weak_ptr<BWorldObj> target_;
};

#endif
