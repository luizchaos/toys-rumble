// First, for the order of the functions
#include "game/world/BWorld.h"

#include "game/world/IGameEnding.h"

#include <list>
#include <string>

#include "game/core/CFiber.h"
#include "game/io/l10n_files.h"
#include "game/script/CPpuEngine.h"
#include "game/session/IGameSession.h"
#include "game/text/Font.h"
#include "game/text/Message.h"
#include "game/ui/CLayout.h"
#include "game/ui/IPauseMenu.h"
#include "game/world/CShadowCamera.h"
#include "game/world/MapDesc.h"
#include "nw4r/ut.h"

namespace {

const wchar_t TITLE_MARK = 0x25C6; // A black diamond, at the start of a line

class CGameEnding : public IGameEnding {
public:
    explicit CGameEnding(const MapDesc& mapDesc) : mapDesc_(&mapDesc), staffState_(STAFF_HIDDEN), lineCount_(0) {}

    void Load(bool background);

    virtual void ShowCongratulations();
    virtual void HideCongratulations();
    virtual void SetStaffText(const wchar_t* text);
    virtual void ShowStaff();
    virtual bool IsStaffOver();
    virtual void HideStaff();
    virtual void ShowNextButton();
    virtual void HideNextButton();
    virtual bool IsNextButtonShown();
    virtual BWorld* GetWorld() const { return world_.get(); }
    virtual const MapDesc& GetMapDesc() const { return *mapDesc_; }
    virtual IPauseMenu* GetPauseMenu() { return pauseMenu_.get(); }
    virtual void Calc();
    virtual void CalcMtx();
    virtual void CalcView();
    virtual void Draw();
    virtual void RunAction();

private:
    enum StaffState {
        STAFF_HIDDEN,
        STAFF_APPEARING,
        STAFF_SCROLLING,
    };

    void ScrollStaff();

