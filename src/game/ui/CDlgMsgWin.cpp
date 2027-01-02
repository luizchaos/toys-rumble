#include "game/ui/IDlgMsgWin.h"

#include <string>
#include <vector>

#include "game/audio/Sound.h"
#include "game/input/Controllers.h"
#include "game/input/IController.h"
#include "game/io/l10n_files.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/text/Font.h"
#include "game/text/Message.h"
#include "game/ui/CColorBtnTagProc.h"
#include "game/ui/CLayout.h"
#include "game/world/IGameMap.h"

#pragma dont_inline on

enum {
    SOUND_NEXT = 8,
    SOUND_YES = 9,
    SOUND_SELECT = 84,
    SOUND_NO = 90,
};

class CDlgMsgWin : public IDlgMsgWin, public std::tr1::enable_shared_from_this<CDlgMsgWin> {
public:
    enum Mode {
        MODE_MESSAGE,
        MODE_QUESTION,
        MODE_CHOICES,
        MODE_FOOTNOTE, // Only the game closes it
    };

    // The help appears at the bottom while the choice is selected
    struct Choice {
        std::wstring label;
        std::wstring help;
    };

    explicit CDlgMsgWin(bool isUpdated) : isUpdated_(isUpdated) {}

    void Load(bool background) {
        std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
        layout_.Load(gCommonLayoutPaths, "dlgmsgwin", fonts, background);
        choices_.reserve(4);
        default_ = 0;
        isOpen_ = false;
        layout_.PlayMotion("off");
        player_ = -1;
    }

    virtual void SetPlayer(int player) { player_ = player; }

    virtual void OpenMessage(const wchar_t* text) {
        mode_ = MODE_MESSAGE;
        isOpen_ = true;
        AddToMap();
        layout_.SetVisible("TEXT_ONLY", true);
        layout_.SetVisible("WITH_IMAGE", false);
        layout_.SetVisible("PROMPT", true);
        layout_.SetVisible("YESNO", false);
        layout_.SetVisible("3ITEMS", false);
        layout_.SetVisible("4ITEMS", false);
        layout_.SetVisible("FOOTNOTE", false);
        CColorBtnTagProc::Attach(layout_.SetText("MESSAGE", text));
        motion_ = layout_.PlayMotion("begin");
        layout_.PlayMotion("loop", layout_.FindPane("PROMPT"), 0.0f, 1.0f);
        layout_.PlayMotion("loop", layout_.FindPane("YES"), 0.0f, 1.0f);
        layout_.PlayMotion("loop", layout_.FindPane("NO"), 0.0f, 1.0f);
    }

    virtual void OpenMessageWithImage(const wchar_t* text, const char* imageName) {
        mode_ = MODE_MESSAGE;
        isOpen_ = true;
        AddToMap();
        layout_.SetVisible("TEXT_ONLY", false);
        layout_.SetVisible("WITH_IMAGE", true);
        layout_.SetVisible("PROMPT", true);
        layout_.SetVisible("YESNO", false);
        layout_.SetVisible("3ITEMS", false);
        layout_.SetVisible("4ITEMS", false);
        layout_.SetVisible("FOOTNOTE", false);
        CColorBtnTagProc::Attach(layout_.SetText("W_IMG_MSG", text));
        layout_.SetImage("IMAGE", imageName, -1);
        motion_ = layout_.PlayMotion("begin");
        layout_.PlayMotion("loop", layout_.FindPane("PROMPT"), 0.0f, 1.0f);
        layout_.PlayMotion("loop", layout_.FindPane("YES"), 0.0f, 1.0f);
        layout_.PlayMotion("loop", layout_.FindPane("NO"), 0.0f, 1.0f);
    }

    virtual bool IsMessageClosed() { return !isOpen_; }

    virtual bool IsMotionOver() {
        bool isOver = false;
        if (!isOpen_ && (!motion_ || motion_->IsFinished(false))) {
            isOver = true;
        }
        return isOver;
    }

    virtual void SetDefaultAnswer(bool isYes) { default_ = !isYes; }

