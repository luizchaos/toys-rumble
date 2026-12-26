#include "game/ui/CStrapReminder.h"

#include "game/input/Pad.h"
#include "game/io/l10n_files.h"

namespace {

const u32 CLOSE_BUTTONS =
    WPAD_BUTTON_PLUS | WPAD_BUTTON_2 | WPAD_BUTTON_1 | WPAD_BUTTON_B | WPAD_BUTTON_A | WPAD_BUTTON_MINUS;
const int MAX_WAIT_FRAMES = 1200;

inline bool IsRead(const Pad::WiiRemote* remote) {
    return remote != NULL && remote->readState == 0;
}

inline bool IsConnected(const KPADStatus* status) {
    return status != NULL && (status->wpad_err == WPAD_ERR_NONE || status->wpad_err == WPAD_ERR_CORRUPTED);
}

inline bool IsReady(const Pad::WiiRemote* remote) {
    return IsRead(remote) && IsConnected(remote);
}

inline void WaitForButton(int frames) {
    for (int i = 0; i < frames; ++i) {
        Pad::WiiRemote* remote = Pad::GetWiiRemote(0);
        if (IsReady(remote) && (remote->trig & CLOSE_BUTTONS)) {
            break;
        }
        CFiber::Yield();
    }
}

} // namespace

inline void CStrapReminder::Draw() {
    layout_.Draw();
}

inline void CStrapReminder::Calc() {
    layout_.Calc();
    fiber_.Resume();
}

inline void CStrapReminder::Finish() {
    if (!isClosed_) {
        isClosed_ = true;
        WaitForButton(MAX_WAIT_FRAMES);
        layout_.PlayMotionNext("end")->Wait();
    } else {
        layout_.EnqueueMotion("loading_out")->Wait();
    }
}

inline void CStrapReminder::Run() {
    CFiber::YieldReady();
    layout_.PlayMotion("begin")->Wait();
    for (int i = 0; i < 60; ++i) {
        CFiber::Yield();
    }
    WaitForButton(MAX_WAIT_FRAMES);

    if (!isClosed_) {
        isClosed_ = true;
        layout_.PlayMotionNext("end");
        layout_.EnqueueMotion("loading_in");
        layout_.EnqueueMotion("loading_loop");
    }
}

inline void CStrapReminder::Load(bool background) {
    const char* const* paths;
    std::tr1::shared_ptr<FileList> files = LoadLocalizedFiles(&paths, "title2d.arc", 0, background, NULL);
    layout_.Load(paths, "wii_remote", std::tr1::shared_ptr<FontMap>(), background);
    fiber_.Start(std::tr1::bind(&CStrapReminder::Run, this), 0x8000);
}

std::tr1::shared_ptr<IStrapReminder> CStrapReminder::Create(bool background) {
    std::tr1::shared_ptr<CStrapReminder> reminder(new CStrapReminder);
    reminder->Load(background);
    return reminder;
}
