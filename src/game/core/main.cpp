#include "game/text/Message.h"
#include "game/ui/IDisconMsg.h"
#include "game/session/IGameSession.h"
#include "game/io/ISaveManager.h"
#include "game/ui/IStrapReminder.h"
#include "game/io/FileSystem.h"

#include "game/audio/PauseSounds.h"
#include "game/audio/Sound.h"
#include "game/core/CFiber.h"
#include "game/core/MainLoop.h"
#include "game/core/Memory.h"
#include "game/core/NResetMgr.h"
#include "game/core/Random.h"
#include "game/graphics/CEffect.h"
#include "game/graphics/Display.h"
#include "game/graphics/WorkBuffer.h"
#include "game/input/Controllers.h"
#include "game/input/Pad.h"
#include "game/io/CFileData.h"
#include "game/io/CPath.h"
#include "game/io/CRemoteMemory.h"
#include "game/io/l10n_files.h"
#include "game/script/CPpuEngine.h"
#include "game/session/ITitleSession.h"
#include "game/text/CArchiveFontWithBuf.h"
#include "game/text/CMsgRes.h"
#include "game/text/CResFont.h"
#include "game/text/Font.h"
#include "game/text/Locale.h"
#include "game/ui/CLayout.h"
#include "game/ui/CDisableHBM.h"
#include "game/ui/HomeButton.h"
#include "game/ui/IColorConst.h"
#include "game/ui/IIconCollection.h"
#include "game/ui/IPauseMenu.h"
#include "game/ui/NErrMsg.h"
#include "game/ui/SystemMessages.h"
#include "game/world/IGameMap.h"
#include "nw4r/ef.h"
#include "nw4r/lyt.h"
#include "nw4r/snd.h"
#include "nw4r/ut.h"
#include "revolution/cnt.h"
#include "revolution/dvd.h"
#include "revolution/fa_system.h"
#include "revolution/gx.h"
#include "revolution/kpad.h"
#include "revolution/nand.h"
#include "revolution/os.h"
#include "revolution/os/OSError.h"
#include "revolution/sc.h"
#include "revolution/wpad.h"
#include <functional>
#include <memory>
#include <stdio.h>
#include <string.h>
#include <string>

using nw4r::snd::detail::AxManager;

#define CHANNEL_COUNT 4

// The IDs of the messages in the program
#define MESSAGE_ERROR 5
#define MESSAGE_ERROR_DISC 6
#define MESSAGE_NAND_CORRUPT 0x1001D
#define MESSAGE_NAND_FAILED 0x1001F
#define MESSAGE_NAND_UNKNOWN 0x10020

// The menu of the HOME button
static void OnHomeButtonOpen() {
    for (int i = 0; i < CHANNEL_COUNT; i++) {
        KPADEnableDPD(i);
    }
    PauseSounds();
    ClearSoundEffects();
    AxManager::GetInstance().SetMasterVolume(0.0f, 0);
}

static bool OnHomeButtonClose(HBMSelectBtnNum) {
    for (int i = 0; i < CHANNEL_COUNT; i++) {
        KPADDisableDPD(i);
    }
    ResumeSounds();
    RestoreSoundEffects();
    AxManager::GetInstance().SetMasterVolume(1.0f, 0);
    return false;
}

// The error messages that stop the game
static void OnErrorStart() {
    for (int i = 0; i < CHANNEL_COUNT; i++) {
        WPADControlSpeaker(i, WPAD_SPEAKER_ON, NULL);
    }
    AxManager::GetInstance().ClearEffect(nw4r::snd::AUX_A, 250);
    AxManager::GetInstance().ClearEffect(nw4r::snd::AUX_B, 250);
    AxManager::GetInstance().ClearEffect(nw4r::snd::AUX_C, 250);
    AxManager::GetInstance().SetMasterVolume(0.0f, 300);
}

static void OnErrorFrame() {
    UpdateSound();
}

