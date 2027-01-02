#include "game/core/Compression.h"
#include "game/core/MainLoop.h"
#include "game/core/Memory.h"
#include "game/core/NResetMgr.h"
#include "game/graphics/Draw2D.h"
#include "game/input/Pad.h"
#include "game/io/CFileData.h"
#include "game/text/Locale.h"
#include "game/ui/CDisableHBM.h"
#include "game/ui/HomeButton.h"
#include "nw4r/g3d.h"
#include "revolution/gx/GXVertex.h"
#include "revolution/os.h"
#include "revolution/sc.h"
#include "revolution/tpl.h"
#include "revolution/vi.h"
#include <algorithm>
#include <memory>
#include <string.h>

namespace {

#define MENU_MEMORY_SIZE 0x80000
#define SOUND_MEMORY_SIZE 0x18700

struct InitSoundData {
    std::tr1::shared_ptr<u8> archive;
    std::tr1::shared_ptr<u8> memory;
};

struct InitHomeButtonInfoData {
    std::tr1::shared_ptr<u8> layout;
    std::tr1::shared_ptr<u8> manualLayout;
    std::tr1::shared_ptr<u8> speakerSounds;
    std::tr1::shared_ptr<CFileData> message;
    std::tr1::shared_ptr<CFileData> manualMessage;
    std::tr1::shared_ptr<CFileData> config;
    std::tr1::shared_ptr<u8> memory;
    std::tr1::shared_ptr<CFileData> manualImage;
};

// The icon that tells the player that the menu cannot open now
enum IconState {
    ICON_APPEARING,
    ICON_VISIBLE,
    ICON_DISAPPEARING,
};

#define ICON_FADE_TIME 250.0f // In milliseconds
#define ICON_VISIBLE_TIME 1000.0f

KPADStatus sRemotes[WPAD_MAX_CONTROLLERS];
KPADStatus sMenuRemotes[WPAD_MAX_CONTROLLERS]; // What the library sees
std::tr1::shared_ptr<CHBMParam> spParam;
std::tr1::shared_ptr<CFileData> spIcon;
std::tr1::shared_ptr<InitSoundData> spSound;
std::tr1::shared_ptr<InitHomeButtonInfoData> spInfo;
HBMDataInfo sInfo;
HBMDataInfoEx sInfoEx;
HBMControllerData sControllers;
Vec2 sPointers[WPAD_MAX_CONTROLLERS]; // Nothing reads them
BOOL sIsOpen;
BOOL sIsIconVisible;
s8 sIconState;
u32 sIconStart;
u8 sIconAlpha;
bool sIsInitialized;
int sDisableCount;
BOOL sIsIconDisabled; // Nothing sets it
std::tr1::shared_ptr<NResetMgr::CDisable> spDisableReset;

// The pictures of the library, for each format of the TV
#define HOME_BUTTON_MODE(tvMode, x, y, width, height)                                                                 \
    {                                                                                                                 \
        tvMode, 608, 456, height, x, y, width, height, VI_XFBMODE_DF, GX_FALSE, GX_FALSE,                             \
            {{6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}},         \
            {8, 8, 10, 12, 10, 8, 8},                                                                                 \
    }

GXRenderModeObj sNormalModes[] = {
    HOME_BUTTON_MODE(VI_TVMODE(VI_NTSC, VI_INTERLACE), 25, 12, 670, 456),
    HOME_BUTTON_MODE(VI_TVMODE(VI_PAL, VI_INTERLACE), 25, 16, 670, 542),
};
GXRenderModeObj sWideModes[] = {
    HOME_BUTTON_MODE(VI_TVMODE(VI_NTSC, VI_INTERLACE), 17, 12, 686, 456),
    HOME_BUTTON_MODE(VI_TVMODE(VI_PAL, VI_INTERLACE), 19, 16, 682, 542),
};

int OnSound(int, int) {
    return HBM_SOUND_PLAY;
}

// Nothing uses this one and the next
std::string GetMenuPath(const CHBMParam& param, const char* name) {
    return param.GetFolder() + name;
}

std::tr1::shared_ptr<CFileData> OpenMenuFile(const char* path, u32 flags) {
    return OpenFile(path, flags);
}

std::tr1::shared_ptr<CFileData> OpenMenuFile(const char* name) {
    return OpenMenuFile((spParam->GetFolder() + name).c_str(), 0);
}

inline bool IsWide() {
    return SCGetAspectRatio() == SC_ASPECT_RATIO_16_9;
}

} // namespace

