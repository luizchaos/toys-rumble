#include "game/core/MainLoop.h"
#include "game/core/NResetMgr.h"
#include "game/graphics/Display.h"
#include "game/input/Pad.h"
#include "game/text/CRomFont.h"
#include "game/text/TextLayout.h"
#include "game/ui/CLayout.h"
#include "game/ui/NErrMsg.h"
#include "nw4r/g3d.h"
#include "revolution/wpad.h"
#include <list>
#include <math.h>

using nw4r::lyt::Pane;
using nw4r::lyt::Size;
using nw4r::lyt::TextBox;
using nw4r::math::VEC3;

namespace NErrMsg {
namespace {

struct IDCallback {
    int id;
    int flags;
    std::tr1::function<void()> function;
};

typedef std::list<IDCallback> CallbackList;

struct Work {
    const void* archive;
    const char* layoutName;
    std::string fontName;
    u32 wiiButtons;
    u32 gameCubeButtons;
    std::tr1::weak_ptr<FontMap> fonts;
    CallbackList callbacks;
};

std::tr1::shared_ptr<Work> spWork;

// From the newest to the oldest
inline void CallAll(int flag) {
    for (CallbackList::iterator it = spWork->callbacks.end(); it != spWork->callbacks.begin(); --it) {
        CallbackList::const_iterator previous = it;
        --previous;
        if (previous->flags & flag) {
            previous->function();
        }
    }
}

std::tr1::shared_ptr<FontMap> GetFonts(bool& isRomFont) {
    std::tr1::shared_ptr<FontMap> fonts = spWork->fonts.lock();
    isRomFont = false;
    if (!fonts) {
        fonts.reset(new FontMap);
        std::tr1::shared_ptr<CRomFont> font(new CRomFont);
        font->SetAlternateChar('?');
        (*fonts)[spWork->fontName] = font;
        spWork->fonts = fonts;
        isRomFont = true;
    }
    return fonts;
}

// A frame has nine panes: the corners, the sides and the center
void SetFrameSize(CLayout* layout, const std::string& name, float width, float height) {
    const float x = width / 2.0f;
    const float y = height / 2.0f;
    Pane* topLeft = layout->FindPane((name + "_nw").c_str());
    Pane* top = layout->FindPane((name + "_n").c_str());
    Pane* topRight = layout->FindPane((name + "_ne").c_str());
    Pane* left = layout->FindPane((name + "_w").c_str());
    Pane* center = layout->FindPane((name + "_c").c_str());
    Pane* right = layout->FindPane((name + "_e").c_str());
    Pane* bottomLeft = layout->FindPane((name + "_sw").c_str());
    Pane* bottom = layout->FindPane((name + "_s").c_str());
    Pane* bottomRight = layout->FindPane((name + "_se").c_str());

    if (topLeft != NULL) {
        topLeft->SetTranslate(VEC3(-x, y, 0.0f));
    }
    if (top != NULL) {
        top->SetTranslate(VEC3(0.0f, y, 0.0f));
    }
    if (topRight != NULL) {
        topRight->SetTranslate(VEC3(x, y, 0.0f));
    }
    if (left != NULL) {
        left->SetTranslate(VEC3(-x, 0.0f, 0.0f));
    }
    if (right != NULL) {
        right->SetTranslate(VEC3(x, 0.0f, 0.0f));
    }
    if (bottomLeft != NULL) {
        bottomLeft->SetTranslate(VEC3(-x, -y, 0.0f));
    }
    if (bottom != NULL) {
        bottom->SetTranslate(VEC3(0.0f, -y, 0.0f));
    }
    if (bottomRight != NULL) {
        bottomRight->SetTranslate(VEC3(x, -y, 0.0f));
    }

    if (top != NULL) {
        top->SetSize(Size(width, top->GetSize().height));
    }
    if (left != NULL) {
        left->SetSize(Size(left->GetSize().width, height));
    }
    if (center != NULL) {
        center->SetSize(Size(width, height));
    }
    if (right != NULL) {
        right->SetSize(Size(right->GetSize().width, height));
    }
    if (bottom != NULL) {
        bottom->SetSize(Size(width, bottom->GetSize().height));
    }
}

// Takes the place of the main loop of the game, until the console leaves the game
class CErrMsgFatalLoop : public IGameLoopCallback {
public:
    CErrMsgFatalLoop(CLayout* layout, CLayout::MotionPtr motion, int exit);
    ~CErrMsgFatalLoop();

    virtual BOOL ShouldContinue() { return TRUE; }
    virtual void OnTimingLost() { Pad::SetDelay(1); }

    virtual void ReadInput() {
        Pad::Update();
        NResetMgr::Update();
    }
    virtual BOOL ShouldAdvance() const { return TRUE; }
    virtual void Advance();

    virtual void PrepareDraw() {}
    virtual void Draw() {}
    virtual void FinishDraw();
    virtual void ShowPicture() {
        Display::ShowFrame();
        CallAll(ERRMSG_CALL_EACH_FRAME);
    }

private:
    enum State {
        STATE_OPENING, // Nothing uses this one
        STATE_OPEN,
        STATE_CLOSING,
    };

    void Close() {
        motion_ = layout_->PlayMotion("end");
        state_ = STATE_CLOSING;
    }

