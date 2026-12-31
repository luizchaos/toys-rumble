#ifndef GAME_UI_CLAYOUT_H
#define GAME_UI_CLAYOUT_H

#include "game/core/ICalcDraw.h"
#include "game/io/CFileData.h"
#include "game/text/Font.h"
#include "nw4r/lyt.h"
#include "types.h"
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
#include <wchar.h>

// To give as the pane of a motion
static nw4r::lyt::Pane* sWholeLayout = NULL;

// A 2D screen from a file. It is a tree of panes, and each pane can have its own queue of motions, which move it and
// its children. Another layout can take the place of a pane.
class CLayout : public ICalcDraw {
public:
    enum LoadError {
        LOAD_OK,
        LOAD_ERROR_NO_FILE,
        LOAD_ERROR_EMPTY_LIST,
        LOAD_ERROR_NO_LAYOUT, // The files do not have it, or it is not valid
    };

    class CInitializeException : public std::runtime_error {
    public:
        CInitializeException(int error, const char* path, const char* name, const std::tr1::shared_ptr<FontMap>& fonts);
        CInitializeException(int error, const char* const* paths, const char* name,
                             const std::tr1::shared_ptr<FontMap>& fonts);

    private:
        int error_;
        std::list<std::string> paths_;
        std::string name_;
        std::tr1::shared_ptr<FontMap> fonts_;
    };

    typedef std::tr1::function<void(const CInitializeException&)> ErrorHandler;

    class PaneMP;

    // An animation that is playing, or that waits in the queue of a pane
    class CMotionProgram {
    public:
        enum State {
            STATE_WAITING,
            STATE_PLAYING,
            STATE_LOOPED, // Still playing, but not for the first time
            STATE_FINISHED,
        };

        float GetFrame() const;
        void Wait();      // Yields the fiber until the end of the motion
        void WaitStart(); // The same until it leaves the queue

        bool HasStarted() const { return state_ != STATE_WAITING; }
        bool IsFinished() const { return state_ == STATE_FINISHED; }
        // A motion with a loop never finishes, but it can count from its second time on
        bool IsFinished(bool isLoopEnough) const {
            return isLoopEnough ? (state_ == STATE_FINISHED || state_ == STATE_LOOPED) : state_ == STATE_FINISHED;
        }
        void Finish() { state_ = STATE_FINISHED; }

        float startFrame_; // Negative to go on from the frame of the previous motion
        float speed_;
        nw4r::lyt::AnimTransform* animation_;
        PaneMP* pane_;
        u16 length_;
        int state_;
    };

    typedef std::tr1::shared_ptr<CMotionProgram> MotionPtr;
    typedef std::list<MotionPtr> MotionList;

    // The motions of a pane. The first one is playing.
    class PaneMP {
    public:
        nw4r::lyt::Pane* pane_;
        float frame_;
        MotionList motions_;
        bool hasNewFrame_;
        std::set<nw4r::lyt::Pane*> children_; // The nearest panes below this one with their own motions
    };

    CLayout();
    virtual ~CLayout();

    virtual void Calc();
    virtual void Draw();

    // The files of `paths` end with NULL. The layout comes from the first one that has it.
    void Load(const char* path, const char* name, const std::tr1::shared_ptr<FontMap>& fonts, int background);
    void Load(const char* const* paths, const char* name, const std::tr1::shared_ptr<FontMap>& fonts, int background);
    // The caller remains the owner of the archive. Returns a LoadError.
    int LoadFromMemory(void* archive, const char* name, const std::tr1::shared_ptr<FontMap>& fonts) throw();

    // Calls the handler of errors
    static void OnError(const CInitializeException& error);

    // Draws in a texture or in another part of the screen, which has the layout in its center
    void Draw(const nw4r::math::VEC2& size);
    void CalculateMtx(bool force);

    bool IsVisible() const;
    void SetVisible(bool visible);
    void SetVisible(nw4r::lyt::Pane* pane, bool visible); // NULL for the whole layout
    void SetVisible(const char* paneName, bool visible);

    const nw4r::ut::Rect& GetViewRect() const { return viewRect_; }
    nw4r::lyt::Layout* GetLayout() const { return layout_.get(); }
    nw4r::math::_VEC2 GetViewScale() const;
    void SetViewScale(const nw4r::math::VEC2& scale);
    // From a position of the layout to a position between -1 and 1. The vertical axis points down.
    nw4r::math::_VEC2 NormalizePosition(const nw4r::math::VEC2& position);

    nw4r::lyt::Pane* FindPane(const char* name);