namespace HomeButton {

void SetUpCoordinates() {
    const BOOL isWide = IsWide();
    const BOOL isPal = VIGetTvFormat() == VI_PAL;
    const GXRenderModeObj* mode = nw4r::g3d::G3DState::GetRenderModeObj();

    const GXRenderModeObj* menuMode;
    float width;
    float height;
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    if (!isWide) {
        menuMode = &sNormalModes[isPal];
        height = 456.0f;
        width = 608.0f;
    } else {
        menuMode = &sWideModes[isPal];
        height = 456.0f;
        width = 832.0f;
        scaleX = 0.9558499f;
    }
    width = scaleX * (width * mode->viWidth / menuMode->viWidth);
    height = scaleY * (height * mode->viHeight / menuMode->viHeight);

    Mtx44 projection;
    C_MTXOrtho(projection, height / 2.0f, -height / 2.0f, -width / 2.0f, width / 2.0f, 0.0f, 500.0f);
    GXSetProjection(projection, GX_ORTHOGRAPHIC);
}

} // namespace HomeButton

namespace {

inline GXColor GetIconColor(u8 alpha) {
    GXColor color = {255, 255, 255, 0};
    color.a = alpha;
    return color;
}

void DrawIcon(u8 alpha) {
    Mtx view;
    PSMTXIdentity(view);
    GXLoadPosMtxImm(view, GX_PNMTX1);
    GXSetCurrentMtx(GX_PNMTX1);

    GXClearVtxDesc();
    GXSetVtxAttrFmt(GX_VTXFMT5, GX_VA_POS, GX_POS_XY, GX_S16, 0);
    GXSetVtxAttrFmt(GX_VTXFMT5, GX_VA_TEX0, GX_TEX_ST, GX_S16, 0);
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);

    // The color of the texture and the product of the two alphas
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumTexGens(1);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetNumTevStages(1);
    GXSetTevColor(GX_TEVREG0, GetIconColor(alpha));
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_A0, GX_CA_TEXA, GX_CA_ZERO);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE, GX_TEVPREV);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXSetZMode(GX_FALSE, GX_LEQUAL, GX_FALSE);

    GXTexObj texture;
    TPLGetGXTexObjFromPalette(static_cast<TPLPalette*>(spIcon->GetData()), &texture, 0);
    GXLoadTexObj(&texture, GX_TEXMAP0);

    GXBegin(GX_QUADS, GX_VTXFMT5, 4);
    GXPosition2s16(-256, 132);
    GXTexCoord2s16(0, 1);
    GXPosition2s16(-256, 188);
    GXTexCoord2s16(0, 0);
    GXPosition2s16(-200, 188);
    GXTexCoord2s16(1, 0);
    GXPosition2s16(-200, 132);
    GXTexCoord2s16(1, 1);
    GXEnd();
}

