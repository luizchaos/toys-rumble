// First, for the order of the data
#include <string>

#include "game/session/ITitleSession.h"

#include <memory>
#include <vector>

#include "game/audio/Sound.h"
#include "game/core/CFiber.h"
#include "game/input/CControllerComposition.h"
#include "game/input/Controllers.h"
#include "game/io/ISaveManager.h"
#include "game/io/SaveData.h"
#include "game/io/l10n_files.h"
#include "game/text/ArgumentFormatter.h"
#include "game/text/Font.h"
#include "game/text/Message.h"
#include "game/ui/BUILayout.h"
#include "game/ui/CUIManager.h"
#include "game/ui/IDlgMsgWin.h"
#include "game/ui/IUIInput.h"
#include "revolution/net.h"
#include "revolution/os.h"

template <typename A> std::wstring FormatText(const wchar_t* format, const A& first);

namespace {

enum Screen {
    SCREEN_TITLE,
    SCREEN_NEW_GAME,
    SCREEN_CONTINUE,
    SCREEN_DIFFICULTY,
    SCREEN_OPTIONS,
    SCREEN_RUMBLE,
    SCREEN_DELETE,
    SCREEN_COUNT,
    SCREEN_NONE = SCREEN_COUNT,
};

const int CHOICE_COUNT = 4;
const int CHOICE_BACK = 3; // In all the screens but the title
const int SLOT_COUNT = 3;

const u32 BGM_TITLE = 624;

enum {
    SOUND_ACCEPT = 9,
    SOUND_OPEN = 40,
    SOUND_CLOSE = 41,
    SOUND_MOVE = 84,
    SOUND_CANCEL = 90,
};

enum {
    MESSAGE_FIRST_SPECIES = 0x30000,
    MESSAGE_EMPTY_SLOT = 0x600D2,
    MESSAGE_NEW_GAME = 0x600D4,
    MESSAGE_CONTINUE = 0x600D5,
    MESSAGE_FIRST_SLOT = 0x600DD,
    MESSAGE_CONFIRM_DELETE = 0x600E0,
    MESSAGE_CONFIRM_DELETE_AGAIN = 0x600E1,
};

struct ScreenText {
    int screen;
    const char* paneName;
    int message;
    const wchar_t* text; // Without the message
};

const char* sChoicePanes[CHOICE_COUNT] = {"BUTTON_01", "BUTTON_02", "BUTTON_03", "BUTTON_BACK"};
const char* sSlotPanes[SLOT_COUNT] = {"TEXT_1D", "TEXT_2D", "TEXT_3D"};
const char* sScreenLayouts[SCREEN_COUNT] = {
    "title_main", "title_tuduki", "title_tuduki", "title_difficulty", "option_main", "option_vibration", "option_delete",
};

// The names of the areas
const int sAreaMessages[5] = {0x60003, 0x60004, 0x60005, 0x60006, 0x60007};
const int sModeAreaMessages[3][5] = {
    {0, 0x6000C, 0x6000D, 0x6000E, 0x6000F},
    {0, 0x60010, 0x60011, 0x60012, 0x60013},
    {0, 0x60002, 0, 0, 0},
};

const int SCREEN_TEXT_COUNT = 35;
const ScreenText sScreenTexts[SCREEN_TEXT_COUNT] = {
    {SCREEN_TITLE, "TEXT_01", 0x600D4, L"はじめから"},
    {SCREEN_TITLE, "TEXT_02", 0x600D5, L"つづきから"},
    {SCREEN_TITLE, "TEXT_03", 0x600D6, L"オプション"},
    {SCREEN_NEW_GAME, "TEXT_01", 0x600DD, L"セーブデータ A"},
    {SCREEN_NEW_GAME, "TEXT_05", 0x600DD, L"セーブデータ A"},
    {SCREEN_NEW_GAME, "TEXT_02", 0x600DE, L"セーブデータ B"},
    {SCREEN_NEW_GAME, "TEXT_04", 0x600DE, L"セーブデータ B"},
    {SCREEN_NEW_GAME, "TEXT_00", 0x600DF, L"セーブデータ C"},
    {SCREEN_NEW_GAME, "TEXT_03", 0x600DF, L"セーブデータ C"},
    {SCREEN_CONTINUE, "TEXT_01", 0x600DD, L"セーブデータ A"},
    {SCREEN_CONTINUE, "TEXT_05", 0x600DD, L"セーブデータ A"},
    {SCREEN_CONTINUE, "TEXT_02", 0x600DE, L"セーブデータ B"},
    {SCREEN_CONTINUE, "TEXT_04", 0x600DE, L"セーブデータ B"},
    {SCREEN_CONTINUE, "TEXT_00", 0x600DF, L"セーブデータ C"},
    {SCREEN_CONTINUE, "TEXT_03", 0x600DF, L"セーブデータ C"},
    {SCREEN_DIFFICULTY, "title", 0x600D5, L"つづきから"},
    {SCREEN_DIFFICULTY, "title_00", 0x600DC, L"モード"},
    {SCREEN_DIFFICULTY, "TEXT_01", 0x60000, L"ノーマル"},
    {SCREEN_DIFFICULTY, "TEXT_02", 0x60001, L"アナザー"},
    {SCREEN_DIFFICULTY, "TEXT_03", 0x60002, L"エクストラ"},
    {SCREEN_OPTIONS, "title_00", 0x600D6, L"オプション"},
    {SCREEN_OPTIONS, "TEXT_01", 0x600D7, L"しんどうの せってい"},
    {SCREEN_OPTIONS, "TEXT_02", 0x600DB, L"セーブデータの さくじょ"},
    {SCREEN_RUMBLE, "title", 0x600D6, L"オプション"},
    {SCREEN_RUMBLE, "title_00", 0x600D8, L"ゲームキューブコントローラの\nしんどう"},
    {SCREEN_RUMBLE, "TEXT_01", 0x600D9, L"ON"},
    {SCREEN_RUMBLE, "TEXT_02", 0x600DA, L"OFF"},
    {SCREEN_DELETE, "title", 0x600D6, L"オプション"},
    {SCREEN_DELETE, "title_00", 0x600DB, L"セーブデータの さくじょ"},
    {SCREEN_DELETE, "TEXT_01", 0x600DD, L"セーブデータ A"},
    {SCREEN_DELETE, "TEXT_05", 0x600DD, L"セーブデータ A"},
    {SCREEN_DELETE, "TEXT_02", 0x600DE, L"セーブデータ B"},
    {SCREEN_DELETE, "TEXT_04", 0x600DE, L"セーブデータ B"},
    {SCREEN_DELETE, "TEXT_00", 0x600DF, L"セーブデータ C"},
    {SCREEN_DELETE, "TEXT_03", 0x600DF, L"セーブデータ C"},
};

class CTitleSession : public ITitleSession {
public:
    CTitleSession() : manager_(new CUIManager), msgWin_(IDlgMsgWin::Create(false, true)) {}

