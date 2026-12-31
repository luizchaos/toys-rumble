// First, for the order of the data
#include <stdexcept>

#include "game/ui/IPauseMenu.h"

#include <algorithm>
#include <string>
#include <vector>

#include "game/audio/PauseSounds.h"
#include "game/audio/Sound.h"
#include "game/core/CFiber.h"
#include "game/core/Memory.h"
#include "game/graphics/COffScreenTexture.h"
#include "game/graphics/Screen.h"
#include "game/input/CControllerComposition.h"
#include "game/input/Controllers.h"
#include "game/input/Pad.h"
#include "game/io/PhotoSave.h"
#include "game/io/SaveData.h"
#include "game/io/l10n_files.h"
#include "game/session/IGameSession.h"
#include "game/text/ArgumentFormatter.h"
#include "game/text/Font.h"
#include "game/text/Message.h"
#include "game/ui/BUILayout.h"
#include "game/ui/CUIManager.h"
#include "game/ui/CUIMenu.h"
#include "game/ui/Callbacks.h"
#include "game/ui/IBattleRoyalDisplay.h"
#include "game/ui/IDlgMsgWin.h"
#include "game/ui/IDlgPiiSelector.h"
#include "game/world/IGameMap.h"
#include "game/world/StageDesc.h"
#include "math.h"
#include "nw4r/g3d.h"
#include "revolution/os.h"
#include "revolution/tmcjpeg.h"

template <typename A> std::wstring FormatText(const wchar_t* format, const A& first);
template <typename A, typename B> std::wstring FormatText(const wchar_t* format, const A& first, const B& second);
template <typename A, typename B, typename C>
std::wstring FormatText(const wchar_t* format, const A& first, const B& second, const C& third);

namespace {

enum Option {
    OPTION_LEAVE = 0,
    OPTION_CONTROLLERS = 1,
    OPTION_PHOTO = 2,
    OPTION_REMOTE_MEMORY = 3,
    OPTION_RESUME = 0x20000000,
};

enum {
    SOUND_PHOTO = 0,
    SOUND_ACCEPT = 8,
    SOUND_OPEN = 9,
};

// The square map is the one with the shops and the doors of the stages
inline bool IsInSquare() {
    return GetGameMap()->GetMapDesc().index.stage == 0;
}

enum Area {
    AREA_MIN = -128,
    AREA_MAX = 127,
};

inline MapIndex GetSquare(const MapIndex& index) {
    const Area area = static_cast<Area>(index.area);
    const int mode = index.mode;
    MapIndex square = {mode, area, 0, 0};
    return square;
}

char sLayoutName[] = "menu";

extern const MenuParams sParams;

// With this, the button + also accepts
class CPauseMenuInput : public IUIInput {
public:
    virtual bool IsConnected() const { return Controllers::GetActive()->IsConnected(); }
    virtual float GetStickLength() const { return Controllers::GetActive()->GetStickLength(); }
    virtual float GetStickAngle() const { return Controllers::GetActive()->GetStickAngle(); }
    virtual u32 GetHeld() const { return Convert(Controllers::GetActive()->GetHeld()); }
    virtual u32 GetPressed() const { return Convert(Controllers::GetActive()->GetPressed()); }
    virtual u32 GetReleased() const { return Convert(Controllers::GetActive()->GetReleased()); }
    virtual u32 GetRepeated() const { return Convert(Controllers::GetActive()->GetRepeated()); }

private:
    static u32 Convert(u32 buttons) {
        if (buttons & BUTTON_PLUS) {
            buttons |= BUTTON_1;
        }
        return buttons;
    }
};

class CPauseMenu : public IPauseMenu {
public:
    CPauseMenu()
        : back_(new CUIManager), front_(new CUIManager), background_(new BUILayout), black_(new BUILayout),
          remoteMemory_(new BUILayout), isOpen_(false), isTakingPhoto_(false), isCaptureWanted_(false),
          isSimple_(false) {
        pictureSize_.x = 0.0f;
        pictureSize_.y = 0.0f;
    }

    virtual bool IsOpen() { return isOpen_; }

    virtual void Calc() {
        if (photo_.IsVisible()) {
            photo_.Calc();
        }
        back_->Calc();
        front_->Calc();
        fiber_.Resume();
        if (msgWin_.get()) {
            msgWin_->Calc();
        }
    }

    virtual void CalcMtx() {
        back_->CalcMtx();
        front_->CalcMtx();
        if (msgWin_.get()) {
            msgWin_->CalcMtx();
        }
    }

    virtual void CalcView() {
        back_->CalcView();
        if (msgWin_.get()) {
            msgWin_->CalcView();
        }
        front_->CalcView();
    }