    CLayout* layout_;
    int state_;
    CLayout::MotionPtr motion_;
    int exit_;
    CDisablePadRumble disableRumble_;
};

inline bool CanRead(const Pad::WiiRemote* remote) {
    return remote != NULL && remote->IsRead();
}

inline bool IsConnected(const Pad::WiiRemote* remote) {
    return remote != NULL && remote->IsConnected();
}

inline bool HasInput(const Pad::WiiRemote* remote) {
    return CanRead(remote) && IsConnected(remote);
}

inline bool IsConnected(const Pad::GameCube* pad) {
    return pad != NULL && pad->IsConnected();
}

inline void CErrMsgFatalLoop::Advance() {
    switch (state_) {
        case STATE_OPENING:
            if (motion_->state_ == CLayout::CMotionProgram::STATE_FINISHED) {
                motion_.reset();
                state_ = STATE_OPEN;
            }
            break;
        case STATE_OPEN:
            if (exit_ != EXIT_NONE) {
                for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                    Pad::WiiRemote* remote = Pad::GetWiiRemote(i);
                    if (HasInput(remote) && (remote->trig & spWork->wiiButtons)) {
                        Close();
                        goto calculate;
                    }
                }
                for (int i = 0; i < PAD_MAX_CONTROLLERS; i++) {
                    Pad::GameCube* pad = Pad::GetGameCube(i);
                    if (IsConnected(pad) && (pad->pressed & spWork->gameCubeButtons)) {
                        Close();
                        goto calculate;
                    }
                }
            }
            break;
        case STATE_CLOSING:
            if (motion_->state_ == CLayout::CMotionProgram::STATE_FINISHED) {
                if (exit_ == EXIT_DATA_MANAGER) {
                    NResetMgr::RequestDataManager();
                } else {
                    NResetMgr::RequestMenu();
                }
            }
            break;
    }

calculate:
    layout_->Calc();
}

inline void CErrMsgFatalLoop::FinishDraw() {
    // The error can happen in the middle of a drawing
    nw4r::g3d::G3DState::Invalidate();
    nw4r::g3d::G3dReset();
    GXInvalidateVtxCache();
    GXInvalidateTexAll();
    GXSetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);

    layout_->Draw();
    Display::ResetState();
    Display::CopyFrame();
}

} // namespace

void Init(const void* archive, const char* layoutName, const char* fontName, u32 wiiButtons, u32 gameCubeButtons) {
    spWork.reset(new Work);
    spWork->archive = archive;
    spWork->layoutName = layoutName;
    spWork->fontName = fontName;
    spWork->wiiButtons = wiiButtons;
    spWork->gameCubeButtons = gameCubeButtons;
}

void SetFonts(const std::tr1::shared_ptr<FontMap>& fonts) {
    spWork->fonts = fonts;
}

void Show(const wchar_t* text, int exit) {
    CLayout layout;
    bool isRomFont = false;
    layout.LoadFromMemory(const_cast<void*>(spWork->archive), spWork->layoutName, GetFonts(isRomFont));

    if (text != NULL) {
        TextBox* textBox = nw4r::ut::DynamicCast<TextBox*>(layout.FindPane("text_c"));
        if (isRomFont) {
            Size size = textBox->GetFontSize();
            size.width *= 0.9f;
            size.height *= 0.9f;
            textBox->SetFontSize(size);
        }
        layout.SetText("text_c", WrapText(text, *textBox).c_str());

        nw4r::ut::Rect rect = textBox->GetTextDrawRect();
        float width = ceilf(rect.right - rect.left) + 1.0f;
        float height = ceilf(rect.top - rect.bottom) + 1.0f;
        SetFrameSize(&layout, "window", width, height);
        SetFrameSize(&layout, "shadow", width, height);
        SetFrameSize(&layout, "shadow2", width, height);
    }

    CLayout::MotionPtr motion = layout.PlayMotion("begin");
    for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        WPADControlSpeaker(i, WPAD_SPEAKER_ON, NULL);
    }

    std::tr1::shared_ptr<NResetMgr::CDisable> disable;
    if (exit == EXIT_NONE) {
        disable.reset(new NResetMgr::CDisable);
        layout.FindPane("button")->SetVisible(false);
    } else {
        NResetMgr::ForceEnable();
        layout.PlayMotion("button_a", layout.FindPane("button"), 0.0f, 1.0f);
    }

    CallAll(ERRMSG_CALL_ON_SHOW);

    CErrMsgFatalLoop loop(&layout, motion, exit);
    RunMainLoop(&loop);
}

namespace {

CErrMsgFatalLoop::CErrMsgFatalLoop(CLayout* layout, CLayout::MotionPtr motion, int exit)
    : layout_(layout), state_(STATE_OPEN), motion_(motion), exit_(exit) {}

CErrMsgFatalLoop::~CErrMsgFatalLoop() {}

} // namespace

int AddCallback(const std::tr1::function<void()>& callback, int flags) {
    const int id = spWork->callbacks.empty() ? 1 : spWork->callbacks.back().id + 1;
    IDCallback entry;
    entry.id = id;
    entry.function = callback;
    entry.flags = flags;
    spWork->callbacks.push_back(entry);
    return id;
}

} // namespace NErrMsg