void InitHomeButtonInfo(HBMDataInfo* info, HBMDataInfoEx* infoEx, int background) {
    if (spInfo) {
        return;
    }
    spInfo.reset(new InitHomeButtonInfoData);
    InitHomeButtonInfoData* data = spInfo.get();

    info->region = GetConsoleLanguage();
    std::string layoutPath;
    std::string manualLayoutPath;
    switch (info->region) {
        case SC_LANG_JAPANESE:
            layoutPath = spParam->GetFolder() + "/HomeButton3/LZ77_homeBtn.arc";
            manualLayoutPath = spParam->GetManualFolder() + "/HomeButton3/LZ77_homeBtn_nwm_jpn.arc";
            break;
        case SC_LANG_ENGLISH:
            layoutPath = spParam->GetFolder() + "/HomeButton3/LZ77_homeBtn_ENG.arc";
            manualLayoutPath = spParam->GetManualFolder() + "/HomeButton3/LZ77_homeBtn_nwm_eng.arc";
            break;
        case SC_LANG_GERMAN:
            layoutPath = spParam->GetFolder() + "/HomeButton3/LZ77_homeBtn_GER.arc";
            manualLayoutPath = spParam->GetManualFolder() + "/HomeButton3/LZ77_homeBtn_nwm_ger.arc";
            break;
        case SC_LANG_FRENCH:
            layoutPath = spParam->GetFolder() + "/HomeButton3/LZ77_homeBtn_FRA.arc";
            manualLayoutPath = spParam->GetManualFolder() + "/HomeButton3/LZ77_homeBtn_nwm_fra.arc";
            break;
        case SC_LANG_SPANISH:
            layoutPath = spParam->GetFolder() + "/HomeButton3/LZ77_homeBtn_SPA.arc";
            manualLayoutPath = spParam->GetManualFolder() + "/HomeButton3/LZ77_homeBtn_nwm_spa.arc";
            break;
        case SC_LANG_ITALIAN:
            layoutPath = spParam->GetFolder() + "/HomeButton3/LZ77_homeBtn_ITA.arc";
            manualLayoutPath = spParam->GetManualFolder() + "/HomeButton3/LZ77_homeBtn_nwm_ita.arc";
            break;
        case SC_LANG_DUTCH:
            layoutPath = spParam->GetFolder() + "/HomeButton3/LZ77_homeBtn_NED.arc";
            manualLayoutPath = spParam->GetManualFolder() + "/HomeButton3/LZ77_homeBtn_nwm_ned.arc";
            break;
        default:
            info->region = SC_LANG_JAPANESE;
            layoutPath = spParam->GetFolder() + "/HomeButton3/LZ77_homeBtn.arc";
            manualLayoutPath = spParam->GetManualFolder() + "/HomeButton3/LZ77_homeBtn_nwm_jpn.arc";
            break;
    }

    std::tr1::shared_ptr<CFileData> layout = OpenMenuFile(layoutPath.c_str(), FILE_FLAG_TOP_DOWN);
    std::tr1::shared_ptr<CFileData> manualLayout = OpenMenuFile(manualLayoutPath.c_str(), FILE_FLAG_TOP_DOWN);
    std::tr1::shared_ptr<CFileData> speakerSounds =
        OpenMenuFile((spParam->GetFolder() + "/HomeButton3/Huf8_SpeakerSe.arc").c_str(), FILE_FLAG_TOP_DOWN);
    std::tr1::shared_ptr<CFileData> message;
    if (spParam->HasFlags(CHBMParam::FLAG_NOSAVE_MENU | CHBMParam::FLAG_NOSAVE_RESET | CHBMParam::FLAG_NOSAVE_ALL)) {
        message = OpenMenuFile(spParam->GetNoSaveMessagePath(), 0);
    } else {
        message = OpenMenuFile(spParam->GetMessagePath(), 0);
    }
    std::tr1::shared_ptr<CFileData> manualMessage = OpenMenuFile(spParam->GetManualMessagePath(), 0);
    std::tr1::shared_ptr<CFileData> config =
        OpenMenuFile((spParam->GetFolder() + "/HomeButton3/config.txt").c_str(), 0);

    layout->WaitFor(background);
    data->layout = DecompressLZ(layout->GetData());
    info->layoutBuf = data->layout.get();

    manualLayout->WaitFor(background);
    data->manualLayout = DecompressLZ(manualLayout->GetData());
    infoEx->layoutBuf = data->manualLayout.get();

    speakerSounds->WaitFor(background);
    data->speakerSounds = DecompressHuffman(speakerSounds->GetData());
    info->spkSeBuf = data->speakerSounds.get();

    message->WaitFor(background);
    data->message = message;
    info->msgBuf = data->message->GetData();

    manualMessage->WaitFor(background);
    data->manualMessage = manualMessage;
    infoEx->msgBuf = data->manualMessage->GetData();

    config->WaitFor(background);
    data->config = config;
    info->configBuf = data->config->GetData();
    info->configBufSize = data->config->GetSize();

    info->sound_callback = OnSound;
    info->backFlag = 0;
    info->cursor = 0;
    info->adjust.x = 1.0f;
    info->adjust.y = 1.0f;
    info->frameDelta = spParam->GetFrameRate() / 60.0f;
    data->memory.reset(static_cast<u8*>(Memory::AllocFromMEM2(MENU_MEMORY_SIZE)), Memory::Free);
    info->mem = data->memory.get();
    info->memSize = MENU_MEMORY_SIZE;
    info->pAllocator = NULL;

    info->messageFlag = 0;
    if (spParam->HasFlags(CHBMParam::FLAG_NOSAVE_MENU)) {
        info->messageFlag |= HBM_MESSAGE_NOSAVE_MENU;
    }
    if (spParam->HasFlags(CHBMParam::FLAG_NOSAVE_RESET)) {
        info->messageFlag |= HBM_MESSAGE_NOSAVE_RESET;
    }
    if (spParam->HasFlags(CHBMParam::FLAG_NOSAVE_ALL)) {
        info->messageFlag |= HBM_MESSAGE_NOSAVE_ALL;
    }

    data->manualImage = OpenMenuFile(spParam->GetManualImagePath(), 0);
    data->manualImage->Wait();
    nw4r::g3d::ResFile file(data->manualImage->GetData());
    nw4r::g3d::ResTex texture(file.GetResTex(spParam->GetManualImageName()));
    float minLod;
    float maxLod;
    GXBool mipmap;
    texture.GetTexObjParam(&infoEx->imageBuf, &infoEx->imageWidth, &infoEx->imageHeight, &infoEx->imageFormat, &minLod,
                           &maxLod, &mipmap);
}