    virtual void Draw() {
        if (isCaptureWanted_) {
            capture_.CopyFromEFB(false);
            isCaptureWanted_ = false;
        }
        back_->Draw();
        photo_.Draw();
        if (msgWin_.get()) {
            msgWin_->Draw();
        }
        front_->Draw();
    }

    virtual bool TakeScreenshot();
    void TakePhoto();
    void Run();
    void Leave();
    bool RunRemoteMemory();

    void ShowRemoteMemoryWindow() {
        msgWin_ = IDlgMsgWin::Create(false, true);
        ShowRemoteMemory(msgWin_.get(), remoteMemory_.get());
        msgWin_->WaitClosed();
        msgWin_.reset();
    }

    void Load(const MapDesc& mapDesc, bool isSimple, int background) {
        isSimple_ = isSimple;

        const GXRenderModeObj* mode = nw4r::g3d::G3DState::GetRenderModeObj();
        capture_.Create(mode->fbWidth, mode->efbHeight, GX_TF_RGBA8, GX_CLAMP, GX_LINEAR);

        std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
        const char* const* paths = gCommonLayoutPaths;
        background_->Load(paths, "pausemenu_bk", fonts, background);
        black_->Load(paths, "black", fonts, background);
        remoteMemory_->Load(paths, "remote_memory", fonts, background);

        copyright_.Load(paths, "copyright", fonts, background);
        copyright_.SetText("COPYRIGHT", GetMessageOrEmpty(0x6008A));
        nw4r::math::VEC2 scale(1.0f, 1.0f);
        copyright_.SetViewScale(scale);
        copyright_.Calc();

        photo_.Load(paths, "screenshot", fonts, background);
        photo_.SetVisible(false);
        nw4r::lyt::Pane* photoPane = photo_.FindPane("SS");
        photoScale_.x = photoPane->GetScale().x;
        photoScale_.y = photoPane->GetScale().y;
        nw4r::lyt::Pane* picturePane = photo_.FindPane("PICTURE");
        pictureSize_.x = picturePane->GetSize().width;
        pictureSize_.y = picturePane->GetSize().height;

        std::wstring title;
        MapIndex index = mapDesc.index;
        int gameMode = index.mode;
        const wchar_t* modeName = GetMessageOrEmpty(gModeMessages[gameMode]);
        const wchar_t* rankName = GetMessageOrEmpty(gStageRanks[index.area].message);
        int stage = index.stage;
        const wchar_t* areaName = GetMessageOrEmpty(gStageAreas[stage].message);
        if (gameMode == 2) {
            if (stage == 7) {
                int round;
                int half = IsFirstBattleRoyalMap(mapDesc.index) ? 1 : 2;
                round = static_cast<s8>(static_cast<u8>(GetSaveSlot(-1)->data_.extraBattleRoyalRound));
                title = FormatText(GetMessageOrEmpty(0x6007D), round, half);
            } else {
                title = FormatText(GetMessageOrEmpty(0x6007C), areaName);
            }
        } else if (static_cast<s8>(GetSaveSlot(-1)->data_.collectionLevel) >= 1) {
            title = FormatText(GetMessageOrEmpty(0x6007B), modeName, rankName, areaName);
        } else {
            title = FormatText(GetMessageOrEmpty(0x6007A), rankName, areaName);
        }
        background_->GetLayout()->SetText("MAPID", title.c_str());

        if (isSimple_) {
            background_->SetVisible(false);
        }
        back_->AddChild(background_);
        front_->AddChild(remoteMemory_);
        fiber_.Start(std::tr1::bind(&CPauseMenu::Run, this), 0x8000);
    }

private:
    void ShowMenu(bool isSimple) {
        std::vector<MenuOption> options;
        {
            MenuOption option = {NULL, OPTION_RESUME};
            option.title = GetMessageOrEmpty(0x60080);
            options.push_back(option);
        }
        if (!isSimple) {
            MenuOption option = {NULL, OPTION_LEAVE};
            option.title = GetMessageOrEmpty(IsInSquare() ? 0x60082 : 0x60081);
            options.push_back(option);
        }
        {
            MenuOption option = {NULL, OPTION_PHOTO};
            option.title = GetMessageOrEmpty(0x60083);
            options.push_back(option);
        }
        if (!isSimple) {
            MenuOption option = {NULL, OPTION_REMOTE_MEMORY};
            option.title = GetMessageOrEmpty(0x60084);
            options.push_back(option);
        }
        if (!isSimple && IsInSquare() && IsGameFlagSet(3)) {
            MenuOption option = {NULL, OPTION_CONTROLLERS};
            option.title = GetMessageOrEmpty(0x60086);
            options.push_back(option);
        }

        MenuParams defaults = sParams;
        MenuParams params = defaults;
        params.title = GetMessageOrEmpty(0x6007E);
        params.options = &options[0];
        params.rows = options.size();
        params.optionCount = options.size();
        params.paths = gCommonLayoutPaths;

        PlaySE(SOUND_OPEN);
        while (true) {
            CPauseMenuInput input;
            CUIMenuSoundCallback callbacks(CUIMenuSoundCallback::MODE_ALL_SOUNDS);
            int choice = RunMenu(params, callbacks, &input, back_, GetDefaultFonts(), true);
            switch (choice) {
                default:
                    return;
                case OPTION_LEAVE:
                    Leave();
                    return;
                case OPTION_CONTROLLERS:
                    GetGameMap()->GetDlgPiiSelector()->ShowEntrance();
                    return;
                case OPTION_PHOTO:
                    TakeScreenshot();
                    return;
                case OPTION_REMOTE_MEMORY:
                    if (RunRemoteMemory()) {
                        return;
                    }
                    CFiber::Yield();
                    break;
            }
        }
    }

