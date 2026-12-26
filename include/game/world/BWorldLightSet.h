#ifndef GAME_WORLD_BWORLDLIGHTSET_H
#define GAME_WORLD_BWORLDLIGHTSET_H

#include <list>
#include <memory>
#include <string>

#include "game/world/BWorldObj.h"

class CFileData;
namespace nw4r { namespace g3d { class AnmScnRes; } }

// Incomplete. The lights of a world.
class BWorldLightSet : public BWorldObj {
public:
    enum { TYPE = TYPE_LIGHT_SET };

    // One playback of an animation
    class CMotionProgram {
    public:
        enum Flags {
            FLAG_WAITING = 1 << 1,
            FLAG_PLAYING = 1 << 2,
            FLAG_LOOPED = 1 << 3, // Still playing, but not for the first time
            FLAG_FINISHED = 1 << 4,
            FLAG_STOPPED = 1 << 5, // Another motion took its place
            FLAG_PAUSED = 1 << 6,
        };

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

        u32 flags_;
        u32 id_;
        float startFrame_;
        float speed_;
        u32 unk10;
        std::string name_;
        u32 unk20;
        float* frame_;
        void* resource_;
        std::tr1::shared_ptr<nw4r::g3d::AnmScnRes> animation_;
        int length_;
    };
    typedef std::tr1::shared_ptr<CMotionProgram> MotionPtr;

    explicit BWorldLightSet(u32 type);
    virtual ~BWorldLightSet();

    void LoadAnimations(const char* path, bool background);

    MotionPtr GetMotion(); // The one that plays
    MotionPtr FindMotion(u32 id);
    MotionPtr PlayMotion(const char* name, float frame, float speed);
    // Plays it after the end of the last loop of the current motion
    MotionPtr RequestMotion(const char* name, float frame, float speed);
    MotionPtr RequestNextMotion(const char* name, float frame, float speed);
    void StopMotion();
    void PauseMotion(bool isPaused);
    int GetMotionLength(const char* name);

private:
    u32 unk48;
    u32 nextMotionID_;
    std::tr1::shared_ptr<CFileData> file_;
    std::list<MotionPtr> motions_; // The first one plays
    float frame_;
};

#endif
