#include <string>

#include "game/ui/INoticeDisplay.h"

#include <functional>
#include <math.h>

#include "game/audio/Sound.h"
#include "game/core/CFiber.h"
#include "game/input/Controllers.h"
#include "game/io/CFileData.h"
#include "game/io/SaveData.h"
#include "game/io/l10n_files.h"
#include "game/session/CBattleRoyalBox.h"
#include "game/session/IGameSession.h"
#include "game/text/ArgumentFormatter.h"
#include "game/text/Font.h"
#include "game/text/Format.h"
#include "game/text/Message.h"
#include "game/ui/CLayout.h"
#include "game/ui/IUIInput.h"
#include "game/world/IGameMap.h"
#include "game/world/MapDesc.h"
#include "game/world/MapIndex.h"
#include "game/world/StageDesc.h"
#include "nw4r/lyt.h"

enum {
    SOUND_COUNT = 91,
    SOUND_NOTICE = 92,
    SOUND_FIGHT = 814,
};

enum { MODE_EXTRA = 2 };

enum {
    STAGE_LOBBY = 0,
    STAGE_BATTLE_ROYAL = 7,
};

// The rank, or the round of the battle royal
std::wstring GetRankText(MapIndex index) {
    std::wstring text;
    if (index.mode == MODE_EXTRA) {
        if (IsBattleRoyalMap(index)) {
            NIntl::basic_formatter<wchar_t> formatter(GetMessageOrEmpty(0x600E7));
            int round = GetSaveSlot(-1)->data_.extraBattleRoyalRound;
            int half = IsFirstBattleRoyalMap(index) ? 1 : 2;
            formatter.SetNextFormat(L"%d") % round;
            formatter.SetNextFormat(L"%d") % half;
            text = formatter.c_str();
        } else {
            text = GetMessageOrEmpty(0x60002);
        }
    } else {
        text = GetMessageOrEmpty(gStageRanks[index.area].message);
    }
    return text;
}

// Yields the fiber until the start or the end of the motion, or until a player presses the button to skip it
void WaitOrSkip(CLayout::MotionPtr motion, bool waitsForEnd) {
    while (true) {
        IUIInput* input = Controllers::GetMenuInput();
        if (input != NULL && input->IsConnected() && (input->GetPressed() & BUTTON_2)) {
            return;
        }
        if (motion && ((waitsForEnd && motion->IsFinished(true)) || (!waitsForEnd && motion->HasStarted()))) {
            return;
        }
        CFiber::Yield();
    }
}

void WaitStartOrSkip(CLayout::MotionPtr motion) {
    WaitOrSkip(motion, false);
}

namespace {

enum Kind {
    KIND_OF_MAP = 0, // Chooses between the others
    KIND_START_STAGE = 1,
    KIND_START_MAP = 2,
    KIND_CLEAR = 3,
    KIND_FIGHT = 4,
    KIND_LOSE = 5,
    KIND_WIN = 6,
    KIND_WIN_MONEY = 7,
    KIND_WIN_TIME_AND_MONEY = 8,
    KIND_TIME_UP = 9,
    KIND_NONE = 10,
};

enum { STACK_SIZE = 0x8000 };

// One notice. Its fiber ends with it.
class BNoticeDisplayImpl : public ICalcDraw {
public:
    virtual ~BNoticeDisplayImpl() {}
    virtual void Calc() {
        fiber_.Resume();
        layout_.Calc();
    }
    virtual void Draw() {
        layout_.Draw();
    }
    virtual int GetKind() const = 0;
    virtual void Close() = 0;

    bool IsFinished() const { return fiber_.IsFinished(); }

protected:
    CLayout layout_;
    CFiber fiber_;
};

class CLose : public BNoticeDisplayImpl {
public:
    inline CLose(int kind);
    virtual int GetKind() const { return kind_; }
    virtual void Close() { isClosing_ = 1; }