static void OnLayoutError(const CLayout::CInitializeException&) {
    NErrMsg::Show(GetMessageOrEmpty(MESSAGE_ERROR), NErrMsg::EXIT_MENU);
}

// The device of a content that did not come with the game
static inline bool IsAddedContent(CPath::Drive drive) {
    int number = drive;
    if (drive < CPath::DEVICE_FIRST_NUMBER || number >= CPath::DEVICE_FIRST_DRIVE) {
        return false;
    }
    switch (drive) {
    case 5:
    case 6:
        return false;
    default:
        return true;
    }
}

static void OnFatalFileError(CPath::Drive drive, const char*, long error, unsigned long flags) {
    if ((flags & FILE_FLAG_CAN_LACK_MEMORY) && error == -6007) {
        return;
    }

    switch (drive) {
    case CPath::DEVICE_NAND:
        switch (error) {
        case NAND_RESULT_ALLOC_FAILED:
            NErrMsg::Show(GetMessageOrEmpty(MESSAGE_NAND_FAILED), NErrMsg::EXIT_MENU);
            break;
        case NAND_RESULT_BUSY:
            NErrMsg::Show(GetMessageOrEmpty(MESSAGE_NAND_FAILED), NErrMsg::EXIT_MENU);
            break;
        case NAND_RESULT_CORRUPT:
            NErrMsg::Show(GetMessageOrEmpty(MESSAGE_NAND_CORRUPT), NErrMsg::EXIT_NONE);
            break;
        case NAND_RESULT_MAXBLOCKS:
            NErrMsg::Show(GetMessageOrEmpty(MESSAGE_ERROR), NErrMsg::EXIT_MENU);
            break;
        case NAND_RESULT_MAXFILES:
            NErrMsg::Show(GetMessageOrEmpty(MESSAGE_ERROR), NErrMsg::EXIT_MENU);
            break;
        case NAND_RESULT_UNKNOWN:
            NErrMsg::Show(GetMessageOrEmpty(MESSAGE_NAND_UNKNOWN), NErrMsg::EXIT_NONE);
            break;
        }
        if (!(flags & FILE_FLAG_OPTIONAL)) {
            NErrMsg::Show(GetMessageOrEmpty(MESSAGE_ERROR), NErrMsg::EXIT_MENU);
        }
        break;
    case 2 ... 511:
        switch (error) {
        case CNT_RESULT_AUTHENTICATION:
            NErrMsg::Show(GetMessageOrEmpty(MESSAGE_ERROR + !!IsAddedContent(drive)), NErrMsg::EXIT_MENU);
            break;
        case CNT_RESULT_CORRUPT:
            NErrMsg::Show(GetMessageOrEmpty(MESSAGE_NAND_CORRUPT), NErrMsg::EXIT_NONE);
            break;
        case CNT_RESULT_ECC_CRIT:
            NErrMsg::Show(GetMessageOrEmpty(MESSAGE_ERROR + !!IsAddedContent(drive)), NErrMsg::EXIT_MENU);
            break;
        case CNT_RESULT_UNKNOWN:
            NErrMsg::Show(GetMessageOrEmpty(MESSAGE_NAND_UNKNOWN), NErrMsg::EXIT_NONE);
            break;
        }
        if (!(flags & FILE_FLAG_OPTIONAL)) {
            if (IsAddedContent(drive)) {
                NErrMsg::Show(GetMessageOrEmpty(MESSAGE_ERROR_DISC), NErrMsg::EXIT_MENU);
            } else {
                NErrMsg::Show(GetMessageOrEmpty(MESSAGE_ERROR), NErrMsg::EXIT_MENU);
            }
        }
        break;
    case 512 ... 537:
    case CPath::DEVICE_NETWORK:
        if (!(flags & FILE_FLAG_OPTIONAL)) {
            OSPanic("main.cpp", 496, "fatal error\n");
        }
        break;
    default:
        break;
    }
}

struct MessageFile {
    const char* name;
    bool convertsEscapes;
};