void InitSound(bool background) {
    if (spSound) {
        return;
    }
    spSound.reset(new InitSoundData);
    InitSoundData* data = spSound.get();

    std::tr1::shared_ptr<CFileData> file = OpenMenuFile(
        (spParam->GetSoundFolder() + "/HomeButtonSe/Huf8_HomeButtonSe.arc").c_str(), FILE_FLAG_TOP_DOWN);
    file->WaitFor(background);
    data->archive = DecompressHuffman(file->GetData());
    data->memory.reset(static_cast<u8*>(Memory::AllocFromMEM2(SOUND_MEMORY_SIZE)), Memory::Free);
}

#define CURSOR_SPEED (9.0f / 256.0f)
#define CURSOR_DIAGONAL_SPEED (CURSOR_SPEED * 0.7071f)

// Moves the hand of the menu with the directions of the Classic Controller. Returns whether it moved.
bool MoveCursor(u32 buttons, Vec2* position) {
    switch (buttons &
            (WPAD_CL_BUTTON_UP | WPAD_CL_BUTTON_LEFT | WPAD_CL_BUTTON_DOWN | WPAD_CL_BUTTON_RIGHT)) {
        case WPAD_CL_BUTTON_UP:
            position->y -= CURSOR_SPEED;
            break;
        case WPAD_CL_BUTTON_LEFT:
            position->x -= CURSOR_SPEED;
            break;
        case WPAD_CL_BUTTON_DOWN:
            position->y += CURSOR_SPEED;
            break;
        case WPAD_CL_BUTTON_RIGHT:
            position->x += CURSOR_SPEED;
            break;
        case WPAD_CL_BUTTON_UP | WPAD_CL_BUTTON_LEFT:
            position->y -= CURSOR_DIAGONAL_SPEED;
            position->x -= CURSOR_DIAGONAL_SPEED;
            break;
        case WPAD_CL_BUTTON_UP | WPAD_CL_BUTTON_RIGHT:
            position->y -= CURSOR_DIAGONAL_SPEED;
            position->x += CURSOR_DIAGONAL_SPEED;
            break;
        case WPAD_CL_BUTTON_DOWN | WPAD_CL_BUTTON_LEFT:
            position->y += CURSOR_DIAGONAL_SPEED;
            position->x -= CURSOR_DIAGONAL_SPEED;
            break;
        case WPAD_CL_BUTTON_DOWN | WPAD_CL_BUTTON_RIGHT:
            position->y += CURSOR_DIAGONAL_SPEED;
            position->x += CURSOR_DIAGONAL_SPEED;
            break;
        default:
            return false;
    }
    position->x = nw4r::ut::Clamp(position->x, -1.0f, 1.0f);
    position->y = nw4r::ut::Clamp(position->y, -1.0f, 1.0f);
    return true;
}