    virtual void Calc();
    virtual void CalcMtx();
    virtual void CalcView();
    virtual void Draw();
    virtual void Run();

private:
    bool ReadSlots(); // Returns if there is a saved game
    void ReadConsoleID();
    void Save();
    bool IsFinished();

    std::tr1::shared_ptr<CUIManager> manager_;
    std::tr1::shared_ptr<BUILayout> layouts_[SCREEN_COUNT];
    std::tr1::shared_ptr<IDlgMsgWin> msgWin_;
    std::tr1::shared_ptr<ISaveManager> saveManager_;
    std::wstring slotTexts_[SLOT_COUNT];
    bool isEnabled_[SCREEN_COUNT][CHOICE_COUNT];
    int usedSlotCount_;
    int lastSlot_; // The one of the last game
    int firstEmptySlot_;
    int firstUsedSlot_;
};

} // namespace

std::tr1::shared_ptr<ITitleSession> ITitleSession::Create() {
    std::tr1::shared_ptr<ITitleSession> session(new CTitleSession);
    return session;
}

namespace {

void CTitleSession::Draw() {
    manager_->Draw();
    msgWin_->Draw();
}

void CTitleSession::CalcView() {
    manager_->CalcView();
    msgWin_->CalcView();
}

void CTitleSession::CalcMtx() {
    manager_->CalcMtx();
    msgWin_->CalcMtx();
}

void CTitleSession::Calc() {
    manager_->Calc();
    msgWin_->Calc();
}

// The original compiler did not expand calls here
#pragma dont_inline on
inline void CTitleSession::Run() {
    const char* const* paths;
    std::tr1::shared_ptr<FileList> files = LoadLocalizedFiles(&paths, "title2d.arc", 0, true, NULL);
    std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
    for (int i = 0; i < SCREEN_COUNT; ++i) {
        layouts_[i].reset(new BUILayout);
        layouts_[i]->Load(paths, sScreenLayouts[i], fonts, true);
        layouts_[i]->GetLayout()->SetVisible(false);
        manager_->AddChild(layouts_[i]);
    }
    for (int i = 0; i < SCREEN_TEXT_COUNT; ++i) {
        layouts_[sScreenTexts[i].screen]->GetLayout()->SetText(
            sScreenTexts[i].paneName, GetMessageText(sScreenTexts[i].message, sScreenTexts[i].text));
    }
    CFiber::YieldReady();

    std::vector<IController*> controllers;
    controllers.push_back(Controllers::Get(IController::TYPE_WII_REMOTE, 0));
    Controllers::GetActive()->SetControllers(controllers);

    int choice = ReadSlots();
    CLayout* layout = NULL;
    int screen = SCREEN_TITLE;
    int shownScreen = SCREEN_NONE;
    int shownChoice = -1;
    ChangeBGM(BGM_TITLE);

    while (!IsFinished()) {
        if ((choice != shownChoice || screen != shownScreen) && shownChoice != -1) {
            layout->PlayMotion("hover_normal", sChoicePanes[shownChoice], 0.0f, 1.0f);
        }

        CLayout::MotionPtr motion;
        if (screen != shownScreen) {
            if (shownScreen != SCREEN_NONE) {
                if (shownScreen != SCREEN_TITLE) {
                    PlaySE(SOUND_CLOSE);
                }
                layout->PlayMotion("end")->Wait();
                layout->SetVisible(false);
            }
            shownScreen = screen;
            if (screen != SCREEN_TITLE) {
                PlaySE(SOUND_OPEN);
            }
            layout = layouts_[screen]->GetLayout();
            layout->SetVisible(true);
            motion = layout->PlayMotion("begin");
            switch (screen) {
            case SCREEN_TITLE:
                layout->PlayMotionNext("title_loop", "TITLE", 0.0f, 1.0f);
                break;
            case SCREEN_NEW_GAME:
                layout->SetText("title", GetMessageOrEmpty(MESSAGE_NEW_GAME, L"はじめから"));
                break;
            case SCREEN_CONTINUE:
                layout->SetText("title", GetMessageOrEmpty(MESSAGE_CONTINUE, L"つづきから"));
                break;
            case SCREEN_RUMBLE:
                layout->SetVisible(GetSavedOption() ? "off" : "on", true);
                layout->SetVisible(GetSavedOption() ? "on" : "off", false);
                break;
            }
            shownChoice = -1;
        }

        if (choice != shownChoice) {
            shownChoice = choice;
            layout->PlayMotionNext("normal_hover", sChoicePanes[choice], 0.0f, 1.0f)->Wait();
            layout->EnqueueMotion("hover", sChoicePanes[choice], 0.0f, 1.0f);
        }
        if (motion) {
            motion->Wait();
        }

        IUIInput* input = Controllers::GetMenuInput();
        bool isConnected = false;
        if (input != NULL && input->IsConnected()) {
            isConnected = true;
        }
        u32 pressed;
        if (isConnected) {
            pressed = input->GetPressed();
        } else {
            pressed = 0;
        }

        int step = 0;
        if (shownScreen != SCREEN_RUMBLE) {
            if (pressed & BUTTON_UP) {
                step = CHOICE_COUNT - 1;
            }
            if (pressed & BUTTON_DOWN) {
                step = 1;
            }
        } else if ((pressed & BUTTON_LEFT) || (pressed & BUTTON_RIGHT)) {
            switch (shownChoice) {
            case 0:
                choice = 1;
                break;
            case 1:
                choice = 0;
                break;
            }
        } else if ((pressed & BUTTON_UP) || (pressed & BUTTON_DOWN)) {
            if (shownChoice != CHOICE_BACK) {
                choice = CHOICE_BACK;
            } else {
                choice = GetSavedOption() != 0;
            }
        }
        if (step != 0) {
            do {
                choice = (choice + step) % CHOICE_COUNT;
            } while (!isEnabled_[shownScreen][choice]);
        }
        if (shownChoice != choice) {
            PlaySE(SOUND_MOVE);
        }

        if ((pressed & BUTTON_1) && shownScreen != SCREEN_TITLE) {
            PlaySE(SOUND_CANCEL);
            switch (shownScreen) {
            case SCREEN_NEW_GAME:
                screen = SCREEN_TITLE;
                choice = 0;
                break;
            case SCREEN_CONTINUE:
                screen = SCREEN_TITLE;
                choice = 1;
                break;
            case SCREEN_DIFFICULTY:
                choice = lastSlot_;
                screen = SCREEN_CONTINUE;
                break;
            case SCREEN_OPTIONS:
                screen = SCREEN_TITLE;
                choice = 2;
                break;
            case SCREEN_RUMBLE:
                screen = SCREEN_OPTIONS;
                choice = 0;
                break;
            case SCREEN_DELETE:
                screen = SCREEN_OPTIONS;
                choice = 1;
                break;
            }
        } else if (pressed & BUTTON_2) {
            if (shownChoice != CHOICE_BACK) {
                PlaySE(SOUND_ACCEPT);
            } else {
                PlaySE(SOUND_CANCEL);
            }
            layout->PlayMotion("pressed", sChoicePanes[shownChoice], 0.0f, 1.0f)->Wait();

            switch (shownScreen) {
            case SCREEN_TITLE:
                switch (shownChoice) {
                case 0:
                    choice = firstEmptySlot_;
                    screen = SCREEN_NEW_GAME;
                    break;
                case 1:
                    choice = lastSlot_;
                    screen = SCREEN_CONTINUE;
                    break;
                case 2:
                    screen = SCREEN_OPTIONS;
                    choice = 0;
                    break;
                }
                break;

            case SCREEN_NEW_GAME:
                if (shownChoice < SLOT_COUNT) {
                    SetSlotIndex(shownChoice);
                    ReadConsoleID();
                    return;
                }
                screen = SCREEN_TITLE;
                choice = 0;
                break;

            case SCREEN_CONTINUE:
                if (shownChoice < SLOT_COUNT) {
                    lastSlot_ = shownChoice;
                    int lastMode = GetSaveSlot(shownChoice)->data_.collectionLevel;
                    if (lastMode > 0) {
                        screen = SCREEN_DIFFICULTY;
                        choice = GetSaveSlot(shownChoice)->data_.mode;
                        for (int i = 0; i < SLOT_COUNT; ++i) {
                            isEnabled_[SCREEN_DIFFICULTY][i] = i <= lastMode;
                            layouts_[SCREEN_DIFFICULTY]->GetLayout()->SetVisible(sChoicePanes[i],
                                                                                 isEnabled_[SCREEN_DIFFICULTY][i]);
                        }
                        break;
                    }
                    shownChoice = 0;
                    goto start_game;
                } else {
                    screen = SCREEN_TITLE;
                    choice = 1;
                    break;
                }

            case SCREEN_DIFFICULTY:
                if (shownChoice >= SLOT_COUNT) {
                    choice = lastSlot_;
                    screen = SCREEN_CONTINUE;
                    break;
                }
            start_game:
                SetSlotIndex(lastSlot_);
                if (shownChoice != GetSaveSlot(-1)->data_.mode) {
                    s8 area = 1;
                    switch (shownChoice) {
                    case 0:
                        area = GetSaveSlot(-1)->data_.normalArea;
                        break;
                    case 1:
                        area = GetSaveSlot(-1)->data_.extraArea;
                        break;
                    }
                    if (area == 0) {
                        area = 1;
                    }
                    GetSaveSlot(-1)->data_.area = area;
                    GetSaveSlot(-1)->data_.mode = shownChoice;
                }
                return;

            case SCREEN_OPTIONS:
                switch (shownChoice) {
                case 0:
                    screen = SCREEN_RUMBLE;
                    choice = GetSavedOption() != 0;
                    break;
                case 1:
                    choice = firstUsedSlot_;
                    screen = SCREEN_DELETE;
                    break;
                default:
                    screen = SCREEN_TITLE;
                    choice = 2;
                    break;
                }
                break;

            case SCREEN_RUMBLE:
                if (static_cast<u32>(shownChoice) <= 1) {
                    if (shownChoice != GetSavedOption()) {
                        SetSavedOption(shownChoice == 1);
                        layout->SetVisible(GetSavedOption() ? "off" : "on", true);
                        layout->SetVisible(GetSavedOption() ? "on" : "off", false);
                        Save();
                    }
                } else {
                    screen = SCREEN_OPTIONS;
                    choice = 0;
                }
                break;

            case SCREEN_DELETE:
                if (shownChoice < SLOT_COUNT) {
                    msgWin_->SetDefaultAnswer(false);
                    if (msgWin_->Ask(FormatText(GetMessageOrEmpty(MESSAGE_CONFIRM_DELETE,
                                                                  L"{1}を さくじょします\nよろしいですか？"),
                                                GetMessageOrEmpty(MESSAGE_FIRST_SLOT + shownChoice, L"セーブデータ A"))
                                         .c_str())) {
                        msgWin_->SetDefaultAnswer(false);
                        if (msgWin_->Ask(GetMessageOrEmpty(
                                MESSAGE_CONFIRM_DELETE_AGAIN,
                                L"さくじょした データは もとに もどりません\nほんとうに さくじょしますか？"))) {
                            ResetSaveSlot(shownChoice);
                            Save();
                            ReadSlots();
                            if (usedSlotCount_ == 0) {
                                screen = SCREEN_OPTIONS;
                                choice = 0;
                            } else {
                                choice = firstUsedSlot_;
                            }
                        }
                    }
                } else {
                    screen = SCREEN_OPTIONS;
                    choice = 1;
                }
                break;
            }
        }
        CFiber::Yield();
    }
}
#pragma dont_inline reset

inline bool CTitleSession::ReadSlots() {
    isEnabled_[0][0] = true;
    isEnabled_[0][1] = true;
    isEnabled_[0][2] = true;
    isEnabled_[0][3] = false;
    for (int i = SCREEN_NEW_GAME; i < SCREEN_COUNT; ++i) {
        isEnabled_[i][0] = true;
        isEnabled_[i][1] = true;
        isEnabled_[i][2] = false;
        isEnabled_[i][3] = true;
    }
    usedSlotCount_ = 0;
    lastSlot_ = -1;
    firstEmptySlot_ = -1;
    firstUsedSlot_ = -1;

    s64 lastTime = 0;
    for (int i = 0; i < SLOT_COUNT; ++i) {
        bool isUsed = GetSaveSlot(i)->data_.time > 0;
        std::wstring text(GetMessageOrEmpty(MESSAGE_EMPTY_SLOT));
        if (isUsed) {
            if (firstUsedSlot_ < 0) {
                firstUsedSlot_ = i;
            }
            s64 time = static_cast<s64>(OS_TIMER_CLOCK) * GetSaveSlot(i)->data_.saveSeconds; // The date of the last save
            if (lastTime < time) {
                lastSlot_ = i;
                lastTime = time;
            }

            OSCalendarTime calendar;
            OSTicksToCalendarTime(time, &calendar);
            std::wstring dateText;
            FormatDate(dateText, calendar.year, calendar.mon + 1, calendar.mday, 0);
            std::wstring timeText;
            FormatTime(timeText, calendar.hour, calendar.min, calendar.sec, 8);
            text = dateText + L" " + timeText;

            int mode = GetSaveSlot(i)->data_.mode;
            int area = GetSaveSlot(i)->data_.area;
            if (GetSaveSlot(i)->data_.collectionLevel > 0) {
                text = text + L" " + GetMessageOrEmpty(sModeAreaMessages[mode][area]);
            } else {
                text = text + L" " + GetMessageOrEmpty(sAreaMessages[area]);
            }
            u16 species = GetSaveSlot(i)->data_.leaderSpecies;
            if (species != 0) {
                text = text + L" " + GetMessageOrEmpty(species + MESSAGE_FIRST_SPECIES - 1);
            }
            ++usedSlotCount_;
        } else if (firstEmptySlot_ < 0) {
            firstEmptySlot_ = i;
        }

        layouts_[SCREEN_NEW_GAME]->GetLayout()->SetText(sSlotPanes[i], text.c_str());
        layouts_[SCREEN_CONTINUE]->GetLayout()->SetText(sSlotPanes[i], text.c_str());
        layouts_[SCREEN_DELETE]->GetLayout()->SetText(sSlotPanes[i], text.c_str());
        isEnabled_[SCREEN_NEW_GAME][i] = !isUsed;
        isEnabled_[SCREEN_CONTINUE][i] = isUsed;
        isEnabled_[SCREEN_DELETE][i] = isUsed;
        slotTexts_[i] = text;
    }

    bool hasGame = true;
    if (usedSlotCount_ == 0) {
        isEnabled_[SCREEN_TITLE][1] = false;
        hasGame = false;
        isEnabled_[SCREEN_OPTIONS][1] = false;
    } else if (usedSlotCount_ == SLOT_COUNT) {
        isEnabled_[SCREEN_TITLE][0] = false;
    }
    for (int i = 0; i < CHOICE_COUNT; ++i) {
        layouts_[SCREEN_TITLE]->GetLayout()->SetVisible(sChoicePanes[i], isEnabled_[SCREEN_TITLE][i]);
        layouts_[SCREEN_OPTIONS]->GetLayout()->SetVisible(sChoicePanes[i], isEnabled_[SCREEN_OPTIONS][i]);
    }
    return hasGame;
}

// The saved game keeps the address of the wireless network of its console
inline void CTitleSession::ReadConsoleID() {
    while (true) {
        s32 result = NETGetWirelessMacAddress(reinterpret_cast<u8*>(&GetSaveSlot(-1)->data_.consoleIDHigh));
        if (result == 0) {
            return;
        }
        if (result != NET_ERROR_BUSY && result != NET_ERROR_NOT_READY) {
            return;
        }
        CFiber::Yield();
    }
}

inline void CTitleSession::Save() {
    if (!saveManager_) {
        saveManager_ = ISaveManager::Create();
    }
    saveManager_->RequestSave();
    while (!saveManager_->IsIdle()) {
        CFiber::Yield();
    }
}

inline bool CTitleSession::IsFinished() {
    return false;
}

} // namespace

template <typename A> std::wstring FormatText(const wchar_t* format, const A& first) {
    NIntl::basic_formatter<wchar_t> formatter(format);
    return (formatter % first).str();
}