// Two of the names start with the name of the series, which this project only writes in this form
#define MESSAGE_FILE_COUNT 9
extern const MessageFile gMessageFiles[MESSAGE_FILE_COUNT];
const MessageFile gMessageFiles[MESSAGE_FILE_COUNT] = {
    {"message_list.bmg", false},  {"localedef.bmg", false}, {"\x70okemon.bmg", false},
    {"\x70okemon_type.bmg", false}, {"zkn_type.bmg", false},  {"main.bmg", true},
    {"script.bmg", true},         {"wazaname.bmg", false},  {"wazadesc.bmg", false},
};

inline void AppendLoadedFile(FileList& files, const std::tr1::shared_ptr<CFileData>& file) {
    files.insert(files.end(), file);
}

namespace {

// Runs the game in a fiber, and the rest of the work of each frame
class CMain : public IGameLoopCallback {
public:
    CMain() { fiber_.reset(new CFiber(NULL, std::tr1::bind(&CMain::Run, this), 0x8000)); }
    ~CMain() {
        fiber_.reset();
        FreeColorConst();
        FreeIconCollection();
        HomeButton::Finish();
    }

    virtual BOOL ShouldContinue() { return true; }
    virtual void OnTimingLost() { Pad::SetDelay(1); }

    virtual void ReadInput() {
        UpdateFileSystem();
        Pad::Update();
        Controllers::Update();
        UpdateSound();
        HomeButton::Update();

        if (!HomeButton::IsOpen()) {
            if (!disconMsg_ || (disconMsg_->Calc(), !disconMsg_->IsOpen())) {
                if (IGameMap* map = GetActiveGameMap()) {
                    if (IPauseMenu* menu = map->GetPauseMenu()) {
                        menu->Calc();
                        menu->IsOpen();
                    }
                }
            }
        }

        if (ISaveManager* manager = ISaveManager::GetInstance()) {
            manager->Calc();
        }
        NResetMgr::Update();
    }

    virtual BOOL ShouldAdvance() const {
        if (disconMsg_) {
            if (disconMsg_->IsOpen()) {
                return false;
            }
        }
        if (IGameMap* map = GetActiveGameMap()) {
            if (IPauseMenu* menu = map->GetPauseMenu()) {
                if (menu->IsOpen()) {
                    return false;
                }
            }
        }
        return !HomeButton::IsOpen();
    }

    virtual void Advance() {
        fiber_->Resume();
        if (session_) {
            session_->Calc();
        }
        if (strapReminder_) {
            strapReminder_->Calc();
        }
    }

    virtual void PrepareDraw() {
        if (session_) {
            session_->CalcMtx();
        }
        if (disconMsg_) {
            disconMsg_->CalcMtx();
        }
        if (strapReminder_) {
            strapReminder_->CalcMtx();
        }
    }

    virtual void Draw() {
        if (session_) {
            session_->CalcView();
        }
        if (disconMsg_) {
            disconMsg_->CalcView();
        }
        if (strapReminder_) {
            strapReminder_->CalcView();
        }
    }