    std::tr1::shared_ptr<CUIManager> back_;
    std::tr1::shared_ptr<CUIManager> front_; // Over the messages
    std::tr1::shared_ptr<BUILayout> background_;
    std::tr1::shared_ptr<BUILayout> black_;
    std::tr1::shared_ptr<BUILayout> remoteMemory_;
    bool isOpen_;
    CFiber fiber_;
    std::tr1::shared_ptr<IDlgMsgWin> msgWin_;
    COffScreenTexture capture_;
    bool isTakingPhoto_;
    bool isCaptureWanted_; // The next Draw copies the screen, before the menu
    bool isSimple_;        // Without the options that leave the map
    CLayout photo_;
    CLayout copyright_; // Draws the photo with the names of the companies
    nw4r::math::VEC2 photoScale_;
    nw4r::math::VEC2 pictureSize_;
};

} // namespace

// The compiler has to know this type here, for the order of the data
template <typename Deleter> std::tr1::detail::shared_ptr_deleter<u8, Deleter> GetDeleterType(Deleter);
typedef char DeleterSize[sizeof(GetDeleterType(Memory::Free))];

std::tr1::shared_ptr<IPauseMenu> IPauseMenu::Create(const MapDesc& mapDesc, bool isSimple, int background) {
    std::tr1::shared_ptr<CPauseMenu> menu(new CPauseMenu);
    menu->Load(mapDesc, isSimple, background);
    return menu;
}

void CPauseMenu::Run() {
    CFiber::YieldReady();
    while (true) {
        isOpen_ = false;
        while (true) {
            if ((Controllers::GetActive()->GetPressed() & BUTTON_PLUS) &&
                IGameSession::GetInstance()->IsMapChangeFinished() &&
                (GetGameMap()->GetOpenDialog() == NULL || GetGameMap()->GetOpenDialog()->CanClose()) &&
                IsGameFlagSet(2)) {
                break;
            }
            CFiber::Yield();
        }

        Pad::CDisableRumble disableRumble;
        isOpen_ = true;
        background_->GetLayout()->PlayMotion("begin");
        PauseSounds();

        bool isSimple = isSimple_;
        if (IsBattleRoyalMap(GetGameMap()->GetMapDesc().index)) {
            if (GetGameMap()->GetBattleRoyalDisplay() != NULL) {
                isSimple = GetGameMap()->GetBattleRoyalDisplay()->GetEnemyCount() == 0;
            }
        }
        if (GetGameMap()->IsPaused()) {
            isSimple = true;
        }
        ShowMenu(isSimple);

        ResumeSounds();
        CFiber::Yield();
        background_->GetLayout()->PlayMotion("end");
    }
}

void CPauseMenu::Leave() {
    if (!IsInSquare()) {
        msgWin_ = IDlgMsgWin::Create(false, true);
        int stage = GetGameMap()->GetMapDesc().index.stage;
        const wchar_t* text = GetMessageOrEmpty(stage == 7 ? 0x60088 : 0x60087);
        IDlgMsgWin* msgWin = msgWin_.get();
        if (!msgWin->Ask(text)) {
            msgWin = msgWin_.get();
            msgWin->WaitClosed();
            msgWin_.reset();
            return;
        }
    }

    back_->AddChild(black_);
    black_->GetLayout()->PlayMotion("fadeout")->Wait();
    IGameSession::GetInstance()->SetFade(1, 0);
    if (IsInSquare()) {
        IGameSession::GetInstance()->RequestSceneChange(3, 4);
    } else {
        MapIndex index = GetGameMap()->GetMapDesc().index;
        IGameSession::GetInstance()->RequestMapChange(GetSquare(index), 2, 4);
    }
    ResumeSounds();
    isOpen_ = false;
    while (true) {
        CFiber::Yield();
    }
}