    inline bool Init();

private:
    inline bool Load();
    inline void Run();

    int isClosing_;
    int kind_;
};

// The count before a battle royal
class CFight : public BNoticeDisplayImpl {
public:
    inline CFight(int kind);
    virtual int GetKind() const { return kind_; }
    virtual void Close() {}

    inline bool Init();

private:
    inline bool Load();
    inline void Run();

    int kind_;
};

// The notices with the picture of the stage
class BOther : public BNoticeDisplayImpl {
public:
    BOther(int kind) : kind_(kind) {}
    virtual ~BOther() {}
    virtual int GetKind() const { return kind_; }

protected:
    inline bool LoadStage();

    int kind_;
    CLayout stageLayout_; // Only to copy its picture and its colors
    int enemyCount_;
};

class CSimpleText : public BOther {
public:
    inline CSimpleText(int kind);
    virtual void Close() { isClosing_ = 1; }
    virtual void Calc() {
        BNoticeDisplayImpl::Calc();
        frame_++;
        if (startFrame_ > 0 && startFrame_ == frame_ && !hasStarted_) {
            GetGameMap()->SetPaused(false);
            hasStarted_ = true;
        }
    }

    inline bool Init();

private:
    bool LoadText();
    inline bool Load();
    inline void Run();

    int isClosing_;
    int startFrame_; // When the game starts, or -1
    int frame_;
    bool hasStarted_;
};

class CYouWin : public BOther {
public:
    inline CYouWin(int kind, int money, float seconds);
    virtual void Close() {}
    virtual void Calc() {
        BNoticeDisplayImpl::Calc();
        moneyLayout_.Calc();
        timeLayout_.Calc();
    }
    virtual void Draw() {
        BNoticeDisplayImpl::Draw();
        moneyLayout_.Draw();
        timeLayout_.Draw();
    }

    inline bool Init();

private:
    inline bool Load();
    inline void Run();

    int money_;
    float seconds_;
    CLayout timeLayout_;
    CLayout moneyLayout_;
};

class CNoticeDisplay : public INoticeDisplay {
public:
    CNoticeDisplay() : money_(0), seconds_(0.0f) {}
    virtual bool IsShown() const { return impl_.get() != NULL; }
    virtual inline void Show(int kind);
    virtual void Close() {
        if (impl_) {
            impl_->Close();
        }
    }
    virtual void AddEnemy(const PiiSpeciesData*, int) {}
    virtual void SetMoney(int money) { money_ = money; }
    virtual void SetTime(float seconds) { seconds_ = seconds; }
    virtual int GetKind() const {
        if (impl_) {
            return impl_->GetKind();
        }
        return KIND_NONE;
    }

    virtual void Calc() {
        if (impl_) {
            impl_->Calc();
            if (impl_->IsFinished()) {
                impl_.reset();
            }
        }
    }
    virtual void CalcMtx() {
        if (impl_) {
            impl_->CalcMtx();
        }
    }
    virtual void CalcView() {
        if (impl_) {
            impl_->CalcView();
        }
    }
    virtual void Draw() {
        if (impl_) {
            impl_->Draw();
        }
    }

private:
    std::tr1::shared_ptr<BNoticeDisplayImpl> impl_;
    int money_;
    float seconds_;
};

} // namespace

std::tr1::shared_ptr<INoticeDisplay> CreateNoticeDisplay(int) {
    std::tr1::shared_ptr<CNoticeDisplay> display(new CNoticeDisplay);
    return display;
}