    // These take the pane by its pointer, which can be NULL for the whole layout, or by its name.
    // PlayMotion starts at once, PlayMotionNext waits for the current motion and EnqueueMotion for all of them.
    MotionPtr PlayMotion(const char* name, nw4r::lyt::Pane* pane, float startFrame, float speed);
    MotionPtr PlayMotion(const char* name, const char* paneName, float startFrame, float speed);
    MotionPtr PlayMotionNext(const char* name, nw4r::lyt::Pane* pane, float startFrame, float speed);
    MotionPtr PlayMotionNext(const char* name, const char* paneName, float startFrame, float speed);
    MotionPtr EnqueueMotion(const char* name, nw4r::lyt::Pane* pane, float startFrame, float speed);
    MotionPtr EnqueueMotion(const char* name, const char* paneName, float startFrame, float speed);
    MotionPtr PlayMotion(const char* name) { return PlayMotion(name, sWholeLayout, 0.0f, 1.0f); }
    MotionPtr PlayMotionNext(const char* name) { return PlayMotionNext(name, sWholeLayout, 0.0f, 1.0f); }
    MotionPtr EnqueueMotion(const char* name) { return EnqueueMotion(name, sWholeLayout, 0.0f, 1.0f); }
    void StopMotions(nw4r::lyt::Pane* pane);
    void StopMotions() { StopMotions(sWholeLayout); }
    u16 GetMotionLength(const char* name);

    // A negative index changes the textures that the designer of the layout chose for this
    bool SetTexture(nw4r::lyt::Pane* pane, const nw4r::lyt::TexMap& texture, int index);
    bool SetTexture(const char* paneName, const nw4r::lyt::TexMap& texture, int index);
    bool SetImage(const char* paneName, const char* imageName, int index);

    // Several panes can show the same text with different alignments. Returns the last one.
    nw4r::lyt::TextBox* SetText(const char* paneName, const wchar_t* text);

    // Draws another layout in the place of a pane of this one
    bool AttachLayout(nw4r::lyt::Pane* pane, CLayout* layout);
    bool AttachLayout(const char* paneName, CLayout* layout);
    bool Detach();
    void DetachChildren();

    void SetDepthCompare(GXCompare compare) { depthCompare_ = compare; }
    void SetMoved(); // After a change in the position of a pane. Also for the attached layouts.

private:
    enum Flags {
        FLAG_VISIBLE = 1 << 0, // Used only before the load. Then the root pane has this information.
        FLAG_LOADED = 1 << 1,
        FLAG_HAS_NEW_FRAMES = 1 << 2,
        FLAG_MOVED = 1 << 3, // The matrices are no longer valid
    };

    friend inline Flags operator|(Flags a, Flags b) { return static_cast<Flags>(static_cast<int>(a) | b); }

    // The relation between two layouts
    class CAttach {
    public:
        CAttach() : parent_(NULL), pane_(NULL) {}

        CLayout* parent_;
        nw4r::lyt::Pane* pane_; // Of the parent
        std::set<CLayout*> children_;
    };

    typedef std::map<std::string, nw4r::lyt::AnimTransform*> AnimationMap;
    typedef std::map<nw4r::lyt::Pane*, std::tr1::shared_ptr<PaneMP> > PaneMap;

    int LoadFile(const char* path, const char* name, const std::tr1::shared_ptr<FontMap>& fonts, int background);
    int LoadFiles(const char* const* paths, const char* name, const std::tr1::shared_ptr<FontMap>& fonts,
                  int background);
    int Build(const char* name, const std::tr1::shared_ptr<FontMap>& fonts) throw();

    void SetFlags(u32 flags) { flags_ |= flags; }
    bool HasFlags(u32 flags) const { return (flags_ & flags) != 0; }

    void UpdateViewRect();
    void SetProjection(Mtx44 projection);

    MotionPtr CreateMotion(const char* name, nw4r::lyt::Pane* pane, float startFrame, float speed);
    MotionPtr PlayMotion(const MotionPtr& motion);
    MotionPtr PlayMotionNext(const MotionPtr& motion);
    MotionPtr EnqueueMotion(const MotionPtr& motion);
    nw4r::lyt::AnimTransform* FindAnimation(const char* name);
    PaneMP* GetPaneMotions(nw4r::lyt::Pane* pane);
    void UpdateMotions(PaneMP* pane, float frames);
    void BindMotions();
    void ApplyNewFrames();

    void CalculateAttachedMtx();
    nw4r::lyt::Pane* GetRootPane() const { return layout_->GetRootPane(); }
    float GetLayoutAlpha();
    float GetFinalAlpha(nw4r::lyt::Pane* pane); // With the alpha of the parents

    u32 flags_;
    std::string name_;
    std::list<std::tr1::shared_ptr<CFileData> > files_;
    std::vector<std::tr1::shared_ptr<nw4r::lyt::ArcResourceLink> > archives_;
    nw4r::lyt::MultiArcResourceAccessor accessor_;
    std::tr1::shared_ptr<nw4r::lyt::Layout> layout_;
    std::tr1::shared_ptr<FontMap> fonts_;
    nw4r::lyt::DrawInfo drawInfo_;
    AnimationMap animations_;
    PaneMap panes_;
    nw4r::ut::Rect viewRect_;
    nw4r::math::VEC2 pixelScale_;
    std::tr1::shared_ptr<CAttach> attach_;
    GXCompare depthCompare_;
};

// Receives the errors of all the layouts. Without a handler, CLayout throws them.
void SetLayoutErrorHandler(const CLayout::ErrorHandler& handler);

#endif