inline void GetJpegSize(const std::tr1::shared_ptr<u8>& work, const std::tr1::shared_ptr<u8>& image,
                        const COffScreenTexture& texture, u32& size) {
    const GXTexFmt format = texture.GetFormat();
    TMCJPEGEncode(work.get(), image.get(), texture.GetWidth(), texture.GetHeight(), format, &size, 400);
}

inline void WriteJpeg(const std::tr1::shared_ptr<u8>& work, const std::tr1::shared_ptr<u8>& image,
                      const COffScreenTexture& texture, const std::tr1::shared_ptr<u8>& jpeg, u32& size) {
    void* const buffer = jpeg.get();
    TMCJPEGEncodeToBuffer(work.get(), image.get(), texture.GetWidth(), texture.GetHeight(), texture.GetFormat(), 400,
                          buffer, size, &size);
}

inline void CPauseMenu::TakePhoto() {
    std::tr1::shared_ptr<u8> work(static_cast<u8*>(Memory::Alloc(TMCJPEG_WORK_SIZE)), Memory::Free);
    if (work.get() == NULL) {
        OSReport("%s(%d): not enough memory\n", "CPauseMenu.cpp", 439);
        return;
    }

    const GXRenderModeObj* mode = nw4r::g3d::G3DState::GetRenderModeObj();
    isCaptureWanted_ = true;
    while (isCaptureWanted_) {
        CFiber::Yield();
    }

    // The pixels of the screen are not square, but those of the photo are
    const u16 screenWidth = mode->fbWidth;
    const u16 screenHeight = mode->efbHeight;
    float pixelAspect = (static_cast<float>(mode->viWidth) / static_cast<float>(screenWidth)) *
                        Screen::GetPixelAspectRatio() /
                        (static_cast<float>(mode->viHeight) / static_cast<float>(screenHeight));
    float maxWidth = static_cast<float>(screenWidth);
    float maxHeight = static_cast<float>(screenHeight);
    float maxAspect = maxWidth / maxHeight;
    float realWidth = pixelAspect * static_cast<float>(capture_.GetWidth());
    float realHeight = static_cast<float>(capture_.GetHeight());
    float realAspect = realWidth / realHeight;
    u16 width;
    u16 height;
    if (realWidth <= maxWidth && realHeight <= maxHeight) {
        width = static_cast<u16>(ceil(realWidth));
        height = static_cast<u16>(ceil(realHeight));
    } else if (realAspect <= maxAspect) {
        width = static_cast<u16>(ceil(maxHeight * realAspect));
        height = static_cast<u16>(ceil(maxHeight));
    } else {
        width = static_cast<u16>(ceil(maxWidth));
        height = static_cast<u16>(ceil(maxWidth / realAspect));
    }
    width = std::min(static_cast<u16>(maxWidth), width);
    height = std::min(static_cast<u16>(maxHeight), height);

    // Draws the photo with the names of the companies, and copies it again
    nw4r::lyt::Pane* picture = copyright_.FindPane("PICTURE");
    nw4r::lyt::TexMap captureMap(capture_.GetTexObj());
    captureMap.SetPalette(NULL);
    captureMap.SetPaletteFormat(GX_TL_IA8);
    captureMap.SetPaletteEntryNum(0);
    copyright_.SetTexture(picture, captureMap, -1);
    picture->SetSize(nw4r::lyt::Size(width, height));
    nw4r::lyt::Pane* copyright = copyright_.FindPane("COPYRIGHT");
    copyright->SetTranslate(nw4r::math::VEC2(width / 2.0f, -height / 2.0f));
    nw4r::g3d::G3DState::Invalidate(0x7FF);
    nw4r::g3d::G3dReset();
    GXInvalidateVtxCache();
    GXInvalidateTexAll();
    GXSetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
    copyright_.Draw(nw4r::math::VEC2(width, height));
    GXDrawDone();
    COffScreenTexture photo;
    photo.Init(capture_.ShareImage(), capture_.GetSize(), width, height, capture_.GetFormat(), GX_CLAMP, GX_LINEAR);
    photo.CopyFromEFB(true);

    // Shows it in a frame that keeps its proportions
    nw4r::lyt::TexMap photoMap(photo.GetTexObj());
    photoMap.SetPalette(NULL);
    photoMap.SetPaletteFormat(GX_TL_IA8);
    photoMap.SetPaletteEntryNum(0);
    photo_.SetTexture("PICTURE", photoMap, -1);
    float photoWidth = photo.GetWidth();
    float photoHeight = photo.GetHeight();
    float photoAspect = photoWidth / photoHeight;
    float frameWidth = pictureSize_.x / photo_.GetViewScale().x;
    float frameHeight = pictureSize_.y / photo_.GetViewScale().y;
    float frameAspect = frameWidth / frameHeight;
    nw4r::math::VEC2 scale = photoScale_;
    if (frameAspect <= photoAspect) {
        scale.y *= frameAspect / photoAspect;
    } else {
        scale.x *= photoAspect / frameAspect;
    }
    photo_.FindPane("SS")->SetScale(scale);
    PlaySE(SOUND_PHOTO);
    photo_.SetVisible(true);
    photo_.PlayMotion("prompt_begin", "PROMPT", 0.0f, 1.0f);
    photo_.PlayMotionNext("prompt_loop", "PROMPT", 0.0f, 1.0f);
    photo_.PlayMotion("begin", "SS_ROOT", 0.0f, 1.0f)->Wait();

    u32 jpegSize;
    GetJpegSize(work, photo.ShareImage(), photo, jpegSize);
    std::tr1::shared_ptr<u8> jpeg(static_cast<u8*>(Memory::AllocFromMEM2(jpegSize)), Memory::Free);
    if (jpeg.get() == NULL) {
        OSReport("%s(%d): not enough memory\n", "CPauseMenu.cpp", 556);
        return;
    }
    WriteJpeg(work, photo.ShareImage(), photo, jpeg, jpegSize);

    while (true) {
        if (Controllers::GetActive()->GetPressed() & BUTTON_2) {
            break;
        }
        CFiber::Yield();
    }
    PlaySE(SOUND_ACCEPT);
    photo_.PlayMotion("prompt_end", "PROMPT", 0.0f, 1.0f)->Wait();

    msgWin_ = IDlgMsgWin::Create(false, true);
    SavePhoto(msgWin_.get(), remoteMemory_.get(), jpeg.get(), jpegSize);
    msgWin_->WaitClosed();
    msgWin_.reset();
    photo_.PlayMotion("end", "SS_ROOT", 0.0f, 1.0f)->Wait();
    photo_.SetVisible(false);
}