// The same with the left stick
inline bool MoveCursorWithStick(float stickX, float stickY, Vec2* position) {
    float x = stickX / (256.0f / 9.0f);
    float y = stickY / (256.0f / 9.0f);
    x = nw4r::ut::Clamp(x, -1.0f, 1.0f);
    y = nw4r::ut::Clamp(y, -1.0f, 1.0f);
    if (x == 0.0f && y == 0.0f) {
        return false;
    }
    position->x = nw4r::ut::Clamp(position->x + x, -1.0f, 1.0f);
    position->y = nw4r::ut::Clamp(position->y - y, -1.0f, 1.0f);
    return true;
}

inline void OpenIcon(const char* path) {
    spIcon = OpenMenuFile(path, 0);
}

inline bool CanOpen() {
    return sDisableCount == 0 && NResetMgr::IsEnabled();
}

inline void ShowIcon() {
    sIconState = ICON_APPEARING;
    sIsIconVisible = TRUE;
    sIconStart = OSGetTick();
    sIconAlpha = 0;
}

inline void DeleteMenu() {
    HBMDelete();
    HBMDeleteSound();
}

} // namespace

CHBMParam::CHBMParam() : flags_(0), frameRate_(60.0f) {}

CHBMParam::~CHBMParam() {}

namespace HomeButton {

bool Init(const CHBMParam& param, bool background) {
    if (sIsInitialized) {
        return true;
    }
    spParam.reset(new CHBMParam(param));

    OpenIcon((spParam->GetFolder() + "/HomeButton3/homeBtnIcon.tpl").c_str());
    spIcon->WaitFor(background);
    TPLBind(static_cast<TPLPalette*>(spIcon->GetData()));

    if (spParam->HasFlags(CHBMParam::FLAG_KEEP_FILES)) {
        InitHomeButtonInfo(&sInfo, &sInfoEx, background);
        InitSound(background);
    }
    sIsInitialized = true;
    return true;
}

void Finish() {
    if (!sIsInitialized) {
        return;
    }
    if (IsOpen()) {
        DeleteMenu();
        sIsOpen = FALSE;
        spDisableReset.reset();
    }
    spSound.reset();
    spInfo.reset();
    spIcon.reset();
    spParam.reset();
    sIsInitialized = false;
}

void Update() {
    if (!sIsInitialized) {
        return;
    }

    int errors[WPAD_MAX_CONTROLLERS];
    int* error = errors;
    HBMKPadData* controller = sControllers.wiiCon;
    KPADStatus* remote = sRemotes;
    KPADStatus* menuRemote = sMenuRemotes;
    for (int i = 0; i < WPAD_MAX_CONTROLLERS; error++, controller++, remote++, menuRemote++, i++) {
        u32 extension;
        *error = Pad::ProbeWiiRemote(i, &extension);
        controller->use_devtype = extension;
        *remote = *Pad::GetWiiRemote(i);
        *menuRemote = *remote;
        if (spParam->HasFlags(CHBMParam::FLAG_IGNORE_CLASSIC) && controller->use_devtype == WPAD_DEV_CLASSIC) {
            controller->use_devtype = WPAD_DEV_CORE;
        }

        if (*error == WPAD_ERR_BUSY || *error == WPAD_ERR_TRANSFER || *error == WPAD_ERR_INVALID ||
            *error == WPAD_ERR_CORRUPTED || *error == WPAD_ERR_NONE) {
            controller->kpad = menuRemote;
            const bool movedWithButtons = MoveCursor(menuRemote->ex_status.cl.hold, &controller->pos);
            const bool movedWithStick = MoveCursorWithStick(
                controller->kpad->ex_status.cl.lstick.x, controller->kpad->ex_status.cl.lstick.y, &controller->pos);
            const bool moved = movedWithButtons | movedWithStick;
            if (!moved && controller->kpad->dpd_valid_fg > 0) {
                controller->pos.x = controller->kpad->pos.x;
                controller->pos.y = controller->kpad->pos.y;
            }
        } else {
            controller->kpad = NULL;
            memset(menuRemote, 0, sizeof(*menuRemote));
        }
    }

    if (!sIsOpen) {
        bool opened;
        const BOOL wasIconVisible = sIsIconVisible;
        if (!wasIconVisible) {
            opened = false;
            for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                if (errors[i] == WPAD_ERR_NONE &&
                    (sMenuRemotes[i].trig == WPAD_BUTTON_HOME ||
                     (!spParam->HasFlags(CHBMParam::FLAG_IGNORE_CLASSIC) &&
                      sMenuRemotes[i].ex_status.cl.trig == WPAD_CL_BUTTON_HOME))) {
                    if (CanOpen()) {
                        opened = true;
                        sIsOpen = TRUE;
                        spDisableReset.reset(new NResetMgr::CDisable);
                        if (spParam->GetOpenCallback()) {
                            spParam->GetOpenCallback()();
                        }
                    } else if (!sIsIconDisabled) {
                        sIsIconVisible = TRUE;
                    }
                    break;
                }
            }
            if (!wasIconVisible && sIsIconVisible) {
                ShowIcon();
            }

            if (opened) {
                for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                    sControllers.wiiCon[i].pos.x = 0.0f;
                    sControllers.wiiCon[i].pos.y = 0.0f;
                    sControllers.wiiCon[i].use_devtype = WPAD_DEV_CORE;
                }
                InitHomeButtonInfo(&sInfo, &sInfoEx, false);
                if (!IsWide()) {
                    sInfo.adjust.x = 1.0f;
                    sInfo.adjust.y = 1.0f;
                } else {
                    sInfo.adjust.x = 832.0f / 608.0f;
                    sInfo.adjust.y = 1.0f;
                }
                HBMCreate(&sInfo);
                HBMCreateInfoEx(&sInfoEx);
                HBMInit();
                HBMSetAdjustFlag(TRUE);
                InitSound(false);
                HBMCreateSound(spSound->archive.get(), spSound->memory.get(), SOUND_MEMORY_SIZE);
                gIgnoreLateFrame = true;
                for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                    WPADControlSpeaker(i, WPAD_SPEAKER_ON, NULL);
                }
            }
        }
    }

    if (sIsOpen) {
        HBMUpdateSound();
        if (HBMCalc(&sControllers) >= 0) {
            OSReport("Select Btn:%d\n", HBMGetSelectBtnNum());
            OSReport("Reassigned:%d\n", HBMIsReassignedControllers());
            HBMSelectBtnNum button = HBMGetSelectBtnNum();
            DeleteMenu();
            if (!spParam->HasFlags(CHBMParam::FLAG_KEEP_FILES)) {
                spSound.reset();
                spInfo.reset();
            }
            sIsOpen = FALSE;
            spDisableReset.reset();

            if (button == HBM_SELECT_HOMEBTN) {
                for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                    WPADControlSpeaker(i, WPAD_SPEAKER_ON, NULL);
                    WPADControlSpeaker(i, WPAD_SPEAKER_PLAY, NULL);
                }
            }

            bool isDone = false;
            if (spParam->GetCloseCallback()) {
                isDone = spParam->GetCloseCallback()(button);
            }
            if (!isDone) {
                switch (button) {
                    case HBM_SELECT_BTN1:
                        OSReport("Return to WiiMenu.\n");
                        NResetMgr::RequestMenu();
                        break;
                    case HBM_SELECT_BTN2:
                        OSReport("Reset.\n");
                        NResetMgr::RequestRestart(0);
                        break;
                    case HBM_SELECT_BTN4:
                        OSReport("Jump to NetworkManual.\n");
                        NResetMgr::RequestManual("lmv");
                        break;
                }
            }
        }
    }

    const GXRenderModeObj* mode = nw4r::g3d::G3DState::GetRenderModeObj();
    for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        if (errors[i] == WPAD_ERR_NONE && sControllers.wiiCon[i].kpad != NULL && !sIsOpen) {
            if (sRemotes[i].dev_type == WPAD_DEV_CLASSIC) {
                sPointers[i] = sControllers.wiiCon[i].pos;
            } else {
                sPointers[i] = sControllers.wiiCon[i].kpad->pos;
            }
            sPointers[i].x *= 0.5f * mode->fbWidth;
            sPointers[i].y *= 0.5f * mode->xfbHeight;
            sPointers[i].x *= sInfo.adjust.x;
            sPointers[i].y *= sInfo.adjust.y;
        }
    }

    // The RESET and POWER buttons
    // With IsOpen() the compiler uses other registers
    if ((sIsInitialized && sIsOpen) != false && NResetMgr::IsRestartRequested()) {
        NResetMgr::CancelRestart();
        HBMStartBlackOut();
    }
    // With IsOpen() the compiler uses other registers
    if ((sIsInitialized && sIsOpen) != false && NResetMgr::IsShutdownRequested()) {
        HBMStartBlackOut();
    }
}

