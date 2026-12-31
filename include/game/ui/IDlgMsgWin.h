#ifndef GAME_UI_IDLGMSGWIN_H
#define GAME_UI_IDLGMSGWIN_H

#include <memory>
#include <wchar.h>

#include "game/core/CFiber.h"
#include "game/ui/IDlg.h"

// The window for messages, questions and choices. The player -1 is any player.
class IDlgMsgWin : public IDlg {
public:
    virtual ~IDlgMsgWin() {}
    virtual void SetPlayer(int player) = 0;
    virtual void OpenMessage(const wchar_t* text) = 0;
    virtual void OpenMessageWithImage(const wchar_t* text, const char* imageName) = 0;
    virtual bool IsMessageClosed() = 0;
    virtual bool IsMotionOver() = 0;
    virtual void SetDefaultAnswer(bool isYes) = 0;
    virtual void OpenQuestion(const wchar_t* text) = 0;
    virtual bool IsQuestionClosed() = 0;
    virtual bool GetAnswer() = 0; // True for yes
    virtual void SetChoice(int index, const wchar_t* label, const wchar_t* help) = 0;
    virtual void SetDefaultChoice(int index) = 0;
    virtual void OpenChoices(const wchar_t* text) = 0;
    virtual bool IsChoiceClosed() = 0;
    virtual int GetChoice() = 0;
    virtual void OpenFootnote(const wchar_t* text) = 0;
    virtual void OpenNotice(const wchar_t* text) = 0;
    virtual bool IsClosed() = 0;

    // Only a fiber can call these
    bool Ask(const wchar_t* text) {
        OpenQuestion(text);
        while (!IsQuestionClosed()) {
            CFiber::Yield();
        }
        return GetAnswer();
    }
    void ShowMessage(const wchar_t* text) {
        OpenMessage(text);
        while (!IsMessageClosed()) {
            CFiber::Yield();
        }
    }
    void WaitClosed() {
        while (!IsClosed()) {
            CFiber::Yield();
        }
    }

    static std::tr1::shared_ptr<IDlgMsgWin> Create(bool isUpdated, bool background);
};

#endif