    virtual void FinishDraw() {
        GXSetDither(GX_TRUE);
        Display::ResetState();
        Display::SetPixelFormat(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
        GXInvalidateVtxCache();
        GXInvalidateTexAll();

        if (session_) {
            session_->Draw();
        }
        if (strapReminder_) {
            strapReminder_->Draw();
        }
        if (IGameMap* map = GetActiveGameMap()) {
            if (IPauseMenu* menu = map->GetPauseMenu()) {
                menu->Draw();
            }
        }
        if (disconMsg_) {
            disconMsg_->Draw();
        }
        if (ISaveManager* manager = ISaveManager::GetInstance()) {
            manager->Draw();
        }
        HomeButton::Draw();
        Display::CopyFrame();
    }

    virtual void ShowPicture() { Display::ShowFrame(); }

private:
    // The files that stay in memory during the whole game
    std::tr1::shared_ptr<FileList> LoadCommonFiles() {
        FileRequest requests[] = {
            {"5:/pii_1-151_387-492.arc", 0}, {"5:/item.arc", 0}, {"5:/game2d.arc", 0},
            {"5:/font.arc", 0}, {"5:/effect/main.breff", 0}, {"5:/effect/main.breft", 0},
            {"5:/sound/waza_p.brsar", 0},
        };
        return LoadKnownFiles(requests, sizeof(requests) / sizeof(requests[0]), true);
    }

    // The first font has the symbols that the others lack. The names with "_" are for the fonts without it.
    std::tr1::shared_ptr<FontMap> LoadFonts() {
        std::tr1::shared_ptr<FontMap> fonts(new FontMap);
        std::tr1::shared_ptr<nw4r::ut::Font> symbols;

        for (int i = 0; i < FONT_COUNT; i++) {
            std::string path(sFontPaths[i]);
            std::tr1::shared_ptr<nw4r::ut::Font> font;

            if (path[path.size() - 1] == 'a') {
                std::tr1::shared_ptr<CArchiveFontWithBuf> archiveFont(new CArchiveFontWithBuf);
                if (!archiveFont->Load(path.c_str(), true)) {
                    NErrMsg::Show(GetMessageOrEmpty(MESSAGE_ERROR), NErrMsg::EXIT_MENU);
                    continue;
                }
                font = archiveFont;
            } else {
                std::tr1::shared_ptr<CResFont> resFont(new CResFont);
                if (!resFont->Load(path.c_str(), true)) {
                    NErrMsg::Show(GetMessageOrEmpty(MESSAGE_ERROR), NErrMsg::EXIT_MENU);
                    continue;
                }
                font = resFont;
            }

            const char* name = path.c_str() + path.rfind('/') + 1;
            if (i == 0) {
                symbols = font;
                font->SetAlternateChar('?');
                (*fonts)[name] = font;
            } else if (strcmp(name, "fot_newrodin_pro_eb16.brfnt") == 0) {
                (*fonts)[name] = font;
                (*fonts)[std::string("_") + name] = font;
            } else {
                std::tr1::shared_ptr<nw4r::ut::PairFont> pair(new nw4r::ut::PairFont(symbols.get(), font.get()));
                (*fonts)[name] = pair;
                (*fonts)[std::string("_") + name] = font;
            }
        }
        return fonts;
    }

    void Run() {
        std::tr1::shared_ptr<CDisablePadRumble> disableRumble(new CDisablePadRumble);
        CFiber::YieldReady();
        strapReminder_ = CreateStrapReminder(true);

        const char* locale;
        switch (GetGameRegion()) {
        case REGION_JAPAN:
            locale = "ja_JP";
            break;
        case REGION_USA:
            locale = "en_US";
            break;
        case REGION_EUROPE:
            locale = GetConsoleLocale();
            break;
        }

        char manualPath[64];
        snprintf(manualPath, sizeof(manualPath), "5:/%s/hbm.arc/man.brres", locale);
        {
            CHBMParam param;
            param.SetFolder("2:");
            param.SetSoundFolder("3:");
            param.SetManualFolder("4:");
            param.SetNoSaveMessagePath("5:/hbm.arc/home_nosave.csv");
            param.SetMessagePath("5:/hbm.arc/home.csv");
            param.SetManualMessagePath("5:/hbm.arc/network.csv");
            param.SetManualImagePath(manualPath);
            param.SetManualImageName("man");
            param.SetFlags(CHBMParam::FLAG_NOSAVE_ALL | CHBMParam::FLAG_KEEP_FILES);
            param.SetOpenCallback(OnHomeButtonOpen);
            param.SetCloseCallback(OnHomeButtonClose);
            HomeButton::Init(param, true);
        }

        std::tr1::shared_ptr<CDisableHBM> disableHomeButton(new CDisableHBM);
        std::tr1::shared_ptr<FileList> files = LoadCommonFiles();
        {
            std::tr1::shared_ptr<FileList> layouts = LoadLocalizedFiles(NULL, "game2d.arc", 0, true, NULL);
            files->insert(files->end(), layouts->begin(), layouts->end());
            std::tr1::shared_ptr<FileList> items = LoadLocalizedFiles(NULL, "item.arc", 0, true, NULL);
            files->insert(files->end(), items->begin(), items->end());
            std::tr1::shared_ptr<FileList> scripts = LoadLocalizedFiles(NULL, "script.arc", 0, true, NULL);
            files->insert(files->end(), scripts->begin(), scripts->end());
        }

        for (int i = 0; i < MESSAGE_FILE_COUNT; i++) {
            char path[64];
            snprintf(path, sizeof(path), "5:/%s/msg.arc/%s", GetGameLocale(), gMessageFiles[i].name);
            bool convertsEscapes = gMessageFiles[i].convertsEscapes;
            std::tr1::shared_ptr<CFileData> file = LoadFile(path, 0, true);
            AppendLoadedFile(*files.operator->(), file);
            std::tr1::shared_ptr<CMsgRes> messages(new CMsgRes(file->GetData(), convertsEscapes));
            SetMessageFile(messages->GetGroupId(), messages);
        }

        std::tr1::shared_ptr<FontMap> fonts = LoadFonts();
        SetDefaultFonts(fonts);
        NErrMsg::SetFonts(fonts);
        CreateColorConst(true);
        CreateIconCollection(true);

        nw4r::ef::Resource* effects = nw4r::ef::Resource::GetInstance();
        {
            std::tr1::shared_ptr<CFileData> file;
            file = LoadFile("5:/effect/main.breff", 0, true);
            effects->Add(static_cast<u8*>(file->GetData()));
            file = LoadFile("5:/effect/main.breft", 0, true);
            effects->AddTexture(static_cast<u8*>(file->GetData()));
            effects->RelocateCommand();
        }
        LoadSoundArchive("5:/sound/waza_p.brsar");

        strapReminder_->Finish();
        strapReminder_.reset();
        disableHomeButton.reset();

        saveManager_ = ISaveManager::Create();
        saveManager_->Load();
        saveManager_.reset();
        disableRumble.reset();
        disconMsg_ = CreateDisconMsg(true);

        while (true) {
            RunSessions();
        }
    }

    void RunSessions() {
        session_ = ITitleSession::Create();
        session_->Run();
        session_.reset();

        session_ = IGameSession::Create(disconMsg_.get());
        session_->Run();
        session_.reset();
    }

    enum { FONT_COUNT = 6 };
    static const char* sFontPaths[FONT_COUNT];

    std::tr1::shared_ptr<ISession> session_;
    std::tr1::shared_ptr<CFiber> fiber_;
    std::tr1::shared_ptr<IDisconMsg> disconMsg_;
    std::tr1::shared_ptr<ISaveManager> saveManager_;
    std::tr1::shared_ptr<IStrapReminder> strapReminder_;
};

const char* CMain::sFontPaths[FONT_COUNT] = {
    "5:/font.arc/fot_extensions.brfnt",      "5:/font.arc/fot_newrodin_pro_eb16.brfnt",
    "5:/font.arc/fot_newrodin_pro_eb.brfnt", "5:/font.arc/fot_rocknroll_std.brfnt",
    "5:/font.arc/fot_wanpaku_b.brfnt",       "5:/font.arc/fot_wanpaku_b_hd.brfnt",
};

} // namespace

// Defined after the function that uses them
extern const void* const gErrorMessages[];
extern const DateMessages gDateMessages;
extern const TimeMessages gTimeMessages;

static void LoadErrorMessages() {
    InitMessages(32);
    SetDateMessages(gDateMessages);
    SetTimeMessages(gTimeMessages);

    const void* file;
    if (GetGameRegion() == REGION_EUROPE && GetGameLanguage() == static_cast<u32>(SC_LANG_ENGLISH)) {
        file = gErrorMessagesEnglishEurope;
    } else {
        file = gErrorMessages[GetGameLanguage()];
    }
    std::tr1::shared_ptr<CMsgRes> messages(new CMsgRes(const_cast<void*>(file), true));
    SetMessageFile(messages->GetGroupId(), messages);
}

// By the language of the console
const void* const gErrorMessages[] = {
    gErrorMessagesJapanese, gErrorMessagesEnglish, gErrorMessagesGerman,
    gErrorMessagesFrench,   gErrorMessagesSpanish, gErrorMessagesItalian,
};

const DateMessages gDateMessages = {
    0x2000C, 0x20000, 0x20034, 0x20035, 0x20032, 0x20033, 0x20038, 0x2001F, 0x20026, 0x20018, 0x20036,
};
const TimeMessages gTimeMessages = {
    0x20041, 0x20042, 0x2003A, 0x2003B, 0x2003E, 0x2003C, 0x2003D, 0x20040,
};

// `main` calls it, although functions of this size are usually part of their callers
inline __declspec(noinline) void FileSystemConfig::SetErrorHandler(const FileErrorHandler& handler) {
    errorHandler = handler;
}

void main() {
    CNTInit();
    DVDInit();
    Memory::Init();
    Display::Init(NULL);
    nw4r::lyt::LytInit();
    nw4r::lyt::Layout::SetAllocator(GetGameAllocator());
    SetLayoutErrorHandler(OnLayoutError);
    Random::Init();
    Pad::Init(Pad::GetSampleInterval(), CHANNEL_COUNT);
    for (int i = 0; i < CHANNEL_COUNT; i++) {
        KPADDisableDPD(i);
    }
    Controllers::Init();

    switch (GetGameLanguage()) {
    case SC_LANG_ENGLISH:
    case SC_LANG_GERMAN:
    case SC_LANG_FRENCH:
    case SC_LANG_SPANISH:
    case SC_LANG_ITALIAN:
    case SC_LANG_DUTCH:
        SetTextLocale(0);
        break;
    case SC_LANG_JAPANESE:
        SetTextLocale(1);
        break;
    case SC_LANG_KOREAN:
        SetTextLocale(3);
        break;
    case SC_LANG_TRADITIONAL_CHINESE:
        SetTextLocale(4);
        break;
    case SC_LANG_SIMPLIFIED_CHINESE:
        SetTextLocale(5);
        break;
    }

    Controllers::EnableExtensions(GetGameRegion() != REGION_USA);
    LoadErrorMessages();
    NResetMgr::Init();
    NResetMgr::AddCallback(reinterpret_cast<void (*)()>(CNTShutdown), -33);

    {
        FileSystemConfig config;
        CPath path;
        path.SetDevice(CPpuEngine::GetScriptFolder());
        config.SetErrorHandler(OnFatalFileError);
        config.usesDrives = (CPath::DEVICE_FIRST_DRIVE <= path.GetDevice() && path.GetDevice() < 538) ||
                            path.GetDevice() == CPath::DEVICE_NETWORK;
        InitFileSystem(config);
    }

    FAInit(0x20000);
    InitEffects(500, 1000, 1000, 10000, 32);
    InitSound(0x204C0, 0, 0x2EE80);
    InitWorkBuffers();
    NErrMsg::Init(gErrorLayoutArchive, "fatal_errmsg", "fot_wanpaku_b.brfnt", 0x2910, 0x100);
    NErrMsg::AddCallback(OnErrorStart, 2);
    NErrMsg::AddCallback(OnErrorFrame, 1);
    InitRemoteMemory();
    InitLocalizedFiles();

    {
        CMain callback;
        RunMainLoop(&callback);
    }

    ShutdownLocalizedFiles();
    ShutdownRemoteMemory();
    DeleteWorkBuffers();
    ShutdownSound();
    QuitEffects();
    ShutdownFileSystem();
    Controllers::Shutdown();
    Random::Quit();
}