    virtual void OpenQuestion(const wchar_t* text) {
        mode_ = MODE_QUESTION;
        if (default_ != 0 && default_ != 1) {
            default_ = 0;
        }
        selected_ = default_;
        isOpen_ = true;
        AddToMap();
        layout_.SetVisible("TEXT_ONLY", true);
        layout_.SetVisible("WITH_IMAGE", false);
        layout_.SetVisible("PROMPT", false);
        layout_.SetVisible("YES_CURSOR", selected_ == 0);
        layout_.SetVisible("NO_CURSOR", selected_ == 1);
        layout_.SetVisible("YESNO", true);
        layout_.SetVisible("3ITEMS", false);
        layout_.SetVisible("4ITEMS", false);
        layout_.SetVisible("FOOTNOTE", false);
        CColorBtnTagProc::Attach(layout_.SetText("MESSAGE", text));
        layout_.SetText("YES", GetMessageOrEmpty(0x10046, L"はい"));
        layout_.SetText("NO", GetMessageOrEmpty(0x10047, L"いいえ"));
        motion_ = layout_.PlayMotion("begin");
    }

    virtual bool IsQuestionClosed() { return !isOpen_; }
    virtual bool GetAnswer() { return selected_ == 0; }

    virtual void SetChoice(int index, const wchar_t* label, const wchar_t* help) {
        if (index >= choices_.size()) {
            choices_.resize(index + 1);
        }
        choices_[index].label = label;
        choices_[index].help = help;
    }

    virtual void SetDefaultChoice(int index) { default_ = index; }

    // The layout has a window for three choices and another one for four
    virtual void OpenChoices(const wchar_t* text) {
        mode_ = MODE_CHOICES;
        if (default_ < 0) {
            default_ = 0;
        }
        if (default_ >= choices_.size()) {
            default_ = choices_.size() - 1;
        }
        selected_ = default_;
        isOpen_ = true;
        AddToMap();
        layout_.SetVisible("TEXT_ONLY", true);
        layout_.SetVisible("WITH_IMAGE", false);
        layout_.SetVisible("PROMPT", false);
        layout_.SetVisible("YESNO", false);
        int count = choices_.size() < 4 ? 3 : 4;
        layout_.SetVisible("3ITEMS", count == 3);
        layout_.SetVisible("4ITEMS", count == 4);
        CColorBtnTagProc::Attach(layout_.SetText("MESSAGE", text));
        motion_ = layout_.PlayMotion("begin");

        bool hasHelp = false;
        for (unsigned int i = 0; i < count; i++) {
            char name[] = "I3_0";
            name[1] = '0' + count;
            name[3] = '0' + i;
            CColorBtnTagProc::Attach(layout_.SetText(name, choices_[i].label.c_str()));
            bool exists = i < choices_.size();
            layout_.SetVisible(name, exists);
            if (exists && choices_[i].help.size() != 0) {
                hasHelp = true;
            }
        }
        layout_.SetVisible("FOOTNOTE", hasHelp);
        CColorBtnTagProc::Attach(layout_.SetText("FOOTNOTE", choices_[selected_].help.c_str()));

        for (unsigned int i = 0; i < count; i++) {
            char name[] = "I3_0_CURSOR";
            name[1] = '0' + count;
            name[3] = '0' + i;
            layout_.SetVisible(name, i == selected_);
            layout_.PlayMotion("loop", layout_.FindPane(name), 0.0f, 1.0f);
        }
    }

    virtual bool IsChoiceClosed() { return !isOpen_; }
    virtual int GetChoice() { return selected_; }

    virtual void OpenFootnote(const wchar_t* text) {
        mode_ = MODE_FOOTNOTE;
        isOpen_ = true;
        AddToMap();
        layout_.SetVisible("TEXT_ONLY", true);
        layout_.SetVisible("WITH_IMAGE", false);
        layout_.SetVisible("PROMPT", false);
        layout_.SetVisible("YESNO", false);
        layout_.SetVisible("3ITEMS", false);
        layout_.SetVisible("4ITEMS", false);
        layout_.SetVisible("FOOTNOTE", false);
        CColorBtnTagProc::Attach(layout_.SetText("MESSAGE", text));
        motion_ = layout_.PlayMotion("begin");
    }