bool CPauseMenu::TakeScreenshot() {
    if (isTakingPhoto_) {
        return false;
    }
    isTakingPhoto_ = true;
    TakePhoto();
    isTakingPhoto_ = false;
    return true;
}

bool CPauseMenu::RunRemoteMemory() {
    MenuOption options[2] = {{NULL, 0}, {NULL, OPTION_RESUME}};
    options[0].title = GetMessageOrEmpty(0x60085);
    options[1].title = GetMessageOrEmpty(0x60089);
    MenuParams params = {NULL, NULL, 2, 1, 2, -1, NULL, sLayoutName};
    params.title = GetMessageOrEmpty(0x6007F);
    params.options = options;
    params.paths = gCommonLayoutPaths;
    CUIMenuSoundCallback callbacks(CUIMenuSoundCallback::MODE_ALL_SOUNDS);
    IUIInput* input = Controllers::GetActive();
    int choice = RunMenu(params, callbacks, input, back_, GetDefaultFonts(), true);
    if (choice != 0) {
        return false;
    }
    ShowRemoteMemoryWindow();
    return true;
}

template <typename A, typename B, typename C>
std::wstring FormatText(const wchar_t* format, const A& first, const B& second, const C& third) {
    NIntl::basic_formatter<wchar_t> formatter(format);
    return (formatter % first % second % third).str();
}

template <typename A> std::wstring FormatText(const wchar_t* format, const A& first) {
    NIntl::basic_formatter<wchar_t> formatter(format);
    return (formatter % first).str();
}

template <typename A, typename B> std::wstring FormatText(const wchar_t* format, const A& first, const B& second) {
    NIntl::basic_formatter<wchar_t> formatter(format);
    return (formatter % first % second).str();
}

template std::wstring FormatText(const wchar_t*, const wchar_t* const&, const wchar_t* const&);
template std::wstring FormatText(const wchar_t*, const wchar_t* const&, const wchar_t* const&, const wchar_t* const&);

namespace {

const MenuParams sParams = {NULL, NULL, 0, 1, 0, -1, NULL, sLayoutName};

} // namespace