void Draw() {
    if (!sIsInitialized) {
        return;
    }

    Mtx view;
    PSMTXIdentity(view);
    GXLoadPosMtxImm(view, GX_PNMTX1);
    SetUpCoordinates();

    GXSetCullMode(GX_CULL_NONE);
    GXClearVtxDesc();
    GXSetVtxAttrFmt(GX_VTXFMT4, GX_VA_POS, GX_POS_XY, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT4, GX_VA_CLR0, GX_CLR_RGB, GX_RGB8, 0);
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetBlendMode(GX_BM_NONE, GX_BL_ZERO, GX_BL_ZERO, GX_LO_CLEAR);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetCurrentMtx(GX_PNMTX1);

    if (sIsOpen) {
        HBMDraw();

        // Hides the borders of the picture, which the menu does not cover
        const GXRenderModeObj* mode = nw4r::g3d::G3DState::GetRenderModeObj();
        const float width = mode->fbWidth;
        const float height = mode->efbHeight;
        Draw2D::SetUpOverlayMaterial();
        Draw2D::SetUpScreenCoordinates();
        nw4r::ut::Color color(0, 0, 0, 255);
        Draw2D::FillRectangle(0.0f, 0.0f, width, 11.0f, -0.1f, color);
        Draw2D::FillRectangle(0.0f, height - 5.0f, width, 5.0f, -0.1f, color);
    }

    if (!sIsOpen && sIsIconVisible) {
        const float time = OSTicksToMilliseconds(OSGetTick() - sIconStart);
        switch (sIconState) {
            case ICON_APPEARING:
                sIconAlpha = 255.9f * (time / ICON_FADE_TIME);
                if (time >= ICON_FADE_TIME) {
                    sIconStart = OSGetTick();
                    sIconState = ICON_VISIBLE;
                    sIconAlpha = 255;
                }
                break;
            case ICON_VISIBLE:
                if (time >= ICON_VISIBLE_TIME) {
                    sIconStart = OSGetTick();
                    sIconState = ICON_DISAPPEARING;
                }
                break;
            case ICON_DISAPPEARING:
                sIconAlpha = 255.9f * ((ICON_FADE_TIME - time) / ICON_FADE_TIME);
                if (time >= ICON_FADE_TIME) {
                    sIconAlpha = 0;
                    sIsIconVisible = FALSE;
                }
                break;
        }
        DrawIcon(sIconAlpha);
    }

    nw4r::g3d::G3DState::Invalidate();
}

bool IsOpen() {
    return sIsInitialized && sIsOpen;
}

} // namespace HomeButton

CDisableHBM::CDisableHBM() {
    sDisableCount++;
}

CDisableHBM::~CDisableHBM() {
    sDisableCount = std::max(0, --sDisableCount);
    if (sDisableCount == 0) {
        NResetMgr::IsEnabled(); // Does nothing with the result
    }
}