namespace {

#pragma dont_inline on
inline void CNoticeDisplay::Show(int kind) {
    const MapDesc& mapDesc = GetGameMap()->GetMapDesc();
    if (kind == KIND_OF_MAP) {
        MapIndex index = mapDesc.index;
        switch (index.stage) {
            case STAGE_LOBBY:
                kind = KIND_NONE;
                break;
            case STAGE_BATTLE_ROYAL:
                if (IsBattleRoyalMap(index)) {
                    kind = KIND_FIGHT;
                } else {
                    kind = KIND_NONE;
                }
                break;
            default:
                kind = KIND_START_MAP;
                if (index.map <= 1) {
                    kind = KIND_START_STAGE;
                }
                break;
        }
    }

    if (kind == KIND_NONE) {
        GetGameMap()->SetPaused(false);
        Close();
        return;
    }
    if (impl_) {
        if (kind == impl_->GetKind()) {
            return;
        }
        impl_.reset();
    }
    GetGameMap()->SetPaused(true);
    switch (kind) {
        case KIND_START_STAGE:
        case KIND_START_MAP:
        case KIND_CLEAR: {
            std::tr1::shared_ptr<CSimpleText> notice(new CSimpleText(kind));
            if (notice->Init()) {
                impl_ = notice;
            }
            break;
        }
        case KIND_FIGHT: {
            std::tr1::shared_ptr<CFight> notice(new CFight(kind));
            if (notice->Init()) {
                impl_ = notice;
            }
            break;
        }
        case KIND_TIME_UP:
        case KIND_LOSE: {
            std::tr1::shared_ptr<CLose> notice(new CLose(kind));
            if (notice->Init()) {
                impl_ = notice;
            }
            break;
        }
        case KIND_WIN:
        case KIND_WIN_MONEY:
        case KIND_WIN_TIME_AND_MONEY: {
            std::tr1::shared_ptr<CYouWin> notice(new CYouWin(kind, money_, seconds_));
            if (notice->Init()) {
                impl_ = notice;
            }
            break;
        }
    }
    if (!impl_) {
        GetGameMap()->SetPaused(false);
    }
}
#pragma dont_inline reset

inline CSimpleText::CSimpleText(int kind)
    : BOther(kind), isClosing_(0), startFrame_(-1), frame_(0), hasStarted_(false) {}

inline bool BOther::LoadStage() {
    const MapDesc& mapDesc = GetGameMap()->GetMapDesc();
    std::string archive =
        FormatString("5:/stage/%s/common.arc/stage2d.arc", gStageAreas[mapDesc.index.stage].name);
    std::tr1::shared_ptr<CFileData> file = LoadResourceFile((archive + "/arc/blyt/notice.brlyt").c_str(), 0, false);
    if (!file || !file->IsLoaded()) {
        return false;
    }

    std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
    layout_.Load(gCommonLayoutPaths, "notice", fonts, false);
    stageLayout_.Load(archive.c_str(), "notice", fonts, false);
    layout_.SetVisible("AREA", false);
    layout_.SetVisible("STAGE", false);
    layout_.SetVisible("ENEMY", false);
    layout_.SetVisible("START", false);
    layout_.SetVisible("CLEAR", false);
    layout_.SetVisible("YOUWIN", false);
    layout_.SetText("AREA", GetMessageOrEmpty(gStageAreas[mapDesc.index.stage].message));
    layout_.SetText("STAGE", GetRankText(mapDesc.index).c_str());

    const nw4r::lyt::Material* stageMaterial = stageLayout_.FindPane("BAR_AREA")->GetMaterial();
    const nw4r::lyt::TexMap* stagePicture = stageMaterial->GetTexMapAry();
    nw4r::lyt::TexMap* picture = layout_.FindPane("BAR_AREA")->GetMaterial()->GetTexMapAry();
    *picture = *stagePicture;

    static const char* areaPanes[] = {
        "AREA_nw", "AREA_n", "AREA_ne", "AREA_w", "AREA_c", "AREA_e", "AREA_sw", "AREA_s", "AREA_se",
    };
    for (int i = 0; i < 9; i++) {
        nw4r::lyt::Pane* stagePane = stageLayout_.FindPane(areaPanes[i]);
        nw4r::lyt::Pane* pane = layout_.FindPane(areaPanes[i]);
        if (stagePane != NULL && pane != NULL) {
            nw4r::lyt::TextBox* stageText = nw4r::ut::DynamicCast<nw4r::lyt::TextBox*>(stagePane);
            nw4r::lyt::TextBox* text = nw4r::ut::DynamicCast<nw4r::lyt::TextBox*>(pane);
            if (stageText != NULL && text != NULL) {
                text->SetTextColor(0, stageText->GetTextColor(0));
                text->SetTextColor(1, stageText->GetTextColor(1));
            }
        }
    }

    enemyCount_ = 0;
    nw4r::lyt::Pane* pane;
    do {
        pane = layout_.FindPane(FormatString("ENEMY_IMG%d", enemyCount_).c_str());
        if (pane == NULL) {
            break;
        }
        layout_.SetVisible(pane, false);
        enemyCount_++;
    } while (pane != NULL);
    return true;
}

inline bool CSimpleText::LoadText() {
    if (!LoadStage()) {
        return false;
    }
    switch (kind_) {
        case KIND_CLEAR:
            layout_.SetVisible("AREA", true);
            layout_.SetVisible("STAGE", true);
            layout_.SetVisible("CLEAR", true);
            break;
        case KIND_START_STAGE:
            layout_.SetVisible("AREA", true);
            layout_.SetVisible("STAGE", true);
        case KIND_START_MAP:
            startFrame_ = 93;
            break;
    }
    return true;
}

inline bool CSimpleText::Init() {
    return Load();
}

inline void CSimpleText::Run() {
    layout_.PlayMotion("begin");
    layout_.PlayMotionNext("normal");
    CLayout::MotionPtr end = layout_.EnqueueMotion("end");
    CFiber::YieldReady();
    if (kind_ == KIND_CLEAR) {
        PlaySE(SOUND_NOTICE);
    }
    while (true) {
        if (end->IsFinished()) {
            break;
        }
        if (hasStarted_) {
            IUIInput* input = Controllers::GetMenuInput();
            if (input != NULL && input->IsConnected() && input->GetPressed()) {
                isClosing_ = 1;
            }
        }
        if (isClosing_ == 1 && !end->HasStarted()) {
            end = layout_.PlayMotion("end");
        }
        isClosing_ = 0;
        CFiber::Yield();
    }
    if (startFrame_ > 0 && !hasStarted_) {
        GetGameMap()->SetPaused(false);
        hasStarted_ = true;
    }
}

inline CFight::CFight(int kind) : kind_(kind) {}

inline bool CFight::Init() {
    return Load();
}

inline void CFight::Run() {
    CLayout::MotionPtr begin = layout_.PlayMotion("begin");
    CLayout::MotionPtr three = layout_.EnqueueMotion("3");
    CLayout::MotionPtr two = layout_.EnqueueMotion("2");
    CLayout::MotionPtr one = layout_.EnqueueMotion("1");
    CLayout::MotionPtr end = layout_.EnqueueMotion("end");
    CFiber::YieldReady();
    begin->Wait();
    PlaySE(SOUND_COUNT);
    three->Wait();
    PlaySE(SOUND_COUNT);
    two->Wait();
    PlaySE(SOUND_COUNT);
    one->Wait();
    PlaySE(SOUND_FIGHT);
    GetGameMap()->SetPaused(false);
    end->Wait();
}

inline CLose::CLose(int kind) : isClosing_(0), kind_(kind) {}

inline bool CLose::Init() {
    return Load();
}

inline void CLose::Run() {
    layout_.PlayMotion("begin");
    layout_.PlayMotionNext("normal");
    CLayout::MotionPtr end = layout_.EnqueueMotion("end");
    CFiber::YieldReady();
    PlaySE(SOUND_NOTICE);
    while (true) {
        if (end->IsFinished()) {
            break;
        }
        if (isClosing_ == 1 && !end->HasStarted()) {
            end = layout_.PlayMotion("end");
        }
        isClosing_ = 0;
        CFiber::Yield();
    }
    IGameSession::GetInstance()->SetFade(1, 0);
}

inline CYouWin::CYouWin(int kind, int money, float seconds) : BOther(kind), money_(money), seconds_(seconds) {}

inline bool CYouWin::Init() {
    return Load();
}

inline void CYouWin::Run() {
    layout_.PlayMotion("begin", "MISC", 0.0f, 1.0f);
    layout_.PlayMotion("begin", "TEXT", 0.0f, 1.0f);
    layout_.PlayMotionNext("normal", "MISC", 0.0f, 1.0f);
    layout_.PlayMotionNext("normal", "TEXT", 0.0f, 1.0f);
    CLayout::MotionPtr end = layout_.EnqueueMotion("end", "TEXT", 0.0f, 1.0f);
    CFiber::YieldReady();
    PlaySE(SOUND_NOTICE);
    WaitStartOrSkip(end);
    if (!end->HasStarted()) {
        end = layout_.PlayMotion("end", "TEXT", 0.0f, 1.0f);
    }
    end->Wait();

    if (kind_ == KIND_WIN_MONEY || kind_ == KIND_WIN_TIME_AND_MONEY) {
        CFiber::Yield();
        if (kind_ == KIND_WIN_TIME_AND_MONEY) {
            PlaySE(SOUND_NOTICE);
            timeLayout_.SetVisible(true);
            timeLayout_.PlayMotion("begin");
            timeLayout_.PlayMotionNext("normal");
            end = timeLayout_.EnqueueMotion("end");
            WaitStartOrSkip(end);
            if (!end->HasStarted()) {
                end = timeLayout_.PlayMotion("end");
            }
            end->Wait();
            timeLayout_.SetVisible(false);
        }

        PlaySE(SOUND_NOTICE);
        moneyLayout_.SetVisible(true);
        moneyLayout_.PlayMotion("begin")->Wait();
        moneyLayout_.PlayMotionNext("normal");
        nw4r::lyt::TextBox* text = moneyLayout_.SetText("MONEY", FormatString(L"%d", money_).c_str());
        nw4r::ut::Rect rect = text->GetTextDrawRect();
        nw4r::lyt::Pane* center = moneyLayout_.FindPane("MONEY_X_ADJUST");
        center->SetTranslate(nw4r::math::VEC3((rect.right - rect.left) / 2.0f, 0.0f, 0.0f));

        // Counts the money, first the units, then the tens and so on
        int shown = 0;
        int step = 1;
        while (shown < money_) {
            int nextStep = step * 10;
            int target = money_ % nextStep;
            if (target / step == 0 && target + nextStep <= money_) {
                target += nextStep;
            }
            while (shown < target) {
                shown += step;
                std::wstring number = FormatString(L"%d", shown);
                moneyLayout_.SetText("MONEY", number.c_str());
                moneyLayout_.SetText("MONEY_SHADOW", number.c_str());
                CFiber::Yield();
                CFiber::Yield();
                CFiber::Yield();
            }
            step *= 10;
        }
        std::wstring number = FormatString(L"%d", money_);
        moneyLayout_.SetText("MONEY", number.c_str());
        moneyLayout_.SetText("MONEY_SHADOW", number.c_str());
        end = moneyLayout_.EnqueueMotion("end");
        WaitStartOrSkip(end);
        if (!end->HasStarted()) {
            moneyLayout_.PlayMotion("end");
        }
    }

    IGameSession::GetInstance()->SetFade(1, -1);
    layout_.PlayMotion("end", "MISC", 0.0f, 1.0f)->Wait();
    while (IGameSession::GetInstance()->GetFadeFrames()) {
        CFiber::Yield();
    }
}

inline bool CLose::Load() {
    std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
    layout_.Load(gCommonLayoutPaths, kind_ == KIND_TIME_UP ? "timeup" : "lose", fonts, false);
    fiber_.Start(std::tr1::bind(&CLose::Run, this), STACK_SIZE);
    return true;
}

inline bool CFight::Load() {
    const char* const* paths;
    std::tr1::shared_ptr<FileList> files = LoadLocalizedFiles(&paths, "event/br_count.arc/event2d.arc", 0, false, NULL);
    const MapDesc& mapDesc = GetGameMap()->GetMapDesc();
    std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
    layout_.Load(paths, "beginning_count", fonts, false);
    layout_.SetText("AREA", GetMessageOrEmpty(gStageAreas[mapDesc.index.stage].message));
    layout_.SetText("GRADE", GetRankText(mapDesc.index).c_str());
    fiber_.Start(std::tr1::bind(&CFight::Run, this), STACK_SIZE);
    return true;
}

inline bool CSimpleText::Load() {
    if (!LoadText()) {
        return false;
    }
    fiber_.Start(std::tr1::bind(&CSimpleText::Run, this), STACK_SIZE);
    return true;
}

inline bool CYouWin::Load() {
    const char* const* paths;
    int minutes;
    int seconds;
    int hundredths;
    if (!LoadStage()) {
        return false;
    }
    std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
    std::tr1::shared_ptr<FileList> files = LoadLocalizedFiles(&paths, "event/br_end.arc/event2d.arc", 0, false, NULL);
    timeLayout_.Load(paths, "clear_time", fonts, false);

    std::wstring time;
    int total = ceilf(100.0f * seconds_);
    minutes = total / 100 / 60;
    seconds = total / 100 % 60;
    hundredths = total % 100;
    {
        NIntl::basic_formatter<wchar_t> formatter(GetMessageOrEmpty(0x600E4));
        formatter.SetNextFormat(L"%d") % minutes;
        formatter.SetNextFormat(L"%02d") % seconds;
        formatter.SetNextFormat(L"%02d") % hundredths;
        time = formatter.c_str();
    }
    timeLayout_.SetText("CLEARTIME", GetMessageOrEmpty(0x600E3));
    timeLayout_.SetText("TIME", time.c_str());
    timeLayout_.SetText("TIME_SHADOW", time.c_str());
    timeLayout_.SetText("NEWRECORD", GetMessageOrEmpty(0x600E5));

    const MapDesc& mapDesc = GetGameMap()->GetMapDesc();
    bool isLast;
    int mode = mapDesc.index.mode;
    int area = mapDesc.index.area;
    if (mode == MODE_EXTRA) {
        area = GetSaveSlot(-1)->data_.extraBattleRoyalRound;
    }
    bool isRecord = false;
    isLast = true;
    if (mode == MODE_EXTRA) {
        MapIndex index = mapDesc.index;
        if (IsFirstBattleRoyalMap(index)) {
            isLast = false;
        }
    }
    if (isLast) {
        std::tr1::shared_ptr<CBattleRoyalData> data =
            IGameSession::GetInstance()->GetBattleRoyalBox()->GetData(mode, area);
        isRecord = data->UpdateBestTime(seconds_);
    }
    timeLayout_.SetVisible("NEWRECORD", isRecord);

    moneyLayout_.Load(paths, "prize", fonts, false);
    moneyLayout_.SetText("PRIZE", GetMessageOrEmpty(0x600E6));
    moneyLayout_.SetText("MONEY", L"");
    moneyLayout_.SetText("MONEY_SHADOW", L"");

    layout_.SetVisible("AREA", true);
    layout_.SetVisible("STAGE", true);
    layout_.SetVisible("YOUWIN", true);
    timeLayout_.SetVisible(false);
    moneyLayout_.SetVisible(false);
    fiber_.Start(std::tr1::bind(&CYouWin::Run, this), STACK_SIZE);
    return true;
}

} // namespace