    virtual void OpenNotice(const wchar_t* text) {
        OpenFootnote(text);
        layout_.SetVisible("PROMPT", true);
        layout_.PlayMotion("loop", layout_.FindPane("PROMPT"), 0.0f, 1.0f);
    }

    virtual bool Close() {
        End();
        return true;
    }

    virtual bool IsClosed() {
        bool isClosed = false;
        if (!isOpen_ && (!motion_ || motion_->IsFinished(false))) {
            isClosed = true;
        }
        return isClosed;
    }

    void End() {
        isOpen_ = false;
        choices_.resize(0);
        default_ = 0;
        motion_ = layout_.PlayMotion("end");
        if (isUpdated_) {
            GetGameMap()->RemoveDialog(shared_from_this());
        }
    }

    void AddToMap() {
        if (isUpdated_) {
            GetGameMap()->AddDialog(shared_from_this());
        }
    }

    virtual void Calc() {
        IUIInput* input = Controllers::GetMenuInput();
        int player = player_;
        if (player >= 0) {
            input = IGameSession::GetInstance()->GetPlayer(player)->GetController();
        }
        bool isConnected = false;
        if (input && input->IsConnected()) {
            isConnected = true;
        }
        u32 pressed;
        if (isConnected) {
            pressed = input->GetPressed();
        } else {
            pressed = 0;
        }

        if (isOpen_ && (!motion_ || motion_->IsFinished(false))) {
            if (mode_ == MODE_QUESTION || mode_ == MODE_CHOICES) {
                int previous = selected_;
                if ((pressed & BUTTON_UP) && previous > 0) {
                    selected_ = previous - 1;
                }
                if (pressed & BUTTON_DOWN) {
                    int last = mode_ == MODE_QUESTION ? 1 : choices_.size() - 1;
                    if (selected_ < last) {
                        selected_ = selected_ + 1;
                    }
                }

                if (mode_ == MODE_CHOICES && previous != selected_) {
                    int count = choices_.size() < 4 ? 3 : 4;
                    char name[] = "I3_0_CURSOR";
                    name[1] = '0' + count;
                    name[3] = '0' + previous;
                    layout_.SetVisible(name, false);
                    name[3] = '0' + selected_;
                    layout_.SetVisible(name, true);
                    CColorBtnTagProc::Attach(layout_.SetText("FOOTNOTE", choices_[selected_].help.c_str()));
                    layout_.SetMoved();
                }
                if (mode_ == MODE_QUESTION && previous != selected_) {
                    layout_.SetVisible("YES_CURSOR", selected_ == 0);
                    layout_.SetVisible("NO_CURSOR", selected_ == 1);
                    layout_.SetMoved();
                }
                if (previous != selected_) {
                    PlaySE(SOUND_SELECT);
                }
            }

            if ((pressed & BUTTON_2) && mode_ != MODE_FOOTNOTE) {
                switch (mode_) {
                case MODE_MESSAGE:
                    PlaySE(SOUND_NEXT);
                    break;
                case MODE_QUESTION:
                    if (selected_ != 0) {
                        PlaySE(SOUND_NO);
                    } else {
                        PlaySE(SOUND_YES);
                    }
                    break;
                }
                End();
            }
        }
        layout_.Calc();
    }

    virtual void Draw() { layout_.Draw(); }

private:
    bool isUpdated_; // By the map
    CLayout layout_;
    bool isOpen_;
    std::vector<Choice> choices_;
    int default_;
    int selected_; // For a question, 0 is yes
    int mode_;
    CLayout::MotionPtr motion_;
    int player_;
};

std::tr1::shared_ptr<IDlgMsgWin> IDlgMsgWin::Create(bool isUpdated, bool background) {
    std::tr1::shared_ptr<CDlgMsgWin> window(new CDlgMsgWin(isUpdated));
    window->Load(background);
    return window;
}