    const MapDesc* mapDesc_;
    std::tr1::shared_ptr<BWorld> world_;
    std::tr1::shared_ptr<IPauseMenu> pauseMenu_;
    CLayout congratulations_;
    CLayout::MotionPtr congratulationsMotion_;
    int staffState_;
    CLayout staff_;
    CLayout::MotionPtr staffMotion_;
    int lineCount_; // On the screen
    // For each line of the text, one of these has the text and the other one is empty
    std::list<std::wstring> names_;
    std::list<std::wstring> titles_;
    CLayout next_;
    CLayout::MotionPtr nextMotion_;
};

inline void CGameEnding::ShowCongratulations() {
    congratulationsMotion_ = congratulations_.PlayMotion("normal");
    congratulations_.SetVisible(true);
}

inline void CGameEnding::HideCongratulations() {
    congratulations_.StopMotions();
}

inline void CGameEnding::SetStaffText(const wchar_t* text) {
    const wchar_t* line = text;
    const wchar_t* end = text;
    while (true) {
        if (*end == L'\n' || *end == 0) {
            std::wstring unused;
            if (*line == TITLE_MARK) {
                names_.push_back(L"");
                titles_.push_back(std::wstring(line + 1, end));
            } else {
                names_.push_back(std::wstring(line, end));
                titles_.push_back(L"");
            }
            if (*end == 0) {
                break;
            }
            line = ++end;
        } else {
            ++end;
        }
    }
}

inline void CGameEnding::ShowStaff() {
    staff_.SetVisible(true);
    staffMotion_ = staff_.PlayMotion("in");
    staff_.SetVisible("SCROLL", false);
    staffState_ = STAFF_APPEARING;
}

inline void CGameEnding::HideStaff() {
    staff_.SetVisible(false);
    staffState_ = STAFF_HIDDEN;
}

inline bool CGameEnding::IsStaffOver() {
    return !(staffState_ == STAFF_APPEARING || (staffState_ == STAFF_SCROLLING && !names_.empty()));
}

inline void CGameEnding::ShowNextButton() {
    next_.PlayMotion("begin");
    next_.PlayMotionNext("loop");
    nextMotion_ = next_.PlayMotionNext("end");
    next_.SetVisible(true);
}

inline void CGameEnding::HideNextButton() {
    next_.StopMotions();
}

inline bool CGameEnding::IsNextButtonShown() {
    return next_.IsVisible();
}

inline void CGameEnding::Load(bool background) {
    pauseMenu_ = IPauseMenu::Create(*mapDesc_, true, true);

    BWorld::Desc desc;
    desc.SetDrawType(BWorld::DRAW_OUTLINE);
    desc.SetObjectCapacity(1024);
    desc.SetOutlineCapacity(desc.GetObjectCapacity());
    desc.SetModelCapacity(desc.GetObjectCapacity() + 128);
    desc.SetScnObjCapacity(desc.GetOutlineCapacity() + desc.GetModelCapacity() + 512);
    desc.SetEffectCapacity(desc.GetObjectCapacity());
    desc.SetCaptureEnable(true);
    desc.SetSoundListenerEnable(true);
    world_.reset(new BWorld(desc));

    std::tr1::shared_ptr<CShadowCamera> shadowCamera;
    shadowCamera.reset(new CShadowCamera(4));
    shadowCamera->Setup(512, 512, 1, false);
    world_->AddCamera(shadowCamera, 1);

    std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
    const char* const* endingPaths;
    const char* const* epiloguePaths;
    std::tr1::shared_ptr<FileList> files =
        LoadLocalizedFiles(&endingPaths, "event/ending.arc/event2d.arc", 0, background, NULL);
    congratulations_.Load(endingPaths, "congratulations", fonts, background);
    congratulations_.SetVisible(false);
    staff_.Load(endingPaths, "staff_roll", fonts, background);
    staff_.SetVisible(false);

    // The text of the designer has the number of lines
    nw4r::lyt::TextBox* names = nw4r::ut::DynamicCast<nw4r::lyt::TextBox*>(staff_.FindPane("LINES"));
    lineCount_ = 1;
    for (const wchar_t* character = names->GetText(); *character != 0; character++) {
        if (*character == L'\n') {
            lineCount_++;
        }
    }
    for (int i = 0; i < lineCount_; i++) {
        names_.push_back(std::wstring(L""));
        titles_.push_back(std::wstring(L""));
    }

    files = LoadLocalizedFiles(&epiloguePaths, "event/epilogue.arc/event2d.arc", 0, background, NULL);
    next_.Load(epiloguePaths, "next", fonts, background);
    next_.SetText("TextBox_C_01", GetMessageOrEmpty(0x60115));
    const wchar_t* text = GetMessageOrEmpty(0x60114);
    next_.SetText("TextBox", text);
    next_.SetText("TextBox2", text);
    next_.SetVisible(false);
    int mode = mapDesc_->index.mode;
    next_.SetVisible("HARD", mode == 0);
    next_.SetVisible("VERYHARD", mode == 1);
    next_.SetVisible("THANKYOU", mode == 2);
}

inline void CGameEnding::RunAction() {
    IGameSession::GetInstance()->SetFade(0, -1);
    CFiber::YieldReady();
    RunScript("CGameEnding.pkc", 1, IGameSession::GetInstance()->GetEnvironment());
}

inline void CGameEnding::Draw() {
    world_->Draw();
    congratulations_.Draw();
    staff_.Draw();
    next_.Draw();
}

inline void CGameEnding::CalcView() {
    world_->CalcView();
    pauseMenu_->CalcView();
}

inline void CGameEnding::CalcMtx() {
    world_->CalcMtx();
    pauseMenu_->CalcMtx();
}

// Each motion moves the text by one line. Then it starts again with the next lines.
inline void CGameEnding::ScrollStaff() {
    if (!names_.empty()) {
        names_.pop_front();
        titles_.pop_front();
    }

    staff_.SetVisible("SCROLL", true);
    staffMotion_ = staff_.PlayMotion("scroll", "SCROLL", 0.0f, 1.0f);

    std::list<std::wstring>::iterator name = names_.begin();
    std::list<std::wstring>::iterator title = titles_.begin();
    std::wstring names;
    std::wstring titles;
    int i = 0;
    for (; i < lineCount_ && name != names_.end(); ++i, ++name, ++title) {
        if (i > 0) {
            names += L"\n";
            titles += L"\n";
        }
        names += *name;
        titles += *title;
    }
    for (; i < lineCount_; ++i) {
        if (i > 0) {
            names += L"\n";
            titles += L"\n";
        }
    }
    staff_.SetText("LINES", names.c_str());
    staff_.SetText("TITLES", titles.c_str());
    staffState_ = STAFF_SCROLLING;
}

inline void CGameEnding::Calc() {
    world_->SetOutlineAlpha(255);
    world_->SetOutlineWidth(1);
    world_->Calc();
    staff_.Calc();
    next_.Calc();
    congratulations_.Calc();

    if ((staffState_ == STAFF_APPEARING || staffState_ == STAFF_SCROLLING) && staffMotion_->IsFinished()) {
        ScrollStaff();
    }
    if (nextMotion_ && nextMotion_->IsFinished()) {
        nextMotion_.reset();
        next_.SetVisible(false);
    }
    if (congratulationsMotion_ && congratulationsMotion_->IsFinished()) {
        congratulationsMotion_.reset();
        congratulations_.SetVisible(false);
    }
}

} // namespace

std::tr1::shared_ptr<IGameEnding> IGameEnding::Create(const MapDesc& mapDesc, bool background) {
    std::tr1::shared_ptr<CGameEnding> ending(new CGameEnding(mapDesc));
    ending->Load(background);
    return ending;
}
