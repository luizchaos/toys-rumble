#include "game/ui/IDisconMsg.h"

#include "game/audio/PauseSounds.h"
#include "game/core/CFiber.h"
#include "game/input/Controllers.h"
#include "game/text/Font.h"
#include "game/text/Message.h"
#include "game/ui/CLayout.h"

namespace {

enum Messages {
    MESSAGE_NO_WII_REMOTE = 0x10015,
    MESSAGE_WRONG_EXTENSION = 0x600E8,
    MESSAGE_NO_GAMECUBE = 0x600E9,
    MESSAGE_NO_NUNCHUK = 0x600EA,
    MESSAGE_NO_CLASSIC = 0x600EB,
};

class CDisconMsg : public IDisconMsg {
public:
    CDisconMsg() : disableCount_(0) {}

    virtual bool IsOpen() const;
    virtual void AddDisableCount(int count);
    virtual bool IsEnabled() const;

    virtual void Calc();
    virtual void CalcMtx();
    virtual void CalcView();
    virtual void Draw();

private:
    void Run();

    std::tr1::shared_ptr<CLayout> layout_;
    std::tr1::shared_ptr<CFiber> fiber_;
    int disableCount_;
};

} // namespace

std::tr1::shared_ptr<IDisconMsg> CreateDisconMsg(bool) {
    return std::tr1::shared_ptr<CDisconMsg>(new CDisconMsg);
}

namespace {

inline void CDisconMsg::Draw() {
    if (layout_) {
        layout_->Draw();
    }
}

inline void CDisconMsg::CalcView() {
    if (layout_) {
        layout_->CalcView();
    }
}

inline void CDisconMsg::CalcMtx() {
    if (layout_) {
        layout_->CalcMtx();
    }
}

inline void CDisconMsg::Calc() {
    if (!fiber_) {
        if (Controllers::GetProblem() != Controllers::PROBLEM_NONE && IsEnabled()) {
            fiber_.reset(new CFiber("CDisconMsg", std::tr1::bind(&CDisconMsg::Run, this), 0x8000));
        }
    } else {
        fiber_->Resume();
        if (fiber_->IsFinished()) {
            fiber_.reset();
        }
    }

    if (layout_) {
        layout_->Calc();
    }
}

inline bool CDisconMsg::IsEnabled() const {
    return disableCount_ == 0;
}

inline void CDisconMsg::Run() {
    PauseSounds();

    std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
    layout_.reset(new CLayout);
    layout_->Load("5:/game2d.arc", "disconmsg", fonts, true);
    layout_->SetVisible(false);
    layout_->SetVisible("PROMPT", false);
    layout_->PlayMotion("loop", "PROMPT", 0.0f, 1.0f);
    CFiber::YieldReady();

    while (true) {
        int problem = Controllers::GetProblem();
        if (problem == Controllers::PROBLEM_NONE) {
            break;
        }

        layout_->SetVisible(true);

        int message;
        switch (problem) {
        case Controllers::PROBLEM_NO_GAMECUBE:
            message = MESSAGE_NO_GAMECUBE;
            break;
        case Controllers::PROBLEM_NO_NUNCHUK:
            message = MESSAGE_NO_NUNCHUK;
            break;
        case Controllers::PROBLEM_NO_CLASSIC:
            message = MESSAGE_NO_CLASSIC;
            break;
        case Controllers::PROBLEM_WRONG_EXTENSION:
            message = MESSAGE_WRONG_EXTENSION;
            break;
        default:
            message = MESSAGE_NO_WII_REMOTE;
            break;
        }
        layout_->SetText("TEXT", GetMessageOrEmpty(message));
        layout_->PlayMotion("begin");
        layout_->PlayMotionNext("loop");

        while (problem == Controllers::GetProblem()) {
            CFiber::Yield();
        }
        for (int i = 0; i < 60; ++i) {
            CFiber::Yield();
        }
        layout_->PlayMotion("end")->Wait();
    }

    layout_.reset();
    ResumeSounds();
}

inline void CDisconMsg::AddDisableCount(int count) {
    disableCount_ += count;
}

inline bool CDisconMsg::IsOpen() const {
    return fiber_;
}

} // namespace
