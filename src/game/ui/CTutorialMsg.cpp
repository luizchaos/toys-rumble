#include "game/ui/ITutorialMsg.h"

#include <string>
#include <vector>

#include "game/text/Font.h"
#include "game/ui/CColorBtnTagProc.h"
#include "game/ui/CLayout.h"
#include "game/io/l10n_files.h"
#include "nw4r/lyt.h"

#pragma dont_inline on

const char* sTextNames[] = {"text0", "text1"};

// The text moves from the right to the left. Two panes take turns: when one text leaves the space of the window, the
// other pane starts with the next one.
class CTutorialMsg : public ITutorialMsg {
public:
    struct CMessage {
        std::wstring text_;
    };

    void Load(bool background) {
        std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
        layout_.Load(gCommonLayoutPaths, "tutorial_message", fonts, background);
        isOpen_ = false;
        messages_.reserve(5);
        pane_ = 0;
        message_ = 0;
        textPanes_[0] = layout_.FindPane("text0_c");
        textPanes_[1] = layout_.FindPane("text1_c");
        rootPanes_[0] = layout_.FindPane("text0_root");
        rootPanes_[1] = layout_.FindPane("text1_root");

        layout_.PlayMotion("scroll", textPanes_[0], 0.0f, 1.0f);
        layout_.CalculateMtx(true);
        startX_ = textPanes_[0]->GetTranslate().x;
        layout_.StopMotions(textPanes_[0]);
        nw4r::ut::Rect space = layout_.FindPane("spacing")->GetPaneRect();
        width_ = space.right - space.left;

        // How much faster the text is with the two motions
        layout_.PlayMotion("quick", rootPanes_[0], 0.0f, 1.0f);
        layout_.PlayMotion("scroll", textPanes_[0], 0.0f, 1.0f);
        layout_.CalculateMtx(true);
        float textStart = textPanes_[0]->GetTranslate().x;
        float rootStart = rootPanes_[0]->GetTranslate().x;
        layout_.PlayMotion("quick", rootPanes_[0], 1.0f, 1.0f);
        layout_.PlayMotion("scroll", textPanes_[0], 1.0f, 1.0f);
        layout_.CalculateMtx(true);
        float textEnd = textPanes_[0]->GetTranslate().x;
        float rootEnd = rootPanes_[0]->GetTranslate().x;
        isMoving_ = false;
        speed_ = 1.0f;
        quickSpeed_ = speed_ * ((rootEnd - rootStart + (textEnd - textStart)) / (textEnd - textStart));
    }

    virtual void Show(const wchar_t* text) {
        if (!isOpen_) {
            layout_.PlayMotion("begin");
            isOpen_ = true;
            layout_.StopMotions(textPanes_[0]);
            layout_.StopMotions(textPanes_[1]);
            layout_.StopMotions(rootPanes_[0]);
            layout_.StopMotions(rootPanes_[1]);
            rootPanes_[0]->SetSRTElement(0, 0.0f);
            rootPanes_[1]->SetSRTElement(0, 0.0f);
            textPanes_[0]->SetSRTElement(0, startX_);
            textPanes_[1]->SetSRTElement(0, startX_);
            motions_[0].reset();
            motions_[1].reset();
            isMoving_ = false;
        }

        messages_.push_back(CMessage());
        messages_[messages_.size() - 1].text_ = text;

        if (!isMoving_ || !motions_[pane_]) {
            // The old text leaves quickly
            if (motions_[pane_] && !motions_[pane_]->IsFinished(false)) {
                float frame = motions_[pane_]->GetFrame();
                motions_[pane_] = layout_.PlayMotion("scroll", textPanes_[pane_], frame, quickSpeed_);
            }
            message_ = 0;
            pane_ = (pane_ + 1) % 2;
            nw4r::lyt::TextBox* textBox = layout_.SetText(sTextNames[pane_], messages_[0].text_.c_str());
            CColorBtnTagProc::Attach(textBox);
            nw4r::ut::Rect rect = textBox->GetTextDrawRect();
            textWidths_[pane_] = rect.right - rect.left;
            layout_.PlayMotion("quick", rootPanes_[pane_], 0.0f, 1.0f);
            motions_[pane_] = layout_.PlayMotion("scroll", textPanes_[pane_], 0.0f, speed_);
            isMoving_ = true;
        } else if (messages_.size() == 1) {
            float frame = motions_[pane_]->GetFrame();
            layout_.StopMotions(rootPanes_[pane_]);
            motions_[pane_] = layout_.PlayMotion("scroll", textPanes_[pane_], frame, quickSpeed_);
            int other = (pane_ + 1) % 2;
            if (motions_[other] && !motions_[other]->IsFinished(false)) {
                float frame = motions_[other]->GetFrame();
                motions_[other] = layout_.PlayMotion("scroll", textPanes_[other], frame, quickSpeed_);
            }
            isNextQuick_ = true;
        }
    }

    // The text on the screen continues until it leaves
    virtual void Clear() {
        messages_.clear();
        message_ = 0xFFFF;
    }

    virtual void Close() {
        if (isOpen_) {
            layout_.PlayMotion("end");
            isOpen_ = false;
        }
    }

    virtual void Calc() {
        layout_.Calc();
        if (isMoving_) {
            layout_.CalculateMtx(true);
            float x = textPanes_[pane_]->GetTranslate().x;
            x += rootPanes_[pane_]->GetTranslate().x;
            if (startX_ - x > width_ + textWidths_[pane_]) {
                if (messages_.size() == 0) {
                    isMoving_ = false;
                } else {
                    pane_ = (pane_ + 1) % 2;
                    ++message_;
                    if (message_ >= messages_.size()) {
                        message_ = 0;
                    }
                    nw4r::lyt::TextBox* textBox =
                        layout_.SetText(sTextNames[pane_], messages_[message_].text_.c_str());
                    CColorBtnTagProc::Attach(textBox);
                    nw4r::ut::Rect rect = textBox->GetTextDrawRect();
                    textWidths_[pane_] = rect.right - rect.left;
                    rootPanes_[pane_]->SetSRTElement(0, 0.0f);
                    if (isNextQuick_) {
                        layout_.PlayMotion("quick", rootPanes_[pane_], 0.0f, 1.0f);
                        isNextQuick_ = false;
                    }
                    motions_[pane_] = layout_.PlayMotion("scroll", textPanes_[pane_], 0.0f, speed_);
                }
            }
        }
    }

    virtual void Draw() { layout_.Draw(); }

private:
    CLayout layout_;
    bool isOpen_;
    bool isMoving_;
    bool isNextQuick_;
    int pane_;
    u32 message_;
    float textWidths_[2];
    nw4r::lyt::Pane* textPanes_[2];
    nw4r::lyt::Pane* rootPanes_[2]; // The parents of the others
    CLayout::MotionPtr motions_[2];
    float startX_;
    std::vector<CMessage> messages_;
    float speed_;
    float width_;
    float quickSpeed_; // To see the first message soon
};

std::tr1::shared_ptr<ITutorialMsg> ITutorialMsg::Create(bool background) {
    std::tr1::shared_ptr<CTutorialMsg> tutorialMsg(new CTutorialMsg);
    tutorialMsg->Load(background);
    return tutorialMsg;
}
