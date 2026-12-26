#include "game/ui/IComboDisplay.h"

#include "game/io/l10n_files.h"
#include "game/text/Font.h"
#include "game/text/Format.h"
#include "game/ui/CLayout.h"
#include "game/world/IGameMap.h"

namespace {

class CComboDisplay : public IComboDisplay {
public:
    CComboDisplay() : state_(STATE_HIDDEN), count_(0), framesLeft_(0) {}

    virtual int GetFramesLeft() const { return framesLeft_; }
    virtual void SetFramesLeft(int frames) { framesLeft_ = frames; }
    virtual int GetCount() const { return count_; }
    virtual void SetCount(int count) { count_ = count; }

    virtual void Show() {
        state_ = STATE_BEGIN;
        layout_.SetText("NUMBER", FormatString(L"%d", count_).c_str());
        motion_ = layout_.PlayMotion("begin");
    }

    virtual void Calc() {
        switch (state_) {
            case STATE_BEGIN:
                if (motion_->state_ == CLayout::CMotionProgram::STATE_FINISHED) {
                    motion_.reset();
                    state_ = STATE_VISIBLE;
                    layout_.PlayMotion("loop");
                }
                break;
            case STATE_VISIBLE:
                if (framesLeft_ <= endLength_) {
                    state_ = STATE_END;
                    layout_.PlayMotion("end", sWholeLayout, endLength_ - framesLeft_, 1.0f);
                }
                break;
            case STATE_END:
                if (endLength_ < framesLeft_) {
                    state_ = STATE_VISIBLE;
                    layout_.PlayMotion("loop");
                } else if (framesLeft_ == 0) {
                    state_ = STATE_HIDDEN;
                } else {
                    layout_.PlayMotion("end", sWholeLayout, endLength_ - framesLeft_, 1.0f);
                }
                break;
        }
        layout_.Calc();
    }

    virtual void Draw() {
        if (!GetGameMap()->IsPaused() && state_ != STATE_HIDDEN) {
            layout_.Draw();
        }
    }

    void Load(const std::tr1::shared_ptr<FontMap>& fonts, bool background) {
        layout_.Load(gCommonLayoutPaths, "combo", fonts, background);
        endLength_ = layout_.GetMotionLength("end");
    }

private:
    enum State {
        STATE_HIDDEN,
        STATE_BEGIN,
        STATE_VISIBLE,
        STATE_END, // The motion follows the frames left
    };

    State state_;
    CLayout layout_;
    CLayout::MotionPtr motion_;
    int count_;
    int framesLeft_;
    int endLength_;
};

} // namespace

std::tr1::shared_ptr<IComboDisplay> CreateComboDisplay(bool background) {
    std::tr1::shared_ptr<CComboDisplay> pointer(new CComboDisplay);
    CComboDisplay* display = pointer.get();
    display->Load(GetDefaultFonts(), background);
    return pointer;
}
