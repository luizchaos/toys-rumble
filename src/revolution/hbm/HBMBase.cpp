#include "revolution/hbm/HBMBase.h"

#include "nw4hbm/lyt_group.h"
#include "nw4hbm/math.h"
#include "revolution/gx/GXVertex.h"
#include "revolution/hbm/HBMAnmController.h"
#include "revolution/hbm/HBMAxSound.h"
#include "revolution/hbm/HBMCommon.h"
#include "revolution/hbm/HBMController.h"
#include "revolution/hbm/HBMRemoteSpk.h"
#include "revolution/mtx.h"
#include "revolution/sc.h"
#include "revolution/vi.h"
#include <new>
#include <string.h>

#define FONT_FILENAME "RevoIpl_UtrilloProGrecoStd_M_32_I4.brfnt"

using nw4hbm::lyt::ArcResourceAccessor;
using nw4hbm::lyt::ArcResourceLink;
using nw4hbm::lyt::Layout;
using nw4hbm::lyt::Material;
using nw4hbm::lyt::MultiArcResourceAccessor;
using nw4hbm::lyt::Pane;
using nw4hbm::lyt::PaneLinkList;
using nw4hbm::lyt::Size;
using nw4hbm::lyt::TextBox;
using nw4hbm::math::MTX34;
using nw4hbm::math::VEC2;
using nw4hbm::math::VEC3;
using nw4hbm::ut::ResFont;

// For the buttons of the middle. After each group "in and out" there is a group "push".
enum ButtonAnimation {
    BUTTON_IN,
    BUTTON_PUSH,
    BUTTON_OUT,
};

enum PairAnimation {
    PAIR_LETTER,
    PAIR_SETTINGS_BAR_PUSH,
    PAIR_CLOSE_BAR_PUSH,
    PAIR_MENU_BAR_IN,
    PAIR_MENU_BAR_PUSH,
    PAIR_CONNECT_IN,
    PAIR_CONNECT_OUT,
    PAIR_MESSAGE_IN,
    PAIR_MESSAGE_OUT,
    PAIR_SETTINGS_UP,
    PAIR_SETTINGS_OPEN,
    PAIR_SETTINGS_DOWN,
    PAIR_MENU_BAR_OUT,
    PAIR_MESSAGE_RETURN,
    PAIR_CONNECT_BUTTONS, // 1 and 2
};

enum Group {
    GROUP_MENU_START,
    GROUP_MENU_FINISH,
    GROUP_BACK_START,
    GROUP_BACK_FINISH,
    GROUP_SETTINGS_BAR_IN,
    GROUP_SETTINGS_BAR_OUT,
    GROUP_MINUS,
    GROUP_PLUS,
    GROUP_VIBRATION_ON,
    GROUP_VIBRATION_OFF,
    GROUP_CONNECT,
    GROUP_MINUS_PUSH,
    GROUP_PLUS_PUSH,
    GROUP_VIBRATION_ON_PUSH,
    GROUP_VIBRATION_OFF_PUSH,
    GROUP_CONNECT_PUSH,
    GROUP_VIBRATION_TEST,
    GROUP_YES,
    GROUP_NO,
    GROUP_YES_PUSH,
    GROUP_NO_PUSH,
    GROUP_VOLUME,
    GROUP_PLAYER = GROUP_VOLUME + 10,
};

enum GroupAnimation {
    ANIMATION_MENU_START,
    ANIMATION_MENU_FINISH,
    ANIMATION_SETTINGS_BAR_IN,
    ANIMATION_SETTINGS_BAR_OUT,
    ANIMATION_SETTING_IN,
    ANIMATION_SETTING_PUSH,
    ANIMATION_VIBRATION_WHITE,
    ANIMATION_SETTING_OUT,
    ANIMATION_VIBRATION_YELLOW,
    ANIMATION_VOLUME_GRAY,
    ANIMATION_VOLUME_YELLOW,
    ANIMATION_ANSWER_IN,
    ANIMATION_ANSWER_OUT,
    ANIMATION_ANSWER_PUSH,
    ANIMATION_VIBRATION_AGAIN,
    ANIMATION_BATTERY_BLINK,
    ANIMATION_BATTERY_GRAY,
    ANIMATION_BATTERY_WHITE,
    ANIMATION_BATTERY_BLINK_GRAY,
    ANIMATION_CLOSE_BAR_IN,
    ANIMATION_CLOSE_BAR_OUT,
    ANIMATION_BATTERY_RED,
};

enum GuideAnimation {
    GUIDE_BUTTON_IN,
    GUIDE_BUTTON_OUT,
    GUIDE_BUTTON_PUSH,
    GUIDE_BAR_IN,
    GUIDE_BAR_OUT,
    GUIDE_START,
    GUIDE_END,
};

// After the numbers of the buttons of the middle
enum TouchPane {
    TOUCH_MENU_BAR,
    TOUCH_SETTINGS_BAR,
    TOUCH_MINUS,
    TOUCH_PLUS,
    TOUCH_VIBRATION_ON,
    TOUCH_VIBRATION_OFF,
    TOUCH_CONNECT,
    TOUCH_YES,
    TOUCH_NO,
    TOUCH_CONTROL, // The same as the bar with the settings
    TOUCH_GUIDE_BUTTON,
    TOUCH_GUIDE_BAR,
};

enum TextPane {
    TEXT_CONNECT_1,
    TEXT_CONNECT_2,
    TEXT_DIALOG,
};

struct GroupAnimationPair {
    int group;
    int animation;
};

namespace homebutton {

static void InitGX();
static void DrawRectangle(f32 left, f32 top, f32 right, f32 bottom, GXColor color);
static u32 GetFieldLength(char* text);
static void SpeakerCallback(OSAlarm* alarm, OSContext* context);
static void MotorCallback(OSAlarm* alarm, OSContext* context);
static void RetrySimpleSyncCallback(OSAlarm* alarm, OSContext* context);
static void SimpleSyncCallback(s32 result, s32 count);

HomeButton* HomeButton::sInstance;
OSMutex HomeButton::sMutex;

static void InitGX() {
    Mtx matrix;

    GXSetCullMode(GX_CULL_NONE);
    PSMTXIdentity(matrix);
    GXLoadPosMtxImm(matrix, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_COLOR1A1, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_C0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_A0);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_OR, GX_ALWAYS, 0);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_NOOP);
    GXSetAlphaUpdate(GX_FALSE);
    GXSetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
    GXSetDispCopyGamma(GX_GM_1_0);
    GXSetNumIndStages(0);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
}

void setBlackPlateColor() {
    GXColor black = {0, 0, 0, 255};
    GXSetTevColor(GX_TEVREG0, black);
}

// The name of the group, and the one of its animation
static const GroupAnimationPair ANIMATIONS[] = {
    {0, 0}, {0, 2}, {4, 1}, {1, 0}, {1, 2}, {5, 1}, {2, 0}, {2, 2}, {6, 1}, {3, 0}, {3, 2}, {7, 1},
};

static const GroupAnimationPair GROUP_ANIMATIONS[] = {
    {0, 0}, {1, 1}, {2, 0}, {3, 1}, {4, 2}, {4, 19}, {5, 3}, {5, 20}, {6, 4}, {6, 7}, {7, 4}, {7, 7}, {8, 4}, {8, 7},
    {9, 4}, {9, 7}, {10, 4}, {10, 7}, {11, 5}, {12, 5}, {13, 6}, {13, 8}, {14, 14}, {14, 6}, {14, 8}, {15, 5},
    {16, 6}, {16, 14}, {17, 11}, {17, 12}, {18, 11}, {18, 12}, {19, 13}, {20, 13}, {21, 9}, {21, 10}, {22, 9},
    {22, 10}, {23, 9}, {23, 10}, {24, 9}, {24, 10}, {25, 9}, {25, 10}, {26, 9}, {26, 10}, {27, 9}, {27, 10}, {28, 9},
    {28, 10}, {29, 9}, {29, 10}, {30, 9}, {30, 10}, {31, 15}, {31, 16}, {31, 17}, {31, 18}, {31, 21}, {32, 15},
    {32, 16}, {32, 17}, {32, 18}, {32, 21}, {33, 15}, {33, 16}, {33, 17}, {33, 18}, {33, 21}, {34, 15}, {34, 16},
    {34, 17}, {34, 18}, {34, 21},
};

const int HomeButton::CONNECT_TIME = 3600;
const int HomeButton::CONNECTED_ALL_TIME = 3570;
const int HomeButton::DRAW_WAIT_TIME = 5;
const int HomeButton::INFO_TIME = 100;
const int HomeButton::FOCUS_SOUND_TIME = 2;
const f32 HomeButton::POINT_RUMBLE_TIME = 3.0f;
const f32 HomeButton::POINT_RUMBLE_WAIT_TIME = 9.0f;
const int HomeButton::STOP_MOTORS_TIME = 30;
const int HomeButton::DISCONNECT_TIME = 180;

const char* HomeButton::sCursorLayoutNames[WPAD_MAX_CONTROLLERS] = {
    "P1_Def.brlyt",
    "P2_Def.brlyt",
    "P3_Def.brlyt",
    "P4_Def.brlyt",
};

const char* HomeButton::sCursorPaneName = "N_Trans";
const char* HomeButton::sCursorRotationPaneName = "N_Rot";
const char* HomeButton::sCursorShadowPaneName = "N_SRot";

const char* HomeButton::sButtonPaneNames[BUTTON_MAX] = {
    "B_btnL_00",
    "B_btnL_01",
    "B_btnL_10",
    NULL,
};

const char* HomeButton::sButtonTextPaneNames[BUTTON_MAX] = {
    "T_btnL_00",
    "T_btnL_01",
    "T_btnL_10",
    NULL,
};

const char* HomeButton::sButtonGroupNames[BUTTON_MAX * 2] = {
    "btnL_00_inOut",
    "btnL_01_inOut",
    "btnL_10_inOut",
    "btnL_11_inOut",
    "btnL_00_psh",
    "btnL_01_psh",
    "btnL_10_psh",
    "btnL_11_psh",
};

const char* HomeButton::sButtonAnimationNames[3] = {
    "_cntBtn_in.brlan",
    "_cntBtn_psh.brlan",
    "_cntBtn_out.brlan",
};

const char* HomeButton::sPairAnimationNames[PAIR_ANIMATION_COUNT] = {
    "_ltrIcn_on.brlan",
    "_optn_bar_psh.brlan",
    "_close_bar_psh.brlan",
    "_hmMenu_bar_in.brlan",
    "_hmMenu_bar_psh.brlan",
    "_link_msg_in.brlan",
    "_link_msg_out.brlan",
    "_cmn_msg_in.brlan",
    "_cmn_msg_out.brlan",
    "_cntrl_up.brlan",
    "_cntrl_wndw_opn.brlan",
    "_cntrl_dwn.brlan",
    "_hmMenu_bar_out.brlan",
    "_cmn_msg_rtrn.brlan",
    "_12btn_on.brlan",
};

const char* HomeButton::sPairGroupNames[PAIR_ANIMATION_COUNT] = {
    "ltrIcn_on",
    "optn_bar_psh",
    "close_bar_psh",
    "hmMenu_bar_in",
    "hmMenu_bar_psh",
    "link_msg_in",
    "link_msg_out",
    "cmn_msg_in",
    "cmn_msg_out",
    "cntrl_up",
    "cntrl_wndw_opn",
    "cntrl_dwn",
    "hmMenu_bar_out",
    "cmn_msg_rtrn",
    "12btn_on",
};

const char* HomeButton::sGroupAnimationNames[22] = {
    "_hmMenu_strt.brlan",
    "_hmMenu_fnsh.brlan",
    "_optn_bar_in.brlan",
    "_optn_bar_out.brlan",
    "_optn_btn_in.brlan",
    "_optn_btn_psh.brlan",
    "_vb_btn_wht_psh.brlan",
    "_optn_btn_out.brlan",
    "_vb_btn_ylw_psh.brlan",
    "_sound_gry.brlan",
    "_sound_ylw.brlan",
    "_cmn_msg_btn_in.brlan",
    "_cmn_msg_btn_out.brlan",
    "_cmn_msg_btn_psh.brlan",
    "_vb_btn_ylw_ylw.brlan",
    "_btry_wink.brlan",
    "_btry_gry.brlan",
    "_btry_wht.brlan",
    "_btry_wink_gry.brlan",
    "_close_bar_in.brlan",
    "_close_bar_out.brlan",
    "_btry_red.brlan",
};

const char* HomeButton::sGroupNames[35] = {
    "hmMenu_strt",
    "hmMenu_fnsh",
    "hmMenuBck_strt",
    "hmMenuBck_fnsh",
    "optn_bar_in",
    "optn_bar_out",
    "optnBtn_00_inOut",
    "optnBtn_01_inOut",
    "optnBtn_10_inOut",
    "optnBtn_11_inOut",
    "optnBtn_20_inOut",
    "optnBtn_00_psh",
    "optnBtn_01_psh",
    "optnBtn_10_psh",
    "optnBtn_11_psh",
    "optnBtn_20_psh",
    "optnBtn_10_cntrl",
    "msgBtn_00_inOut",
    "msgBtn_01_inOut",
    "msgBtn_00_psh",
    "msgBtn_01_psh",
    "vol_00",
    "vol_01",
    "vol_02",
    "vol_03",
    "vol_04",
    "vol_05",
    "vol_06",
    "vol_07",
    "vol_08",
    "vol_09",
    "plyr_00",
    "plyr_01",
    "plyr_02",
    "plyr_03",
};

const char* HomeButton::sPlayerPaneNames[5] = {
    "let_icn_00",
    "N_plyr_00",
    "N_plyr_01",
    "N_plyr_02",
    "N_plyr_03",
};

const char* HomeButton::sTouchPaneNames[TOUCH_PANE_COUNT] = {
    "B_btn_00",
    "B_bar_10",
    "B_optnBtn_00",
    "B_optnBtn_01",
    "B_optnBtn_10",
    "B_optnBtn_11",
    "B_optnBtn_20",
    "B_BtnA",
    "B_BtnB",
    "cntrl_00",
};

const char* HomeButton::sTextPaneNames[TEXT_PANE_COUNT] = {
    "T_msg_00",
    "T_msg_01",
    "T_Dialog",
};

const char* HomeButton::sBatteryPaneNames[WPAD_MAX_CONTROLLERS][BATTERY_LEVELS] = {
    {"btryPwr_00_0", "btryPwr_00_1", "btryPwr_00_2", "btryPwr_00_3"},
    {"btryPwr_01_0", "btryPwr_01_1", "btryPwr_01_2", "btryPwr_01_3"},
    {"btryPwr_02_0", "btryPwr_02_1", "btryPwr_02_2", "btryPwr_02_3"},
    {"btryPwr_03_0", "btryPwr_03_1", "btryPwr_03_2", "btryPwr_03_3"},
};

const char* HomeButton::sGuidePaneNames[GUIDE_TOUCH_PANE_COUNT] = {
    "B_btn_ware_01",
    "B_btn_ware_00",
};

const char* HomeButton::sGuideAnimationNames[GUIDE_ANIMATION_COUNT] = {
    "Button_FocusIn",
    "Button_FocusOut",
    "Button_Flash",
    "Bar_FocusIn",
    "Bar_FocusOut",
    "Menu_Strt",
    "Menu_End",
};

const char* HomeButton::sGuideGroupNames[GUIDE_ANIMATION_COUNT] = {
    "G_ButtonExp",
    "G_ButtonExp",
    "G_ButtonExp",
    "G_Bar",
    "G_Bar",
    "G_StartEnd",
    "G_StartEnd",
};

static void DrawRectangle(f32 left, f32 top, f32 right, f32 bottom, GXColor color) {
    GXSetTevColor(GX_TEVREG0, color);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition2f32(left, top);
    GXPosition2f32(left, bottom);
    GXPosition2f32(right, bottom);
    GXPosition2f32(right, top);
    GXEnd();
}

HomeButton::HomeButton(const HBMDataInfo* info)
    : info_(info), guideInfo_(NULL), layout_(NULL), guideLayout_(NULL), paneManager_(NULL), fader_(30) {
    blackAtEnd_ = TRUE;
    state_ = STATE_READY;
    selected_ = HBM_SELECT_NULL;
    current_ = -1;
    connectFrame_ = 0;
    sequence_ = SEQUENCE_MENU;
    focusSoundWait_ = 0;
    hasLetter_ = false;
    nextMenuBar_ = 0;
    nextSettingsBar_ = 0;
    lastMenuBar_ = 0;
    lastSettingsBar_ = 0;
    isAdjusted_ = false;
    isReassigned_ = false;
    isSoundInitialized_ = false;
    for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        OSCreateAlarm(&motorAlarms_[i]);
        OSCreateAlarm(&speakerAlarms_[i]);
    }
    OSCreateAlarm(&syncAlarm_);
    OSInitMutex(&sMutex);
}

HomeButton::~HomeButton() {
    int i;
    accessor_->~ArcResourceAccessor();
    HBMFreeMem(accessor_);
    layout_->~Layout();
    HBMFreeMem(layout_);
    if (info_->cursor == 0) {
        for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
            cursorLayouts_[i]->~Layout();
            HBMFreeMem(cursorLayouts_[i]);
        }
    }
    for (i = 0; i < animationCount_; i++) {
        animations_[i]->~GroupAnmController();
        HBMFreeMem(animations_[i]);
    }
    for (i = 0; i < PAIR_ANIMATION_COUNT; i++) {
        pairAnimations_[i]->~GroupAnmController();
        HBMFreeMem(pairAnimations_[i]);
    }
    for (i = 0; i < GROUP_ANIMATION_COUNT; i++) {
        groupAnimations_[i]->~GroupAnmController();
        HBMFreeMem(groupAnimations_[i]);
    }
    font_->~ResFont();
    HBMFreeMem(font_);
    destroyGuide();
    eventHandler_->~HomeButtonEventHandler();
    HBMFreeMem(eventHandler_);
    paneManager_->~PaneManager();
    HBMFreeMem(paneManager_);
    for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        if (isInitialized_) {
            controllers_[i]->clearCallback();
        }
        controllers_[i]->~Controller();
        HBMFreeMem(controllers_[i]);
    }
    speaker_->~RemoteSpk();
    HBMFreeMem(speaker_);
    speaker_ = NULL;
    WPADSetSimpleSyncCallback(oldSyncCallback_);
    HBMFreeMem(layoutName_);
    HBMFreeMem(animationName_);
    for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        OSCancelAlarm(&motorAlarms_[i]);
        OSCancelAlarm(&speakerAlarms_[i]);
    }
    OSCancelAlarm(&syncAlarm_);
}

void HomeButton::createInstance(const HBMDataInfo* info) {
    if (void* memory = HBMAllocMem(sizeof(HomeButton))) {
        sInstance = new (memory) HomeButton(info);
    }
}

void HomeButton::deleteInstance() {
    sInstance->~HomeButton();
    HBMFreeMem(sInstance);
    sInstance = NULL;
}

HomeButton* HomeButton::getInstance() {
    return sInstance;
}

void HomeButton::create() {
    int i;
    char name[64];

    isInitialized_ = false;
    mustInitBattery_ = false;
    mustInitSettings_ = false;
    readConfig();
    readText();

    if (void* memory = HBMAllocMem(sizeof(ArcResourceAccessor))) {
        accessor_ = new (memory) ArcResourceAccessor();
    }
    accessor_->Attach(info_->layoutBuf, "arc");
    if (info_->cursor == 0) {
        for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
            if (void* memory = HBMAllocMem(sizeof(Layout))) {
                cursorLayouts_[i] = new (memory) Layout();
            }
            void* file = accessor_->GetResource(0, sCursorLayoutNames[i], NULL);
            cursorLayouts_[i]->Build(file, accessor_);
        }
    }
    if (void* memory = HBMAllocMem(sizeof(Layout))) {
        layout_ = new (memory) Layout();
    }
    {
        void* file = accessor_->GetResource(0, layoutName_, NULL);
        layout_->Build(file, accessor_);
    }

    Pane* root = layout_->GetRootPane();
    for (Pane::PaneList::Iterator it = root->GetChildList().GetBeginIter(); it != root->GetChildList().GetEndIter();
         it++) {
        if (strcmp(it->GetName(), "back_01") == 0) {
            it->SetScale(VEC2(1.2f, 1.2f));
            break;
        }
    }

    void* fontFile = accessor_->GetResource(0, FONT_FILENAME, NULL);
    if (void* memory = HBMAllocMem(sizeof(ResFont))) {
        font_ = new (memory) ResFont();
    }
    font_->SetResource(fontFile);

    for (i = 0; i < animationCount_; i++) {
        strcpy(name, animationName_);
        strcat(name, sButtonAnimationNames[ANIMATIONS[i].animation]);
        void* file = accessor_->GetResource(0, name, NULL);
        if (void* memory = HBMAllocMem(sizeof(GroupAnmController))) {
            animations_[i] = new (memory) GroupAnmController();
        }
        animations_[i]->animation = layout_->CreateAnimTransform(file, accessor_);
        animations_[i]->group = layout_->GetGroupContainer()->FindGroupByName(sButtonGroupNames[ANIMATIONS[i].group]);
        PaneLinkList& panes = *animations_[i]->group->GetPaneList();
        for (PaneLinkList::Iterator it = panes.GetBeginIter(); it != panes.GetEndIter(); it++) {
            it->pane->BindAnimation(animations_[i]->animation, false);
        }
        animations_[i]->init(FrameController::ANIMATION_FORWARD, animations_[i]->animation->GetFrameMax(), 0.0f,
                             info_->frameDelta);
    }
    for (i = 0; i < GROUP_ANIMATION_COUNT; i++) {
        strcpy(name, animationName_);
        strcat(name, sGroupAnimationNames[GROUP_ANIMATIONS[i].animation]);
        void* file = accessor_->GetResource(0, name, NULL);
        if (void* memory = HBMAllocMem(sizeof(GroupAnmController))) {
            groupAnimations_[i] = new (memory) GroupAnmController();
        }
        groupAnimations_[i]->animation = layout_->CreateAnimTransform(file, accessor_);
        groupAnimations_[i]->group =
            layout_->GetGroupContainer()->FindGroupByName(sGroupNames[GROUP_ANIMATIONS[i].group]);
        PaneLinkList& panes = *groupAnimations_[i]->group->GetPaneList();
        for (PaneLinkList::Iterator it = panes.GetBeginIter(); it != panes.GetEndIter(); it++) {
            it->pane->BindAnimation(groupAnimations_[i]->animation, false);
        }
        groupAnimations_[i]->init(FrameController::ANIMATION_FORWARD, groupAnimations_[i]->animation->GetFrameMax(),
                                  0.0f, info_->frameDelta);
    }
    for (i = 0; i < PAIR_ANIMATION_COUNT; i++) {
        strcpy(name, animationName_);
        strcat(name, sPairAnimationNames[i]);
        void* file = accessor_->GetResource(0, name, NULL);
        if (void* memory = HBMAllocMem(sizeof(GroupAnmController))) {
            pairAnimations_[i] = new (memory) GroupAnmController();
        }
        pairAnimations_[i]->animation = layout_->CreateAnimTransform(file, accessor_);
        pairAnimations_[i]->group = layout_->GetGroupContainer()->FindGroupByName(sPairGroupNames[i]);
        PaneLinkList& panes = *pairAnimations_[i]->group->GetPaneList();
        for (PaneLinkList::Iterator it = panes.GetBeginIter(); it != panes.GetEndIter(); it++) {
            it->pane->BindAnimation(pairAnimations_[i]->animation, false);
        }
        pairAnimations_[i]->init(FrameController::ANIMATION_FORWARD, pairAnimations_[i]->animation->GetFrameMax(),
                                 0.0f, info_->frameDelta);
    }

    if (void* memory = HBMAllocMem(sizeof(HomeButtonEventHandler))) {
        eventHandler_ = new (memory) HomeButtonEventHandler(this);
    }
    if (void* memory = HBMAllocMem(sizeof(gui::PaneManager))) {
        paneManager_ = new (memory) gui::PaneManager(eventHandler_, NULL, spAllocator);
    }
    paneManager_->createLayoutScene(*layout_);
    if (void* memory = HBMAllocMem(sizeof(RemoteSpk))) {
        speaker_ = new (memory) RemoteSpk(info_->spkSeBuf);
    }
    for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        if (void* memory = HBMAllocMem(sizeof(Controller))) {
            controllers_[i] = new (memory) Controller(i, speaker_);
        }
    }

    paneManager_->setDrawInfo(&drawInfo_);
    VEC2 scale(1.0f / info_->adjust.x, 1.0f);
    drawInfo_.SetLocationAdjustScale(scale);
    drawInfo_.SetLocationAdjust(isAdjusted_);
    MTX34 matrix;
    PSMTXIdentity(matrix);
    drawInfo_.SetViewMtx(matrix);
    initText();
}

// Up to the next comma
static u32 GetFieldLength(char* text) {
    u32 length;
    for (length = 0; text[length] != '\0'; length++) {
        if (text[length] == ',') {
            break;
        }
    }
    return length;
}

// The name of the layout, the start of the names of the animations, and for each button whether it asks first
void HomeButton::readConfig() {
    int i;
    int count;
    char* config = static_cast<char*>(info_->configBuf);
    char* end = static_cast<char*>(info_->configBuf) + info_->configBufSize;

    u32 length = GetFieldLength(config);
    layoutName_ = static_cast<char*>(HBMAllocMem(length + 1));
    strncpy(layoutName_, config, length);
    layoutName_[length] = '\0';
    config += length + 1;

    length = GetFieldLength(config);
    animationName_ = static_cast<char*>(HBMAllocMem(length + 1));
    strncpy(animationName_, config, length);
    animationName_[length] = '\0';
    config += length;

    i = 0;
    count = 0;
    for (; config[i] != '\0' && &config[i] < end; i++) {
        if (config[i] == ',') {
            if (config[i + 1] == '1') {
                hasDialog_[count] = true;
            } else {
                hasDialog_[count] = false;
            }
            count++;
        }
    }
    buttonCount_ = count;
    animationCount_ = buttonCount_ * 3;
}

// The texts are between quotes. Each one comes in all the languages before the next one.
void HomeButton::readText() {
    int i = 0;
    int region = 0;
    int text = 0;
    bool isInside = false;
    wchar_t* file = static_cast<wchar_t*>(info_->msgBuf);
    for (; file[i] != L'\0'; i++) {
        if (file[i] == L'"') {
            if (!isInside) {
                isInside = true;
                texts_[region][text] = &file[i + 1];
                region++;
                if (region == REGION_COUNT) {
                    region = 0;
                    text++;
                }
            } else {
                isInside = false;
            }
        }
    }
}

void HomeButton::init() {
    int i;
    if (isInitialized_) {
        return;
    }
    isInitialized_ = true;
    WPADStopSimpleSync();
    mustInitBattery_ = false;
    mustInitSettings_ = false;
    isBlackOutStarted_ = false;
    mustStopConnect_ = false;
    oldSyncCallback_ = NULL;
    connectTime_ = CONNECT_TIME / getInstance()->getInfo()->frameDelta;
    connectedAllTime_ = CONNECTED_ALL_TIME / getInstance()->getInfo()->frameDelta;
    if (isSoundInitialized_) {
        AXFXReverbHiShutdown(&reverb_);
        AXRegisterAuxACallback(auxCallback_, auxContext_);
        AXFXSetHooks(auxAlloc_, auxFree_);
        AXSetAuxAReturnVolume(auxVolumes_[0]);
        AXSetAuxBReturnVolume(auxVolumes_[1]);
        AXSetAuxCReturnVolume(auxVolumes_[2]);
        isSoundInitialized_ = false;
    }
    for (i = 0; i < 14; i++) {
        pointerCounts_[i] = 0;
    }
    state_ = STATE_START;
    sequence_ = SEQUENCE_MENU;
    isReassigned_ = false;

    paneManager_->init();
    paneManager_->setAllComponentTriggerTarget(false);
    for (i = 0; i < buttonCount_; i++) {
        Pane* pane = layout_->GetRootPane()->FindPaneByName(sButtonPaneNames[i], true);
        paneManager_->getPaneComponentByPane(pane)->setTriggerTarget(true);
    }
    updateTriggerTargets();

    drawInfo_.SetViewRect(layout_->GetLayoutRect());
    layout_->CalculateMtx(drawInfo_);
    VEC2 outside(-1000.0f, -1000.0f);
    for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        cursorLayouts_[i]->CalculateMtx(drawInfo_);
        cursorLayouts_[i]->GetRootPane()->FindPaneByName(sCursorPaneName, true)->SetTranslate(outside);
    }
    resetPointer(-1);
    for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        drawWait_[i] = 0;
        controllers_[i]->setInValidPos();
        controllers_[i]->clrKpadButton();
        controllers_[i]->disconnect();
        controllers_[i]->clrBatteryFlag();
        controllers_[i]->initCallback();
        controllers_[i]->initSound();
        rumbleFrames_[i] = 0.0f;
        rumbleWaitFrames_[i] = 0.0f;
    }

    layout_->GetRootPane()->FindPaneByName(sPlayerPaneNames[0], true)->SetVisible(false);
    layout_->GetRootPane()->FindPaneByName("N_cntrl_01", true)->SetVisible(true);
    for (i = TOUCH_MINUS; i < TOUCH_YES; i++) {
        layout_->GetRootPane()->FindPaneByName(sTouchPaneNames[i], true)->SetVisible(false);
    }
    for (i = 0; i < TEXT_PANE_COUNT; i++) {
        layout_->GetRootPane()->FindPaneByName(sTextPaneNames[i], true)->SetVisible(false);
    }

    guideLayout_->CalculateMtx(drawInfo_);
    for (int i = 0; i < GUIDE_ANIMATION_COUNT; i++) {
        guideAnimations_[i]->stop();
        guideAnimations_[i]->initFrame();
    }
    guidePointerCounts_[0] = 0;
    guidePointerCounts_[1] = 0;
    guideLayout_->GetRootPane()->SetVisible(false);
    nextGuideBar_ = 0;
    lastGuideBar_ = 0;
    Pane* guideButton = guideLayout_->GetRootPane()->FindPaneByName(sGuidePaneNames[0], true);
    guideButton->SetSize(Size(324.0f, 64.0f));

    speaker_->Start();
    calc(NULL);
    fader_.init(30.0f / getInstance()->getInfo()->frameDelta);
}

void HomeButton::initText() {
    int i;
    int length;
    for (i = 0; i < TEXT_PANE_COUNT; i++) {
        Pane* pane = layout_->GetRootPane()->FindPaneByName(sTextPaneNames[i], true);
        TextBox* textBox = nw4hbm::ut::DynamicCast<TextBox*>(pane);
        for (length = 0; true; length++) {
            if (texts_[info_->region][i][length] == L'"') {
                break;
            }
        }
        textBox->SetString(texts_[info_->region][i], 0, length);
    }
}

void HomeButton::initVolume() {
    int i;
    int animation;
    volume_ = getVolume();
    setVolume(VOLUME_MAX);
    for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        getController(i)->setSpeakerVol(volume_ / 10.0f);
        getController(i)->connect();
    }
    for (i = 0; i < VOLUME_MAX; i++) {
        if (i < volume_) {
            animation = findGroupAnimator(i + GROUP_VOLUME, ANIMATION_VOLUME_YELLOW);
            groupAnimations_[animation]->start();
        } else {
            animation = findGroupAnimator(i + GROUP_VOLUME, ANIMATION_VOLUME_GRAY);
            groupAnimations_[animation]->start();
        }
    }
}

void HomeButton::initVibration() {
    int animation;
    isVibrationEnabled_ = getVibration();
    if (isVibrationEnabled_) {
        animation = findGroupAnimator(GROUP_VIBRATION_ON_PUSH, ANIMATION_VIBRATION_WHITE);
        groupAnimations_[animation]->start();
        animation = findGroupAnimator(GROUP_VIBRATION_OFF_PUSH, ANIMATION_VIBRATION_YELLOW);
        groupAnimations_[animation]->start();
    } else {
        animation = findGroupAnimator(GROUP_VIBRATION_ON_PUSH, ANIMATION_VIBRATION_YELLOW);
        groupAnimations_[animation]->start();
        animation = findGroupAnimator(GROUP_VIBRATION_OFF_PUSH, ANIMATION_VIBRATION_WHITE);
        groupAnimations_[animation]->start();
    }
}

// Takes the effects of the game out while the menu is open
void HomeButton::initSound() {
    if (info_->sound_callback != NULL) {
        info_->sound_callback(HBM_EVENT_BEFORE_INIT_SOUND, 0);
    }
    auxVolumes_[0] = AXGetAuxAReturnVolume();
    auxVolumes_[1] = AXGetAuxBReturnVolume();
    auxVolumes_[2] = AXGetAuxCReturnVolume();
    AXFXGetHooks(&auxAlloc_, &auxFree_);
    AXGetAuxACallback(&auxCallback_, &auxContext_);
    AXFXSetHooks(HBMAllocMem, HBMFreeMem);
    reverb_.preDelay = 0.0f;
    reverb_.time = 2.5f;
    reverb_.coloration = 0.5f;
    reverb_.damping = 0.0f;
    reverb_.crosstalk = 0.0f;
    reverb_.mix = 1.0f;
    AXFXReverbHiInit(&reverb_);
    AXRegisterAuxACallback(AXFXReverbHiCallback, &reverb_);
    AXSetAuxAReturnVolume(0x8000);
    AXSetAuxBReturnVolume(0);
    AXSetAuxCReturnVolume(0);
    if (info_->sound_callback != NULL) {
        info_->sound_callback(HBM_EVENT_INIT_SOUND, 0);
    }
    SetSoundMode(SCGetSoundMode());
    isSoundInitialized_ = true;
}

void HomeButton::initBattery(const HBMControllerData* controllers) {
    int animation;
    for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        if (controllers->wiiCon[i].kpad != NULL) {
            if (info_->cursor == 0) {
                cursorLayouts_[i]->GetRootPane()->FindPaneByName(sCursorPaneName, true)->SetVisible(true);
            }
            animation = findGroupAnimator(i + GROUP_PLAYER, ANIMATION_BATTERY_WHITE);
            groupAnimations_[animation]->start();
            isConnected_[i] = true;
            getController(i)->getInfoAsync(&controllerInfo_[i]);
        } else {
            if (info_->cursor == 0) {
                cursorLayouts_[i]->GetRootPane()->FindPaneByName(sCursorPaneName, true)->SetVisible(false);
            }
            animation = findGroupAnimator(i + GROUP_PLAYER, ANIMATION_BATTERY_GRAY);
            groupAnimations_[animation]->start();
            isConnected_[i] = false;
        }
    }
    resetBattery();
    infoFrame_ = 0;
}

void HomeButton::calc(const HBMControllerData* controllers) {
    int i;
    paneManager_->calc();
    for (i = 0; i < animationCount_; i++) {
        animations_[i]->do_calc();
    }
    for (i = 0; i < PAIR_ANIMATION_COUNT; i++) {
        pairAnimations_[i]->do_calc();
    }
    for (i = 0; i < GROUP_ANIMATION_COUNT; i++) {
        groupAnimations_[i]->do_calc();
    }
    for (i = 0; i < GUIDE_ANIMATION_COUNT; i++) {
        guideAnimations_[i]->do_calc();
    }

    for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        if (rumbleFrames_[i] > 0.0f) {
            if (!isConnected_[i] || !getController(i)->isRumbling()) {
                rumbleFrames_[i] = 0.0f;
                rumbleWaitFrames_[i] = 0.0f;
                if (getController(i)->isRumbling()) {
                    getController(i)->stopMotor();
                }
                continue;
            }
            rumbleFrames_[i] -= info_->frameDelta;
            if (rumbleFrames_[i] <= 0.0f || state_ == STATE_CLOSED) {
                getController(i)->stopMotor();
                rumbleFrames_[i] = 0.0f;
                rumbleWaitFrames_[i] = POINT_RUMBLE_WAIT_TIME;
            }
            continue;
        } else if (rumbleWaitFrames_[i] > 0.0f) {
            rumbleWaitFrames_[i] -= info_->frameDelta;
            if (rumbleWaitFrames_[i] <= 0.0f) {
                rumbleWaitFrames_[i] = 0.0f;
            }
        }
    }

    switch (state_) {
    case STATE_START:
        if (info_->backFlag) {
            current_ = findGroupAnimator(GROUP_BACK_START, ANIMATION_MENU_START);
            layout_->GetRootPane()->FindPaneByName("back_00", true)->SetVisible(false);
            layout_->GetRootPane()->FindPaneByName("back_02", true)->SetVisible(true);
        } else {
            current_ = findGroupAnimator(GROUP_MENU_START, ANIMATION_MENU_START);
            layout_->GetRootPane()->FindPaneByName("back_00", true)->SetVisible(true);
            layout_->GetRootPane()->FindPaneByName("back_02", true)->SetVisible(false);
        }
        groupAnimations_[current_]->start();
        if (controllers != NULL) {
            state_ = STATE_OPENING;
            initBattery(controllers);
        }
        break;
    case STATE_OPENING:
        if (!groupAnimations_[current_]->isPlaying()) {
            initVolume();
            initVibration();
            initSound();
            playSound(HBM_SOUND_HOME_BUTTON);
            state_ = STATE_READY;
        }
        break;
    default:
    case STATE_READY:
        break;
    case STATE_STOP_MOTORS:
        if (!groupAnimations_[current_]->isPlaying() && current_ != PAIR_CONNECT_IN) {
            resetBattery();
            current_ = PAIR_CONNECT_IN;
            pairAnimations_[current_]->start();
        }
        if (--stopMotorsFrames_ <= 0) {
            for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                WPADDisconnect(i);
            }
            state_ = STATE_DISCONNECT;
            disconnectFrames_ = DISCONNECT_TIME / getInstance()->getInfo()->frameDelta;
        }
        break;
    case STATE_DISCONNECT:
        if (groupAnimations_[current_]->isPlaying()) {
            break;
        }
        if (disconnectFrames_ > 0) {
            for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                u32 type;
                if (WPADProbe(i, &type) != WPAD_ERR_NO_CONTROLLER) {
                    break;
                }
            }
            if (i < WPAD_MAX_CONTROLLERS) {
                disconnectFrames_--;
                break;
            }
            disconnectFrames_ = 0;
        }
        state_ = STATE_CONNECT;
        connectFrame_ = 0;
        soundRetries_ = 0;
        oldSyncCallback_ = WPADSetSimpleSyncCallback(SimpleSyncCallback);
        isConnectEnded_ = false;
        areAllConnected_ = false;
        for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
            getController(i)->setEnableRumble(true);
        }
        isConnecting_ = WPADStartFastSimpleSync();
        if (!isConnecting_) {
            setSimpleSyncAlarm(0);
        }
        break;
    case STATE_CONNECT:
    case STATE_CONNECTED_ALL:
        if (!isConnecting_ || pairAnimations_[current_]->isPlaying()) {
            break;
        }
        if (connectFrame_ == 0) {
            resetSettings();
            resetButtons();
            pairAnimations_[PAIR_CONNECT_BUTTONS]->setAnimationType(FrameController::ANIMATION_LOOP);
            pairAnimations_[PAIR_CONNECT_BUTTONS]->start();
        }
        for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
            if (!isConnected_[i]) {
                break;
            }
        }
        if (i >= WPAD_MAX_CONTROLLERS) {
            areAllConnected_ = true;
        }
        if (areAllConnected_) {
            // The last controller plays its sound before the window closes
            if (state_ != STATE_CONNECTED_ALL) {
                if (!getController(lastConnected_)->isPlayReady() ||
                    getController(lastConnected_)->isPlayingSoundId(5)) {
                    state_ = STATE_CONNECTED_ALL;
                    connectFrame_ = connectedAllTime_;
                }
                if (++soundRetries_ <= connectedAllTime_) {
                    break;
                }
                state_ = STATE_CONNECTED_ALL;
                connectFrame_ = connectedAllTime_;
                break;
            }
            if (++connectFrame_ <= connectTime_) {
                break;
            }
            state_ = STATE_CONNECT_END;
            if (!WPADStopSimpleSync()) {
                setSimpleSyncAlarm(1);
            }
            isConnectEnded_ = true;
        } else {
            if (++connectFrame_ > connectTime_) {
                state_ = STATE_CONNECT_END;
                if (!WPADStopSimpleSync()) {
                    setSimpleSyncAlarm(1);
                }
                isConnectEnded_ = true;
            }
        }
        break;
    case STATE_CONNECT_END:
        if (!isConnectEnded_) {
            break;
        }
        WPADSetSimpleSyncCallback(oldSyncCallback_);
        speaker_->ClearPcm();
        resetPointer(-1);
        current_ = PAIR_CONNECT_OUT;
        pairAnimations_[current_]->start();
        state_ = STATE_WINDOW;
        pairAnimations_[PAIR_CONNECT_BUTTONS]->setAnimationType(FrameController::ANIMATION_FORWARD);
        playSound(HBM_SOUND_END_CONNECT_WINDOW);
        break;
    case STATE_WINDOW:
        if (pairAnimations_[current_]->isPlaying()) {
            break;
        }
        if (current_ == PAIR_MESSAGE_RETURN) {
            resetWindow();
            layout_->GetRootPane()->FindPaneByName(sTextPaneNames[TEXT_DIALOG], true)->SetVisible(false);
        } else if (current_ == PAIR_CONNECT_OUT) {
            layout_->GetRootPane()->FindPaneByName(sTextPaneNames[TEXT_CONNECT_1], true)->SetVisible(false);
            layout_->GetRootPane()->FindPaneByName(sTextPaneNames[TEXT_CONNECT_2], true)->SetVisible(false);
        }
        if (sequence_ <= SEQUENCE_DIALOG) {
            state_ = STATE_READY;
        } else {
            selected_ = HBM_SELECT_BTN4;
            state_ = STATE_GUIDE_READY;
        }
        break;
    case STATE_VIBRATION:
        if (groupAnimations_[current_]->isPlaying()) {
            break;
        }
        if (isVibrationEnabled_) {
            for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                getController(i)->stopMotor();
            }
        }
        state_ = STATE_READY;
        break;
    case STATE_BAR:
        if (pairAnimations_[current_]->isPlaying()) {
            break;
        }
        nextMenuBar_ = 0;
        nextSettingsBar_ = 0;
        lastMenuBar_ = 0;
        lastSettingsBar_ = 0;
        nextGuideBar_ = 0;
        lastGuideBar_ = 0;
        if (sequence_ != SEQUENCE_SETTINGS) {
            for (i = TOUCH_MINUS; i < TOUCH_YES; i++) {
                layout_->GetRootPane()->FindPaneByName(sTouchPaneNames[i], true)->SetVisible(false);
            }
            state_ = STATE_READY;
        } else {
            current_ = PAIR_SETTINGS_OPEN;
            pairAnimations_[current_]->start();
            current_ = PAIR_SETTINGS_BAR_PUSH;
            playSound(HBM_SOUND_OPEN_CONTROLLER);
            state_ = STATE_WINDOW;
        }
        updateTriggerTargets();
        break;
    case STATE_BUTTON:
        if (animations_[current_]->isPlaying()) {
            break;
        }
        current_ = PAIR_MESSAGE_IN;
        pairAnimations_[current_]->start();
        state_ = STATE_DIALOG;
        break;
    case STATE_DIALOG:
        if (pairAnimations_[current_]->isPlaying()) {
            break;
        }
        updateTriggerTargets();
        resetButtons();
        state_ = STATE_READY;
        break;
    case STATE_ANSWER:
        if (groupAnimations_[current_]->isPlaying()) {
            break;
        }
        if (selected_ >= HBM_SELECT_HOMEBTN) {
            fader_.start();
            state_ = STATE_BLACK_OUT;
            fadeLength_ = fader_.getLength();
            if (selected_ != HBM_SELECT_BTN3 && info_->sound_callback != NULL) {
                info_->sound_callback(HBM_EVENT_BLACK_OUT, fadeLength_);
            }
        } else {
            updateTriggerTargets();
            current_ = PAIR_MESSAGE_RETURN;
            pairAnimations_[current_]->start();
            state_ = STATE_WINDOW;
        }
        resetPointer(-1);
        break;
    case STATE_RETURN:
        if (pairAnimations_[current_]->isPlaying()) {
            break;
        }
        startReturn();
        break;
    case STATE_SELECTED:
        if (animations_[current_]->isPlaying()) {
            break;
        }
        fader_.start();
        isBlackOutStarted_ = true;
        state_ = STATE_BLACK_OUT;
        fadeLength_ = fader_.getLength();
        if (selected_ != HBM_SELECT_BTN3 && info_->sound_callback != NULL) {
            info_->sound_callback(HBM_EVENT_BLACK_OUT, fadeLength_);
        }
        break;
    case STATE_CLOSING: {
        GroupAnmController* animation;
        if (sequence_ <= SEQUENCE_DIALOG) {
            animation = groupAnimations_[current_];
        } else {
            animation = guideAnimations_[current_];
        }
        if (!animation->isPlaying()) {
            state_ = STATE_CLOSED;
            fadeSound(0.0f);
        } else {
            f32 rest = animation->getMaxFrame() - animation->getCurrentFrame();
            fadeSound(rest / fadeLength_);
        }
        break;
    }
    case STATE_CLOSED:
        state_ = STATE_END;
        if (selected_ != HBM_SELECT_BTN3) {
            StopAllSeq();
            if (isSoundInitialized_) {
                AXFXReverbHiShutdown(&reverb_);
                AXRegisterAuxACallback(auxCallback_, auxContext_);
                AXFXSetHooks(auxAlloc_, auxFree_);
                AXSetAuxAReturnVolume(auxVolumes_[0]);
                AXSetAuxBReturnVolume(auxVolumes_[1]);
                AXSetAuxCReturnVolume(auxVolumes_[2]);
            }
            isSoundInitialized_ = false;
        }
        setVolume(volume_);
        WPADSaveConfig(NULL);
        speaker_->ClearPcm();
        speaker_->Stop();
        for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
            controllers_[i]->stopMotor();
            controllers_[i]->clearCallback();
        }
        if (selected_ != HBM_SELECT_BTN3 && info_->sound_callback != NULL) {
            info_->sound_callback(HBM_EVENT_END, 0);
        }
        for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
            int animation;
            animation = findGroupAnimator(i + GROUP_PLAYER, ANIMATION_BATTERY_WHITE);
            groupAnimations_[animation]->stop();
            animation = findGroupAnimator(i + GROUP_PLAYER, ANIMATION_BATTERY_BLINK_GRAY);
            groupAnimations_[animation]->stop();
            animation = findGroupAnimator(i + GROUP_PLAYER, ANIMATION_BATTERY_BLINK);
            groupAnimations_[animation]->stop();
        }
        isInitialized_ = false;
        break;
    case STATE_END:
        state_ = STATE_READY;
        break;
    case STATE_BLACK_OUT:
        if (mustInitBattery_) {
            initBattery(controllers);
            mustInitBattery_ = false;
        }
        if (mustInitSettings_) {
            initVolume();
            initVibration();
            mustInitSettings_ = false;
        }
        if (fader_.isDone()) {
            if (mustStopConnect_) {
                if (!isConnectEnded_) {
                    break;
                }
                WPADSetSimpleSyncCallback(oldSyncCallback_);
                mustStopConnect_ = false;
            }
            if (mustEndMessage_) {
                int animation;
                animation = PAIR_CONNECT_IN;
                pairAnimations_[animation]->initFrame();
                pairAnimations_[animation]->stop();
                layout_->GetRootPane()->FindPaneByName(sTextPaneNames[TEXT_CONNECT_1], true)->SetVisible(false);
                layout_->GetRootPane()->FindPaneByName(sTextPaneNames[TEXT_CONNECT_2], true)->SetVisible(false);
                animation = PAIR_CONNECT_BUTTONS;
                if (pairAnimations_[animation]->isPlaying()) {
                    pairAnimations_[animation]->initFrame();
                    pairAnimations_[animation]->stop();
                }
            }
            state_ = STATE_CLOSED;
            VISetBlack(blackAtEnd_ || !fader_.hasColor());
            VIFlush();
            fadeSound(0.0f);
        } else {
            f32 rest = fader_.getLength() - fader_.getFrame();
            fadeSound(rest / fadeLength_);
        }
        break;
    case STATE_GUIDE_START:
        if (current_ == PAIR_MENU_BAR_PUSH) {
            if (!pairAnimations_[PAIR_MENU_BAR_PUSH]->isPlaying()) {
                layout_->GetRootPane()->FindPaneByName(sTextPaneNames[TEXT_DIALOG], true)->SetVisible(false);
                if (info_->backFlag) {
                    current_ = findGroupAnimator(GROUP_BACK_FINISH, ANIMATION_MENU_FINISH);
                } else {
                    current_ = findGroupAnimator(GROUP_MENU_FINISH, ANIMATION_MENU_FINISH);
                }
                groupAnimations_[current_]->start();
            }
        } else if (!groupAnimations_[current_]->isPlaying()) {
            current_ = GUIDE_START;
            guideAnimations_[current_]->start();
            state_ = STATE_GUIDE_OPENING;

            Pane* pane = guideLayout_->GetRootPane()->FindPaneByName("jpg", true);
            Material* material = pane->GetMaterial();
            pane->SetVisible(true);
            pane->SetSize(Size(guideInfo_->imageWidth, guideInfo_->imageHeight));
            if (isAdjusted_) {
                pane->SetScale(VEC2(1.0f / info_->adjust.x, 1.0f / info_->adjust.y));
            } else {
                pane->SetScale(VEC2(1.0f, 1.0f));
            }
            GXInitTexObj(&guideTexture_, guideInfo_->imageBuf, guideInfo_->imageWidth, guideInfo_->imageHeight,
                         guideInfo_->imageFormat, GX_CLAMP, GX_CLAMP, GX_FALSE);
            material->SetTexture(0, guideTexture_);
        }
        break;
    case STATE_GUIDE_OPENING:
        guideLayout_->GetRootPane()->SetVisible(true);
        if (!guideAnimations_[current_]->isPlaying()) {
            updateTriggerTargets();
            resetPointer(-1);
            nextGuideBar_ = 0;
            lastGuideBar_ = 0;
            state_ = STATE_GUIDE_READY;
        }
    case STATE_GUIDE_READY:
        layout_->GetRootPane()->FindPaneByName("N_cntrl_01", true)->SetVisible(false);
        break;
    case STATE_GUIDE_RETURN:
        layout_->GetRootPane()->FindPaneByName(sTextPaneNames[TEXT_DIALOG], true)->SetVisible(false);
        state_ = STATE_CLOSING;
        fadeLength_ = guideAnimations_[current_]->getMaxFrame();
        if (info_->sound_callback != NULL) {
            info_->sound_callback(HBM_EVENT_EXIT_ANIMATION, fadeLength_);
        }
        break;
    }

    if (nextMenuBar_ && isMenuBarActive()) {
        if (nextMenuBar_ && nextMenuBar_ != lastMenuBar_) {
            pairAnimations_[nextMenuBar_]->start();
            lastMenuBar_ = nextMenuBar_;
        }
        nextMenuBar_ = 0;
    }
    if (nextSettingsBar_ && isSettingsBarActive()) {
        if (nextSettingsBar_ && nextSettingsBar_ != lastSettingsBar_) {
            groupAnimations_[nextSettingsBar_]->start();
            lastSettingsBar_ = nextSettingsBar_;
        }
        nextSettingsBar_ = 0;
    }
    if (nextGuideBar_ && isGuideBarActive()) {
        if (nextGuideBar_ && nextGuideBar_ != lastGuideBar_) {
            guideAnimations_[nextGuideBar_]->start();
            lastGuideBar_ = nextGuideBar_;
        }
        nextGuideBar_ = 0;
    }

    if (controllers != NULL) {
        update(controllers);
    }
    layout_->Animate(0);
    layout_->CalculateMtx(drawInfo_);
    guideLayout_->Animate(0);
    guideLayout_->CalculateMtx(drawInfo_);
    if (state_ == STATE_GUIDE_START) {
        // The bar turns black, with the same alpha
        Pane* bar = layout_->GetRootPane()->FindPaneByName("bar_00", true);
        bar->SetColorElement(0, 0);
        bar->SetColorElement(1, 0);
        bar->SetColorElement(2, 0);
        bar->SetColorElement(4, 0);
        bar->SetColorElement(5, 0);
        bar->SetColorElement(6, 0);
        bar->SetColorElement(8, 0);
        bar->SetColorElement(9, 0);
        bar->SetColorElement(10, 0);
        bar->SetColorElement(12, 0);
        bar->SetColorElement(13, 0);
        bar->SetColorElement(14, 0);
    }
    if (info_->cursor == 0) {
        for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
            cursorLayouts_[i]->CalculateMtx(drawInfo_);
        }
    }
    if (focusSoundWait_ <= FOCUS_SOUND_TIME) {
        focusSoundWait_++;
    }
}

void HomeButton::startReturn() {
    layout_->GetRootPane()->FindPaneByName(sTextPaneNames[TEXT_DIALOG], true)->SetVisible(false);
    if (info_->backFlag) {
        current_ = findGroupAnimator(GROUP_BACK_FINISH, ANIMATION_MENU_FINISH);
    } else {
        current_ = findGroupAnimator(GROUP_MENU_FINISH, ANIMATION_MENU_FINISH);
    }
    groupAnimations_[current_]->start();
    state_ = STATE_CLOSING;
    fadeLength_ = groupAnimations_[current_]->getMaxFrame();
    if (info_->sound_callback != NULL) {
        info_->sound_callback(HBM_EVENT_EXIT_ANIMATION, fadeLength_);
    }
}

void HomeButton::calcBattery(int channel) {
    for (int i = 0; i < BATTERY_LEVELS; i++) {
        if (i < controllerInfo_[channel].battery) {
            layout_->GetRootPane()->FindPaneByName(sBatteryPaneNames[channel][i], true)->SetVisible(true);
        } else {
            layout_->GetRootPane()->FindPaneByName(sBatteryPaneNames[channel][i], true)->SetVisible(false);
        }
    }
    if (controllerInfo_[channel].battery < 2) {
        int animation = findGroupAnimator(channel + GROUP_PLAYER, ANIMATION_BATTERY_RED);
        groupAnimations_[animation]->start();
    } else {
        int animation = findGroupAnimator(channel + GROUP_PLAYER, ANIMATION_BATTERY_WHITE);
        groupAnimations_[animation]->start();
    }
    if (infoFrame_ < INFO_TIME) {
        infoFrame_ = 0;
    }
    getController(channel)->clrBatteryFlag();
}

void HomeButton::draw() {
    InitGX();
    guideLayout_->Draw(drawInfo_);
    layout_->Draw(drawInfo_);
    if (info_->cursor == 0) {
        for (int i = WPAD_MAX_CONTROLLERS - 1; i >= 0; i--) {
            cursorLayouts_[i]->Draw(drawInfo_);
        }
    }
    fader_.draw();
}

// The user data has the channel in the high half and the sound in the low half
static void SpeakerCallback(OSAlarm* alarm, OSContext*) {
    u32 data = reinterpret_cast<u32>(OSGetAlarmUserData(alarm));
    int channel = (data >> 16) & 0xFFFF;
    int sound = data & 0xFFFF;
    HomeButton* menu = HomeButton::getInstance();
    if (!WPADIsSpeakerEnabled(channel) || !menu->getController(channel)->isPlayReady()) {
        menu->setSpeakerAlarm(channel, 50);
    } else {
        menu->getController(channel)->playSound(sound);
    }
}

static void MotorCallback(OSAlarm* alarm, OSContext*) {
    Controller* controller = static_cast<Controller*>(OSGetAlarmUserData(alarm));
    controller->stopMotor();
}

void HomeButton::setSpeakerAlarm(int channel, int milliseconds) {
    OSSetAlarmUserData(&speakerAlarms_[channel], reinterpret_cast<void*>((channel << 16) | (channel + 2)));
    OSCancelAlarm(&speakerAlarms_[channel]);
    OSSetAlarm(&speakerAlarms_[channel], OSMillisecondsToTicks(milliseconds), SpeakerCallback);
}

static void RetrySimpleSyncCallback(OSAlarm* alarm, OSContext*) {
    HomeButton* menu = HomeButton::getInstance();
    int type = reinterpret_cast<int>(OSGetAlarmUserData(alarm));
    bool isDone = false;
    if (type == 0) {
        if (WPADStartFastSimpleSync()) {
            menu->setConnecting(true);
            isDone = true;
        }
    } else {
        if (WPADStopSimpleSync()) {
            isDone = true;
        }
    }
    if (!isDone) {
        menu->setSimpleSyncAlarm(type);
    }
}

static void SimpleSyncCallback(s32 result, s32 count) {
    if (result == 1) {
        HomeButton::getInstance()->setConnectEnded(true);
    }
    HomeButton::getInstance()->callSimpleSyncCallback(result, count);
}

void HomeButton::setSimpleSyncAlarm(int type) {
    OSCancelAlarm(&syncAlarm_);
    OSSetAlarmUserData(&syncAlarm_, reinterpret_cast<void*>(type));
    OSSetAlarm(&syncAlarm_, OSMillisecondsToTicks(100), RetrySimpleSyncCallback);
}

void HomeButton::callSimpleSyncCallback(s32 result, s32 count) {
    if (oldSyncCallback_ != NULL) {
        oldSyncCallback_(result, count);
    }
}

void HomeButton::update(const HBMControllerData* controllers) {
    int i;
    int animation;
    fader_.calc();
    for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        if (controllers->wiiCon[i].kpad != NULL) {
            if (controllers->wiiCon[i].kpad->wpad_err != WPAD_ERR_NO_CONTROLLER) {
                if (drawWait_[i] > static_cast<int>(DRAW_WAIT_TIME / getInstance()->getInfo()->frameDelta + 0.5f)) {
                    if (controllers->wiiCon[i].kpad->wpad_err == WPAD_ERR_NONE ||
                        controllers->wiiCon[i].kpad->wpad_err == WPAD_ERR_CORRUPTED) {
                        bool isPointing;
                        if (controllers->wiiCon[i].use_devtype != WPAD_DEV_CLASSIC ||
                            controllers->wiiCon[i].kpad->dev_type != WPAD_DEV_CLASSIC) {
                            if (controllers->wiiCon[i].kpad->dpd_valid_fg > 0) {
                                isPointing = true;
                            } else {
                                isPointing = false;
                            }
                        } else {
                            isPointing = true;
                        }
                        controllers_[i]->setKpad(&controllers->wiiCon[i], isPointing);
                        if (info_->cursor == 0) {
                            cursorLayouts_[i]->GetRootPane()->FindPaneByName(sCursorPaneName, true)->SetVisible(true);
                        }
                    }
                } else {
                    drawWait_[i]++;
                }
                if ((controllers->wiiCon[i].use_devtype != WPAD_DEV_CLASSIC ||
                     controllers->wiiCon[i].kpad->dev_type != WPAD_DEV_CLASSIC) &&
                    controllers->wiiCon[i].kpad->dpd_valid_fg <= 0) {
                    u32 type;
                    s32 result = WPADProbe(i, &type);
                    if (controllers->wiiCon[i].kpad->wpad_err != WPAD_ERR_BUSY && result != WPAD_ERR_BUSY) {
                        controllers_[i]->setInValidPos();
                    }
                }
            } else {
                controllers_[i]->setInValidPos();
                if (info_->cursor == 0) {
                    cursorLayouts_[i]->GetRootPane()->FindPaneByName(sCursorPaneName, true)->SetVisible(false);
                }
            }

            if (!isConnected_[i]) {
                lastConnected_ = i;
                isConnected_[i] = true;
                getController(i)->getInfoAsync(&controllerInfo_[i]);
                animation = findGroupAnimator(i + GROUP_PLAYER, ANIMATION_BATTERY_WHITE);
                groupAnimations_[animation]->start();
                animation = findGroupAnimator(i + GROUP_PLAYER, ANIMATION_BATTERY_BLINK_GRAY);
                groupAnimations_[animation]->stop();
                animation = findGroupAnimator(i + GROUP_PLAYER, ANIMATION_BATTERY_BLINK);
                groupAnimations_[animation]->start();
                playSound(i + HBM_SOUND_CONNECTED1);
                getController(i)->connect();
                getController(i)->startMotor();
                OSSetAlarmUserData(&motorAlarms_[i], getController(i));
                OSCancelAlarm(&motorAlarms_[i]);
                OSSetAlarm(&motorAlarms_[i], OSMillisecondsToTicks(300), MotorCallback);
                setSpeakerAlarm(i, 400);
            }

            if (controllers->wiiCon[i].kpad->wpad_err == WPAD_ERR_NONE ||
                controllers->wiiCon[i].kpad->wpad_err == WPAD_ERR_CORRUPTED) {
                VEC3 rotation;
                if (controllers->wiiCon[i].use_devtype == WPAD_DEV_CLASSIC &&
                    controllers->wiiCon[i].kpad->dev_type == WPAD_DEV_CLASSIC) {
                    rotation = VEC3(0.0f, 0.0f, 15.0f);
                } else {
                    Vec2 horizon = controllers->wiiCon[i].kpad->horizon;
                    f32 angle = nw4hbm::math::Atan2Deg(-horizon.y, horizon.x);
                    rotation = VEC3(0.0f, 0.0f, angle);
                }
                if (info_->cursor == 0) {
                    Pane* root = cursorLayouts_[i]->GetRootPane();
                    root->FindPaneByName(sCursorRotationPaneName, true)->SetRotate(rotation);
                    root = cursorLayouts_[i]->GetRootPane();
                    root->FindPaneByName(sCursorShadowPaneName, true)->SetRotate(rotation);
                }
                if (infoFrame_ > INFO_TIME) {
                    getController(i)->getInfoAsync(&controllerInfo_[i]);
                }
                updateController(i);
                if (info_->cursor == 0) {
                    updateCursor(i);
                }
            }
            if (getController(i)->getBatteryFlag()) {
                calcBattery(i);
            }
        } else {
            if (isConnected_[i]) {
                animation = findGroupAnimator(i + GROUP_PLAYER, ANIMATION_BATTERY_WHITE);
                groupAnimations_[animation]->start();
                animation = findGroupAnimator(i + GROUP_PLAYER, ANIMATION_BATTERY_BLINK_GRAY);
                groupAnimations_[animation]->start();
                for (int j = 0; j < BATTERY_LEVELS; j++) {
                    layout_->GetRootPane()->FindPaneByName(sBatteryPaneNames[i][j], true)->SetVisible(false);
                }
                if (info_->cursor == 0) {
                    cursorLayouts_[i]->GetRootPane()->FindPaneByName(sCursorPaneName, true)->SetVisible(false);
                }
                drawWait_[i] = 0;
                isConnected_[i] = false;
                controllers_[i]->setInValidPos();
                controllers_[i]->clrKpadButton();
                controllers_[i]->disconnect();
            }
            resetPointer(i);
        }
    }
    if (infoFrame_ > INFO_TIME) {
        infoFrame_ = 0;
    } else {
        infoFrame_++;
    }
}

void HomeButton::updateController(int channel) {
    int animation;
    if (isActive()) {
        HBController* controller = controllers_[channel]->getController();
        f32 x = controller->x * 608.0f / 2.0f;
        f32 y = controller->y * 456.0f / 2.0f;
        if (isAdjusted_) {
            x *= info_->adjust.x;
            y *= info_->adjust.y;
        }
        paneManager_->update(channel, x, -y, controller->trigger, controller->hold, controller->release, controller);
        if ((controller->trigger & WPAD_BUTTON_HOME) && isActive()) {
            if (sequence_ == SEQUENCE_SETTINGS) {
                paneManager_->update(channel, 0.0f, -180.0f, 0, 0, 0, NULL);
                pairAnimations_[PAIR_MENU_BAR_PUSH]->start();
                current_ = PAIR_CLOSE_BAR_PUSH;
                pairAnimations_[current_]->start();
                pairAnimations_[PAIR_SETTINGS_DOWN]->start();
                state_ = STATE_BAR;
                sequence_ = SEQUENCE_MENU;
                playSound(HBM_SOUND_CLOSE_CONTROLLER);
            } else if (sequence_ == SEQUENCE_MENU) {
                if (pairAnimations_[PAIR_MENU_BAR_IN]->isPlaying()) {
                    pairAnimations_[PAIR_MENU_BAR_IN]->stop();
                }
                if (pairAnimations_[PAIR_MENU_BAR_OUT]->isPlaying()) {
                    pairAnimations_[PAIR_MENU_BAR_OUT]->stop();
                }
                selected_ = HBM_SELECT_HOMEBTN;
                current_ = PAIR_MENU_BAR_PUSH;
                pairAnimations_[current_]->start();
                state_ = STATE_RETURN;
                playSound(HBM_SOUND_RETURN_APP);
            } else if (sequence_ == SEQUENCE_GUIDE) {
                if (guideAnimations_[GUIDE_BAR_IN]->isPlaying()) {
                    guideAnimations_[GUIDE_BAR_IN]->stop();
                }
                if (guideAnimations_[GUIDE_BAR_OUT]->isPlaying()) {
                    guideAnimations_[GUIDE_BAR_OUT]->stop();
                }
                selected_ = HBM_SELECT_HOMEBTN;
                current_ = GUIDE_END;
                guideAnimations_[current_]->start();
                state_ = STATE_GUIDE_RETURN;
                playSound(HBM_SOUND_RETURN_APP);
            }
        } else if (sequence_ == SEQUENCE_SETTINGS && isActive()) {
            if (controller->trigger & WPAD_BUTTON_MINUS) {
                if (volume_ > 0) {
                    volume_--;
                    animation = findGroupAnimator(volume_ + GROUP_VOLUME, ANIMATION_VOLUME_YELLOW);
                    groupAnimations_[animation]->stop();
                    animation = findGroupAnimator(volume_ + GROUP_VOLUME, ANIMATION_VOLUME_GRAY);
                    groupAnimations_[animation]->start();
                    animation = findGroupAnimator(GROUP_MINUS_PUSH, ANIMATION_SETTING_PUSH);
                    groupAnimations_[animation]->start();
                    if (volume_ == 0) {
                        playSound(HBM_SOUND_VOLUME_MINUS_LIMIT);
                        for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                            getController(i)->setSpeakerVol(volume_ / 10.0f);
                            getController(i)->playSound(1);
                        }
                    } else {
                        playSound(HBM_SOUND_VOLUME_MINUS);
                        for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                            getController(i)->setSpeakerVol(volume_ / 10.0f);
                            getController(i)->playSound(1);
                        }
                    }
                } else {
                    playSound(HBM_SOUND_NOTHING_DONE);
                }
            } else if (controller->trigger & WPAD_BUTTON_PLUS) {
                if (volume_ < VOLUME_MAX) {
                    animation = findGroupAnimator(volume_ + GROUP_VOLUME, ANIMATION_VOLUME_GRAY);
                    groupAnimations_[animation]->stop();
                    animation = findGroupAnimator(volume_ + GROUP_VOLUME, ANIMATION_VOLUME_YELLOW);
                    groupAnimations_[animation]->start();
                    volume_++;
                    animation = findGroupAnimator(GROUP_PLUS_PUSH, ANIMATION_SETTING_PUSH);
                    groupAnimations_[animation]->start();
                    if (volume_ == VOLUME_MAX) {
                        playSound(HBM_SOUND_VOLUME_PLUS_LIMIT);
                        for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                            getController(i)->setSpeakerVol(volume_ / 10.0f);
                            getController(i)->playSound(1);
                        }
                    } else {
                        playSound(HBM_SOUND_VOLUME_PLUS);
                        for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                            getController(i)->setSpeakerVol(volume_ / 10.0f);
                            getController(i)->playSound(1);
                        }
                    }
                } else {
                    playSound(HBM_SOUND_NOTHING_DONE);
                }
            }
        }
    } else if (sequence_ == SEQUENCE_SETTINGS && state_ == STATE_CONNECT && !pairAnimations_[current_]->isPlaying()) {
        // Any button closes the window
        HBController* controller = controllers_[channel]->getController();
        if (controller->trigger) {
            connectFrame_ = connectTime_;
        }
    }
}

void HomeButton::updateCursor(int channel) {
    HBController* controller = controllers_[channel]->getController();
    nw4hbm::ut::Rect rect = layout_->GetLayoutRect();
    f32 x = controller->x * rect.right;
    f32 y = controller->y * rect.bottom;
    VEC2 position(x, y);
    cursorLayouts_[channel]->GetRootPane()->FindPaneByName(sCursorPaneName, true)->SetTranslate(position);
}

void HomeButton::updateTriggerTargets() {
    int i;
    switch (sequence_) {
    case SEQUENCE_MENU:
        for (i = 0; i < TOUCH_PANE_COUNT; i++) {
            if (i < TOUCH_MINUS || i == TOUCH_CONTROL) {
                Pane* pane = layout_->GetRootPane()->FindPaneByName(sTouchPaneNames[i], true);
                paneManager_->getPaneComponentByPane(pane)->setTriggerTarget(true);
            } else {
                Pane* pane = layout_->GetRootPane()->FindPaneByName(sTouchPaneNames[i], true);
                paneManager_->getPaneComponentByPane(pane)->setTriggerTarget(false);
            }
        }
        break;
    case SEQUENCE_SETTINGS:
        for (i = 0; i < TOUCH_PANE_COUNT; i++) {
            if ((i > TOUCH_MENU_BAR && i < TOUCH_YES) || i == TOUCH_CONTROL) {
                Pane* pane = layout_->GetRootPane()->FindPaneByName(sTouchPaneNames[i], true);
                paneManager_->getPaneComponentByPane(pane)->setTriggerTarget(true);
            } else {
                Pane* pane = layout_->GetRootPane()->FindPaneByName(sTouchPaneNames[i], true);
                paneManager_->getPaneComponentByPane(pane)->setTriggerTarget(false);
            }
        }
        break;
    case SEQUENCE_DIALOG:
        for (i = 0; i < TOUCH_PANE_COUNT; i++) {
            if (i < TOUCH_YES || i == TOUCH_CONTROL) {
                Pane* pane = layout_->GetRootPane()->FindPaneByName(sTouchPaneNames[i], true);
                paneManager_->getPaneComponentByPane(pane)->setTriggerTarget(false);
            } else {
                Pane* pane = layout_->GetRootPane()->FindPaneByName(sTouchPaneNames[i], true);
                paneManager_->getPaneComponentByPane(pane)->setTriggerTarget(true);
            }
        }
        break;
    case SEQUENCE_GUIDE:
        for (i = 0; i < TOUCH_PANE_COUNT; i++) {
            Pane* pane = layout_->GetRootPane()->FindPaneByName(sTouchPaneNames[i], true);
            paneManager_->getPaneComponentByPane(pane)->setTriggerTarget(false);
        }
        for (i = 0; i < GUIDE_TOUCH_PANE_COUNT; i++) {
            Pane* pane = guideLayout_->GetRootPane()->FindPaneByName(sGuidePaneNames[i], true);
            paneManager_->getPaneComponentByPane(pane)->setTriggerTarget(true);
        }
        break;
    case SEQUENCE_GUIDE_DIALOG:
        for (i = 0; i < GUIDE_TOUCH_PANE_COUNT; i++) {
            Pane* pane = guideLayout_->GetRootPane()->FindPaneByName(sGuidePaneNames[i], true);
            paneManager_->getPaneComponentByPane(pane)->setTriggerTarget(false);
        }
        for (i = 0; i < TOUCH_PANE_COUNT; i++) {
            if (i >= TOUCH_YES && i != TOUCH_CONTROL) {
                Pane* pane = layout_->GetRootPane()->FindPaneByName(sTouchPaneNames[i], true);
                paneManager_->getPaneComponentByPane(pane)->setTriggerTarget(true);
            }
        }
        break;
    }
}

void HomeButton::startPointEvent(const Pane* pane, void* data) {
    int animation;
    int number = getPaneNumber(pane);
    HBController* controller = static_cast<HBController*>(data);
    bool mustRumble = false;
    if (isActive() && number != -1 && !pointerCounts_[number]) {
        if (sequence_ != SEQUENCE_DIALOG && number < buttonCount_) {
            animation = findAnimator(number, BUTTON_IN);
            animations_[animation]->start();
            if (sequence_ == SEQUENCE_MENU) {
                playFocusSound();
                mustRumble = true;
            }
        } else {
            switch (number - buttonCount_) {
            case TOUCH_MENU_BAR:
                if (sequence_ == SEQUENCE_MENU) {
                    if (isMenuBarActive()) {
                        pairAnimations_[PAIR_MENU_BAR_IN]->start();
                        lastMenuBar_ = PAIR_MENU_BAR_IN;
                        nextMenuBar_ = 0;
                        playFocusSound();
                        mustRumble = true;
                    } else {
                        nextMenuBar_ = PAIR_MENU_BAR_IN;
                    }
                }
                break;
            case TOUCH_SETTINGS_BAR:
            case TOUCH_CONTROL:
                if (sequence_ == SEQUENCE_MENU) {
                    animation = findGroupAnimator(GROUP_SETTINGS_BAR_IN, ANIMATION_SETTINGS_BAR_IN);
                    if (isSettingsBarActive()) {
                        groupAnimations_[animation]->start();
                        lastSettingsBar_ = animation;
                        nextSettingsBar_ = 0;
                        playFocusSound();
                        mustRumble = true;
                    } else {
                        nextSettingsBar_ = animation;
                    }
                } else if (sequence_ == SEQUENCE_SETTINGS) {
                    animation = findGroupAnimator(GROUP_SETTINGS_BAR_IN, ANIMATION_CLOSE_BAR_IN);
                    if (isSettingsBarActive()) {
                        groupAnimations_[animation]->start();
                        lastSettingsBar_ = animation;
                        nextSettingsBar_ = 0;
                        playFocusSound();
                        mustRumble = true;
                    } else {
                        nextSettingsBar_ = animation;
                    }
                }
                break;
            case TOUCH_MINUS:
                if (sequence_ == SEQUENCE_SETTINGS) {
                    animation = findGroupAnimator(GROUP_MINUS, ANIMATION_SETTING_IN);
                    groupAnimations_[animation]->start();
                    playFocusSound();
                    mustRumble = true;
                }
                break;
            case TOUCH_PLUS:
                if (sequence_ == SEQUENCE_SETTINGS) {
                    animation = findGroupAnimator(GROUP_PLUS, ANIMATION_SETTING_IN);
                    groupAnimations_[animation]->start();
                    playFocusSound();
                    mustRumble = true;
                }
                break;
            case TOUCH_VIBRATION_ON:
                if (sequence_ == SEQUENCE_SETTINGS) {
                    animation = findGroupAnimator(GROUP_VIBRATION_ON, ANIMATION_SETTING_IN);
                    groupAnimations_[animation]->start();
                    playFocusSound();
                    mustRumble = true;
                }
                break;
            case TOUCH_VIBRATION_OFF:
                if (sequence_ == SEQUENCE_SETTINGS) {
                    animation = findGroupAnimator(GROUP_VIBRATION_OFF, ANIMATION_SETTING_IN);
                    groupAnimations_[animation]->start();
                    playFocusSound();
                    mustRumble = true;
                }
                break;
            case TOUCH_CONNECT:
                if (sequence_ == SEQUENCE_SETTINGS) {
                    animation = findGroupAnimator(GROUP_CONNECT, ANIMATION_SETTING_IN);
                    groupAnimations_[animation]->start();
                    playFocusSound();
                    mustRumble = true;
                }
                break;
            case TOUCH_YES:
                if (sequence_ == SEQUENCE_DIALOG || sequence_ == SEQUENCE_GUIDE_DIALOG) {
                    animation = findGroupAnimator(GROUP_YES, ANIMATION_ANSWER_IN);
                    groupAnimations_[animation]->start();
                    playFocusSound();
                    mustRumble = true;
                }
                break;
            case TOUCH_NO:
                if (sequence_ == SEQUENCE_DIALOG || sequence_ == SEQUENCE_GUIDE_DIALOG) {
                    animation = findGroupAnimator(GROUP_NO, ANIMATION_ANSWER_IN);
                    groupAnimations_[animation]->start();
                    playFocusSound();
                    mustRumble = true;
                }
                break;
            case TOUCH_GUIDE_BUTTON:
                if (sequence_ == SEQUENCE_GUIDE) {
                    guideAnimations_[GUIDE_BUTTON_IN]->start();
                    Pane* button = guideLayout_->GetRootPane()->FindPaneByName(sGuidePaneNames[0], true);
                    button->SetSize(Size(356.4f, 70.4f));
                    playFocusSound();
                    mustRumble = true;
                }
                break;
            case TOUCH_GUIDE_BAR:
                if (sequence_ == SEQUENCE_GUIDE) {
                    if (isGuideBarActive()) {
                        guideAnimations_[GUIDE_BAR_IN]->start();
                        lastGuideBar_ = GUIDE_BAR_IN;
                        nextGuideBar_ = 0;
                        playFocusSound();
                    } else {
                        nextGuideBar_ = GUIDE_BAR_IN;
                    }
                    playFocusSound();
                    mustRumble = true;
                }
                break;
            }
        }
    }

    if (number == buttonCount_ + TOUCH_SETTINGS_BAR || number == buttonCount_ + TOUCH_CONTROL) {
        pointerCounts_[buttonCount_ + TOUCH_SETTINGS_BAR]++;
        pointerCounts_[buttonCount_ + TOUCH_CONTROL]++;
    } else {
        pointerCounts_[number]++;
    }
    if (mustRumble && controller != NULL) {
        if (!getController(controller->channel)->isRumbling() && rumbleWaitFrames_[controller->channel] <= 0.0f) {
            rumbleFrames_[controller->channel] = POINT_RUMBLE_TIME;
            getController(controller->channel)->startMotor();
        }
    }
}

void HomeButton::startLeftEvent(const Pane* pane) {
    int animation;
    int number = getPaneNumber(pane);
    if (0 < pointerCounts_[number]) {
        if (number == buttonCount_ + TOUCH_SETTINGS_BAR || number == buttonCount_ + TOUCH_CONTROL) {
            pointerCounts_[buttonCount_ + TOUCH_SETTINGS_BAR]--;
            pointerCounts_[buttonCount_ + TOUCH_CONTROL]--;
        } else {
            pointerCounts_[number]--;
        }
    }
    if (isActive() && number != -1 && !pointerCounts_[number]) {
        if (sequence_ != SEQUENCE_DIALOG && number < buttonCount_) {
            animation = findAnimator(number, BUTTON_OUT);
            animations_[animation]->start();
        } else {
            switch (number - buttonCount_) {
            case TOUCH_MENU_BAR:
                if (sequence_ == SEQUENCE_MENU) {
                    if (isMenuBarActive()) {
                        pairAnimations_[PAIR_MENU_BAR_OUT]->start();
                        lastMenuBar_ = PAIR_MENU_BAR_OUT;
                        nextMenuBar_ = 0;
                    } else {
                        nextMenuBar_ = PAIR_MENU_BAR_OUT;
                    }
                }
                break;
            case TOUCH_SETTINGS_BAR:
            case TOUCH_CONTROL:
                if (sequence_ == SEQUENCE_MENU) {
                    animation = findGroupAnimator(GROUP_SETTINGS_BAR_OUT, ANIMATION_SETTINGS_BAR_OUT);
                    if (isSettingsBarActive()) {
                        groupAnimations_[animation]->start();
                        lastSettingsBar_ = animation;
                        nextSettingsBar_ = 0;
                    } else {
                        nextSettingsBar_ = animation;
                    }
                } else if (sequence_ == SEQUENCE_SETTINGS) {
                    animation = findGroupAnimator(GROUP_SETTINGS_BAR_OUT, ANIMATION_CLOSE_BAR_OUT);
                    if (isSettingsBarActive()) {
                        groupAnimations_[animation]->start();
                        lastSettingsBar_ = animation;
                        nextSettingsBar_ = 0;
                    } else {
                        nextSettingsBar_ = animation;
                    }
                }
                break;
            case TOUCH_MINUS:
                if (sequence_ == SEQUENCE_SETTINGS) {
                    animation = findGroupAnimator(GROUP_MINUS, ANIMATION_SETTING_OUT);
                    groupAnimations_[animation]->start();
                }
                break;
            case TOUCH_PLUS:
                if (sequence_ == SEQUENCE_SETTINGS) {
                    animation = findGroupAnimator(GROUP_PLUS, ANIMATION_SETTING_OUT);
                    groupAnimations_[animation]->start();
                }
                break;
            case TOUCH_VIBRATION_ON:
                if (sequence_ == SEQUENCE_SETTINGS) {
                    animation = findGroupAnimator(GROUP_VIBRATION_ON, ANIMATION_SETTING_OUT);
                    groupAnimations_[animation]->start();
                }
                break;
            case TOUCH_VIBRATION_OFF:
                if (sequence_ == SEQUENCE_SETTINGS) {
                    animation = findGroupAnimator(GROUP_VIBRATION_OFF, ANIMATION_SETTING_OUT);
                    groupAnimations_[animation]->start();
                }
                break;
            case TOUCH_CONNECT:
                if (sequence_ == SEQUENCE_SETTINGS) {
                    animation = findGroupAnimator(GROUP_CONNECT, ANIMATION_SETTING_OUT);
                    groupAnimations_[animation]->start();
                }
                break;
            case TOUCH_YES:
                if (sequence_ == SEQUENCE_DIALOG || sequence_ == SEQUENCE_GUIDE_DIALOG) {
                    animation = findGroupAnimator(GROUP_YES, ANIMATION_ANSWER_OUT);
                    groupAnimations_[animation]->start();
                }
                break;
            case TOUCH_NO:
                if (sequence_ == SEQUENCE_DIALOG || sequence_ == SEQUENCE_GUIDE_DIALOG) {
                    animation = findGroupAnimator(GROUP_NO, ANIMATION_ANSWER_OUT);
                    groupAnimations_[animation]->start();
                }
                break;
            case TOUCH_GUIDE_BUTTON:
                if (sequence_ == SEQUENCE_GUIDE) {
                    guideAnimations_[GUIDE_BUTTON_OUT]->start();
                    Pane* button = guideLayout_->GetRootPane()->FindPaneByName(sGuidePaneNames[0], true);
                    button->SetSize(Size(324.0f, 64.0f));
                }
                break;
            case TOUCH_GUIDE_BAR:
                if (sequence_ == SEQUENCE_GUIDE) {
                    if (isGuideBarActive()) {
                        guideAnimations_[GUIDE_BAR_OUT]->start();
                        lastGuideBar_ = GUIDE_BAR_OUT;
                        nextGuideBar_ = 0;
                    } else {
                        nextGuideBar_ = GUIDE_BAR_OUT;
                    }
                }
                break;
            }
        }
    }
}

void HomeButton::startTriggerEvent(const Pane* pane) {
    int animation;
    int number = getPaneNumber(pane);
    if (isActive() && number != -1) {
        if (sequence_ == SEQUENCE_MENU && number < buttonCount_) {
            selected_ = static_cast<HBMSelectBtnNum>(number + 1);
            current_ = findAnimator(number + BUTTON_MAX, BUTTON_PUSH);
            animations_[current_]->start();
            playSound(HBM_SOUND_SELECT);
            if (hasDialog_[number]) {
                state_ = STATE_BUTTON;
                sequence_ = SEQUENCE_DIALOG;
                Pane* textPane = layout_->GetRootPane()->FindPaneByName(sTextPaneNames[TEXT_DIALOG], true);
                TextBox* textBox = nw4hbm::ut::DynamicCast<TextBox*>(textPane);
                u16 length;
                // The warning about the data comes after the question
                if (info_->messageFlag & (number + 1)) {
                    for (length = 0; true; length++) {
                        if (texts_[info_->region][number + 2][length] == L'\xFF1F') {
                            break;
                        }
                        if (texts_[info_->region][number + 2][length] == L'?') {
                            break;
                        }
                    }
                } else {
                    for (length = 0; true; length++) {
                        if (texts_[info_->region][number + 2][length + 1] == L'"') {
                            break;
                        }
                    }
                }
                textBox->SetString(texts_[info_->region][number + 2], 0, ++length);
                layout_->GetRootPane()->FindPaneByName(sTextPaneNames[TEXT_DIALOG], true)->SetVisible(true);
                textBox->SetFont(font_);
            } else if (selected_ == HBM_SELECT_BTN3) {
                if (pairAnimations_[PAIR_MENU_BAR_OUT]->isPlaying()) {
                    pairAnimations_[PAIR_MENU_BAR_OUT]->stop();
                }
                if (pairAnimations_[PAIR_MENU_BAR_IN]->isPlaying()) {
                    pairAnimations_[PAIR_MENU_BAR_IN]->stop();
                }
                animation = findGroupAnimator(GROUP_SETTINGS_BAR_IN, ANIMATION_SETTINGS_BAR_IN);
                groupAnimations_[animation]->stop();
                groupAnimations_[animation]->initFrame();
                animation = findGroupAnimator(GROUP_SETTINGS_BAR_OUT, ANIMATION_SETTINGS_BAR_OUT);
                groupAnimations_[animation]->stop();
                groupAnimations_[animation]->initFrame();
                nextMenuBar_ = 0;
                nextSettingsBar_ = 0;
                lastMenuBar_ = 0;
                lastSettingsBar_ = 0;
                nextGuideBar_ = 0;
                lastGuideBar_ = 0;
                selected_ = HBM_SELECT_BTN4;
                current_ = PAIR_MENU_BAR_PUSH;
                pairAnimations_[current_]->start();
                state_ = STATE_GUIDE_START;
                sequence_ = SEQUENCE_GUIDE;
            } else {
                state_ = STATE_SELECTED;
            }
        } else {
            switch (number - buttonCount_) {
            case TOUCH_MENU_BAR:
                if (pairAnimations_[PAIR_MENU_BAR_OUT]->isPlaying()) {
                    pairAnimations_[PAIR_MENU_BAR_OUT]->stop();
                }
                if (pairAnimations_[PAIR_MENU_BAR_IN]->isPlaying()) {
                    pairAnimations_[PAIR_MENU_BAR_IN]->stop();
                }
                selected_ = HBM_SELECT_HOMEBTN;
                current_ = PAIR_MENU_BAR_PUSH;
                pairAnimations_[current_]->start();
                state_ = STATE_RETURN;
                playSound(HBM_SOUND_RETURN_APP);
                break;
            case TOUCH_SETTINGS_BAR:
            case TOUCH_CONTROL:
                if (sequence_ == SEQUENCE_SETTINGS) {
                    pairAnimations_[PAIR_MENU_BAR_PUSH]->start();
                    pairAnimations_[PAIR_SETTINGS_DOWN]->start();
                    current_ = PAIR_CLOSE_BAR_PUSH;
                    pairAnimations_[current_]->start();
                    state_ = STATE_BAR;
                    sequence_ = SEQUENCE_MENU;
                    playSound(HBM_SOUND_CLOSE_CONTROLLER);
                } else if (sequence_ == SEQUENCE_MENU) {
                    pairAnimations_[PAIR_SETTINGS_BAR_PUSH]->start();
                    current_ = PAIR_SETTINGS_UP;
                    pairAnimations_[current_]->start();
                    state_ = STATE_BAR;
                    for (int i = TOUCH_MINUS; i < TOUCH_YES; i++) {
                        layout_->GetRootPane()->FindPaneByName(sTouchPaneNames[i], true)->SetVisible(true);
                    }
                    sequence_ = SEQUENCE_SETTINGS;
                    playSound(HBM_SOUND_SELECT);
                }
                break;
            case TOUCH_MINUS:
                if (volume_ > 0) {
                    volume_--;
                    animation = findGroupAnimator(volume_ + GROUP_VOLUME, ANIMATION_VOLUME_YELLOW);
                    groupAnimations_[animation]->stop();
                    animation = findGroupAnimator(volume_ + GROUP_VOLUME, ANIMATION_VOLUME_GRAY);
                    groupAnimations_[animation]->start();
                    if (volume_ == 0) {
                        playSound(HBM_SOUND_VOLUME_MINUS_LIMIT);
                        for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                            getController(i)->setSpeakerVol(volume_ / 10.0f);
                            getController(i)->playSound(1);
                        }
                    } else {
                        playSound(HBM_SOUND_VOLUME_MINUS);
                        for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                            getController(i)->setSpeakerVol(volume_ / 10.0f);
                            getController(i)->playSound(1);
                        }
                    }
                    animation = findGroupAnimator(GROUP_MINUS_PUSH, ANIMATION_SETTING_PUSH);
                    groupAnimations_[animation]->start();
                } else {
                    playSound(HBM_SOUND_NOTHING_DONE);
                }
                break;
            case TOUCH_PLUS:
                if (volume_ < VOLUME_MAX) {
                    animation = findGroupAnimator(volume_ + GROUP_VOLUME, ANIMATION_VOLUME_GRAY);
                    groupAnimations_[animation]->stop();
                    animation = findGroupAnimator(volume_ + GROUP_VOLUME, ANIMATION_VOLUME_YELLOW);
                    groupAnimations_[animation]->start();
                    volume_++;
                    if (volume_ == VOLUME_MAX) {
                        playSound(HBM_SOUND_VOLUME_PLUS_LIMIT);
                        for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                            getController(i)->setSpeakerVol(volume_ / 10.0f);
                            getController(i)->playSound(1);
                        }
                    } else {
                        playSound(HBM_SOUND_VOLUME_PLUS);
                        for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                            getController(i)->setSpeakerVol(volume_ / 10.0f);
                            getController(i)->playSound(1);
                        }
                    }
                    animation = findGroupAnimator(GROUP_PLUS_PUSH, ANIMATION_SETTING_PUSH);
                    groupAnimations_[animation]->start();
                } else {
                    playSound(HBM_SOUND_NOTHING_DONE);
                }
                break;
            case TOUCH_VIBRATION_ON:
                if (!isVibrationEnabled_) {
                    isVibrationEnabled_ = true;
                    setVibration(isVibrationEnabled_);
                    animation = findGroupAnimator(GROUP_VIBRATION_OFF_PUSH, ANIMATION_VIBRATION_YELLOW);
                    groupAnimations_[animation]->start();
                    current_ = findGroupAnimator(GROUP_VIBRATION_TEST, ANIMATION_VIBRATION_WHITE);
                    groupAnimations_[current_]->start();
                    playSound(HBM_SOUND_RUMBLE_ON);
                } else {
                    current_ = findGroupAnimator(GROUP_VIBRATION_TEST, ANIMATION_VIBRATION_AGAIN);
                    groupAnimations_[current_]->start();
                    playSound(HBM_SOUND_NOTHING_DONE);
                }
                for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                    getController(i)->startMotor();
                    rumbleFrames_[i] = 0.0f;
                    rumbleWaitFrames_[i] = 0.0f;
                }
                state_ = STATE_VIBRATION;
                break;
            case TOUCH_VIBRATION_OFF:
                if (isVibrationEnabled_) {
                    isVibrationEnabled_ = false;
                    setVibration(isVibrationEnabled_);
                    animation = findGroupAnimator(GROUP_VIBRATION_OFF_PUSH, ANIMATION_VIBRATION_WHITE);
                    groupAnimations_[animation]->start();
                    current_ = findGroupAnimator(GROUP_VIBRATION_ON_PUSH, ANIMATION_VIBRATION_YELLOW);
                    groupAnimations_[current_]->start();
                    playSound(HBM_SOUND_RUMBLE_OFF);
                } else {
                    playSound(HBM_SOUND_NOTHING_DONE);
                }
                state_ = STATE_VIBRATION;
                break;
            case TOUCH_CONNECT:
                current_ = findGroupAnimator(GROUP_CONNECT_PUSH, ANIMATION_SETTING_PUSH);
                groupAnimations_[current_]->start();
                state_ = STATE_STOP_MOTORS;
                setReassigned(true);
                for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                    rumbleFrames_[i] = 0.0f;
                    rumbleWaitFrames_[i] = 0.0f;
                    getController(i)->stopMotor();
                    getController(i)->setEnableRumble(false);
                }
                stopMotorsFrames_ = STOP_MOTORS_TIME / getInstance()->getInfo()->frameDelta;
                layout_->GetRootPane()->FindPaneByName(sTextPaneNames[TEXT_CONNECT_1], true)->SetVisible(true);
                layout_->GetRootPane()->FindPaneByName(sTextPaneNames[TEXT_CONNECT_2], true)->SetVisible(true);
                playSound(HBM_SOUND_SELECT);
                playSound(HBM_SOUND_START_CONNECT_WINDOW);
                break;
            case TOUCH_YES:
                current_ = findGroupAnimator(GROUP_YES_PUSH, ANIMATION_ANSWER_PUSH);
                groupAnimations_[current_]->start();
                state_ = STATE_ANSWER;
                sequence_ = SEQUENCE_MENU;
                if (selected_ == HBM_SELECT_BTN1) {
                    playSound(HBM_SOUND_GOTO_MENU);
                    fader_.setHasColor(false);
                } else if (selected_ == HBM_SELECT_BTN2) {
                    playSound(HBM_SOUND_RESET_APP);
                    fader_.setHasColor(true);
                } else if (selected_ == HBM_SELECT_BTN4) {
                    playSound(HBM_SOUND_RESET_APP);
                    fader_.setHasColor(false);
                    sequence_ = SEQUENCE_GUIDE;
                }
                break;
            case TOUCH_NO:
                current_ = findGroupAnimator(GROUP_NO_PUSH, ANIMATION_ANSWER_PUSH);
                groupAnimations_[current_]->start();
                state_ = STATE_ANSWER;
                selected_ = HBM_SELECT_NULL;
                if (sequence_ <= SEQUENCE_DIALOG) {
                    sequence_ = SEQUENCE_MENU;
                } else {
                    sequence_ = SEQUENCE_GUIDE;
                }
                playSound(HBM_SOUND_CANCEL);
                break;
            case TOUCH_GUIDE_BUTTON: {
                current_ = findAnimator(BUTTON_MAX, BUTTON_PUSH);
                animations_[current_]->start();
                playSound(HBM_SOUND_SELECT);
                state_ = STATE_BUTTON;
                sequence_ = SEQUENCE_GUIDE_DIALOG;
                Pane* textPane = layout_->GetRootPane()->FindPaneByName(sTextPaneNames[TEXT_DIALOG], true);
                TextBox* textBox = nw4hbm::ut::DynamicCast<TextBox*>(textPane);
                u16 length;
                if (info_->messageFlag & HBM_MESSAGE_NOSAVE_MENU) {
                    for (length = 0; true; length++) {
                        if (guideTexts_[info_->region][0][length] == L'\xFF1F') {
                            break;
                        }
                        if (guideTexts_[info_->region][0][length] == L'?') {
                            break;
                        }
                    }
                } else {
                    for (length = 0; true; length++) {
                        if (guideTexts_[info_->region][0][length + 1] == L'"') {
                            break;
                        }
                    }
                }
                textBox->AllocStringBuffer(length + 1);
                textBox->SetString(guideTexts_[info_->region][0], 0, ++length);
                layout_->GetRootPane()->FindPaneByName(sTextPaneNames[TEXT_DIALOG], true)->SetVisible(true);
                textBox->SetFont(guideFont_);
                break;
            }
            case TOUCH_GUIDE_BAR:
                if (guideAnimations_[GUIDE_BAR_OUT]->isPlaying()) {
                    guideAnimations_[GUIDE_BAR_OUT]->stop();
                }
                if (guideAnimations_[GUIDE_BAR_IN]->isPlaying()) {
                    guideAnimations_[GUIDE_BAR_IN]->stop();
                }
                selected_ = HBM_SELECT_HOMEBTN;
                current_ = GUIDE_END;
                guideAnimations_[GUIDE_END]->start();
                state_ = STATE_GUIDE_RETURN;
                playSound(HBM_SOUND_RETURN_APP);
                break;
            }
        }
    }
}

// Without a pointer on them
void HomeButton::resetButtons() {
    int animation;
    for (int i = 0; i < buttonCount_; i++) {
        if (!pointerCounts_[i]) {
            continue;
        }
        animation = findAnimator(i, BUTTON_OUT);
        animations_[animation]->start();
        pointerCounts_[i] = 0;
    }
    // Bug: these two clear the count of each other
    if (pointerCounts_[buttonCount_]) {
        pairAnimations_[PAIR_MENU_BAR_OUT]->start();
        pointerCounts_[buttonCount_ + TOUCH_SETTINGS_BAR] = 0;
    }
    if (pointerCounts_[buttonCount_ + TOUCH_SETTINGS_BAR]) {
        if (sequence_ == SEQUENCE_SETTINGS) {
            if (!connectFrame_) {
                animation = findGroupAnimator(GROUP_SETTINGS_BAR_OUT, ANIMATION_CLOSE_BAR_OUT);
                groupAnimations_[animation]->start();
                pointerCounts_[buttonCount_] = 0;
            }
        } else {
            animation = findGroupAnimator(GROUP_SETTINGS_BAR_OUT, ANIMATION_SETTINGS_BAR_OUT);
            groupAnimations_[animation]->start();
            pointerCounts_[buttonCount_] = 0;
        }
    }
    if (pointerCounts_[buttonCount_ + TOUCH_GUIDE_BUTTON]) {
        guideAnimations_[GUIDE_BUTTON_OUT]->start();
        pointerCounts_[buttonCount_ + TOUCH_GUIDE_BUTTON] = 0;
        Pane* button = guideLayout_->GetRootPane()->FindPaneByName(sGuidePaneNames[0], true);
        button->SetSize(Size(324.0f, 64.0f));
    }
    if (pointerCounts_[buttonCount_ + TOUCH_GUIDE_BAR]) {
        guideAnimations_[GUIDE_BAR_OUT]->start();
        pointerCounts_[buttonCount_ + TOUCH_GUIDE_BAR] = 0;
    }
}

void HomeButton::resetSettings() {
    int animation;
    for (int i = 0; i < 5; i++) {
        animation = findGroupAnimator(i + GROUP_MINUS, ANIMATION_SETTING_OUT);
        groupAnimations_[animation]->start();
    }
}

void HomeButton::resetWindow() {
    int animation;
    animation = findGroupAnimator(GROUP_YES, ANIMATION_ANSWER_OUT);
    groupAnimations_[animation]->start();
    animation = findGroupAnimator(GROUP_NO, ANIMATION_ANSWER_OUT);
    groupAnimations_[animation]->start();
}

void HomeButton::resetBattery() {
    for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        for (int j = 0; j < BATTERY_LEVELS; j++) {
            layout_->GetRootPane()->FindPaneByName(sBatteryPaneNames[i][j], true)->SetVisible(false);
        }
    }
}

void HomeButton::resetPointer(int pointer) {
    if (pointer < 0) {
        for (int i = 0; i < 8; i++) {
            paneManager_->update(i, -10000.0f, -10000.0f, 0, 0, 0, NULL);
        }
    } else {
        paneManager_->update(pointer, -10000.0f, -10000.0f, 0, 0, 0, NULL);
    }
}

bool HomeButton::isActive() const {
    return state_ == STATE_READY || state_ == STATE_GUIDE_READY;
}

bool HomeButton::isMenuBarActive() const {
    bool result = true;
    if (!isActive() || pairAnimations_[PAIR_MENU_BAR_OUT]->isPlaying() ||
        pairAnimations_[PAIR_MENU_BAR_IN]->isPlaying()) {
        result = false;
    }
    return result;
}

bool HomeButton::isSettingsBarActive() {
    bool result = true;
    int animations[4];
    animations[0] = findGroupAnimator(GROUP_SETTINGS_BAR_IN, ANIMATION_SETTINGS_BAR_IN);
    animations[1] = findGroupAnimator(GROUP_SETTINGS_BAR_OUT, ANIMATION_SETTINGS_BAR_OUT);
    animations[2] = findGroupAnimator(GROUP_SETTINGS_BAR_IN, ANIMATION_CLOSE_BAR_IN);
    animations[3] = findGroupAnimator(GROUP_SETTINGS_BAR_OUT, ANIMATION_CLOSE_BAR_OUT);
    if (!isActive() || groupAnimations_[animations[0]]->isPlaying() || groupAnimations_[animations[1]]->isPlaying() ||
        groupAnimations_[animations[2]]->isPlaying() || groupAnimations_[animations[3]]->isPlaying()) {
        result = false;
    }
    return result;
}

bool HomeButton::isGuideBarActive() const {
    bool result = true;
    if (!isActive() || guideAnimations_[GUIDE_BAR_IN]->isPlaying() || guideAnimations_[GUIDE_BAR_OUT]->isPlaying()) {
        result = false;
    }
    return result;
}

// The buttons, then the panes of TouchPane. -1 for the other panes.
int HomeButton::getPaneNumber(const Pane* pane) {
    int result = -1;
    const char* name = pane->GetName();
    if (guideLayout_->GetRootPane()->FindPaneByName(name, true) == pane) {
        for (int i = 0; i < GUIDE_TOUCH_PANE_COUNT; i++) {
            if (!strcmp(name, getGuidePaneName(i))) {
                result = i + buttonCount_ + TOUCH_GUIDE_BUTTON;
                break;
            }
        }
    }
    for (int i = 0; i < buttonCount_; i++) {
        if (!strcmp(name, getButtonPaneName(i))) {
            result = i;
            break;
        }
    }
    for (int i = 0; i < TOUCH_PANE_COUNT; i++) {
        if (!strcmp(name, getTouchPaneName(i))) {
            result = i + buttonCount_;
            break;
        }
    }
    return result;
}

int HomeButton::findAnimator(int button, int animation) {
    for (int i = 0; i < animationCount_; i++) {
        if (ANIMATIONS[i].group == button && ANIMATIONS[i].animation == animation) {
            return i;
        }
    }
    return -1;
}

int HomeButton::findGroupAnimator(int group, int animation) {
    for (int i = 0; i < GROUP_ANIMATION_COUNT; i++) {
        if (GROUP_ANIMATIONS[i].group == group && GROUP_ANIMATIONS[i].animation == animation) {
            return i;
        }
    }
    return -1;
}

HBMSelectBtnNum HomeButton::getSelectedButton() {
    if (state_ != STATE_END) {
        return HBM_SELECT_NULL;
    }
    return selected_;
}

void HomeButton::playFocusSound() {
    if (focusSoundWait_ <= FOCUS_SOUND_TIME) {
        return;
    }
    playSound(HBM_SOUND_FOCUS);
    focusSoundWait_ = 0;
}

void HomeButton::setAdjustFlag(int adjust) {
    VEC2 scale;
    isAdjusted_ = static_cast<bool>(adjust);
    drawInfo_.SetLocationAdjust(isAdjusted_);
    if (isAdjusted_) {
        scale = VEC2(info_->adjust.x, info_->adjust.y);
        layout_->GetRootPane()->SetScale(scale);
        guideLayout_->GetRootPane()->SetScale(scale);
        if (info_->cursor == 0) {
            for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                cursorLayouts_[i]->GetRootPane()->SetScale(scale);
            }
        }
    } else {
        scale = VEC2(1.0f, 1.0f);
        layout_->GetRootPane()->SetScale(scale);
        guideLayout_->GetRootPane()->SetScale(scale);
        if (info_->cursor == 0) {
            for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
                cursorLayouts_[i]->GetRootPane()->SetScale(scale);
            }
        }
    }
}

// From 0 to 10 in the menu, and to 127 in the system
void HomeButton::setVolume(int volume) {
    WPADSetSpeakerVolume(volume * 12.7f);
}

int HomeButton::getVolume() {
    return WPADGetSpeakerVolume() * (1.0f / 12.7f) + 0.9f;
}

void HomeButton::setVibration(bool isEnabled) {
    WPADEnableMotor(isEnabled);
}

bool HomeButton::getVibration() {
    return WPADIsMotorEnabled();
}

void HomeButtonEventHandler::onEvent(u32 id, u32 event, void* data) {
    gui::PaneComponent* component = static_cast<gui::PaneComponent*>(manager_->getComponent(id));
    const Pane* pane = component->getPane();
    HomeButton* menu = getMenu();
    HBController* controller = static_cast<HBController*>(data);
    switch (event) {
    case gui::EVENT_ON_POINT:
        menu->startPointEvent(pane, data);
        break;
    case gui::EVENT_OFF_POINT:
        menu->startLeftEvent(pane);
        break;
    case gui::EVENT_TRIGGER:
        if (controller->trigger & WPAD_BUTTON_A) {
            menu->startTriggerEvent(pane);
        }
        break;
    }
}

// The reset button of the console closes the menu from any state
void HomeButton::startBlackOut() {
    if (!isBlackOutStarted_) {
        isBlackOutStarted_ = true;
        for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
            controllers_[i]->stopMotor();
        }
        mustInitBattery_ = false;
        mustInitSettings_ = false;
        mustStopConnect_ = false;
        mustEndMessage_ = false;
        switch (state_) {
        case STATE_START:
            mustInitBattery_ = true;
        case STATE_OPENING:
            mustInitSettings_ = true;
            break;
        case STATE_STOP_MOTORS:
        case STATE_CONNECT:
        case STATE_CONNECTED_ALL:
        case STATE_CONNECT_END:
            if ((state_ == STATE_STOP_MOTORS && current_ == PAIR_CONNECT_IN) ||
                (state_ == STATE_CONNECT && !isConnecting_)) {
                OSCancelAlarm(&syncAlarm_);
                WPADSetSimpleSyncCallback(oldSyncCallback_);
            } else if (!isConnectEnded_ && state_ > STATE_STOP_MOTORS) {
                mustStopConnect_ = true;
                if (!WPADStopSimpleSync()) {
                    OSCancelAlarm(&syncAlarm_);
                    OSSetAlarmUserData(&syncAlarm_, reinterpret_cast<void*>(1));
                    OSSetAlarm(&syncAlarm_, OSMillisecondsToTicks(100), RetrySimpleSyncCallback);
                }
            } else {
                WPADSetSimpleSyncCallback(oldSyncCallback_);
            }
            mustEndMessage_ = true;
            break;
        }
        state_ = STATE_BLACK_OUT;
        fader_.start();
        selected_ = HBM_SELECT_BTN2;
        f32 length = fader_.getLength();
        fadeLength_ = length;
        if (info_->sound_callback != NULL) {
            info_->sound_callback(HBM_EVENT_BLACK_OUT, length);
        }
    }
}

void HomeButton::BlackFader::init(int length) {
    frame_ = 0;
    length_ = length;
    state_ = FADE_NONE;
    hasColor_ = true;
}

void HomeButton::BlackFader::calc() {
    if (state_ == FADE_OUT) {
        frame_++;
    } else if (state_ == FADE_IN) {
        frame_--;
    }
    if (frame_ < 0) {
        frame_ = 0;
    } else if (frame_ > length_) {
        frame_ = length_;
    }
}

bool HomeButton::BlackFader::isDone() {
    if (state_ == FADE_OUT) {
        if (frame_ == length_) {
            return true;
        }
    }
    if (state_ == FADE_IN) {
        if (frame_ == 0) {
            return true;
        }
    }
    return false;
}

void HomeButton::BlackFader::draw() {
    u8 alpha = frame_ * 255 / length_;
    InitGX();
    GXColor color = hasColor_ ? (GXColor){red_, green_, blue_, alpha} : (GXColor){0, 0, 0, alpha};
    DrawRectangle(-1000.0f, -1000.0f, 1000.0f, 1000.0f, color);
}

const int HomeButton::SOUND_HEAP_SIZE_2_BUTTONS = 0x60000;
const int HomeButton::SOUND_HEAP_SIZE_3_BUTTONS = 0x6F800;
const int HomeButton::SOUND_THREAD_PRIORITY = 4;
const int HomeButton::DVD_THREAD_PRIORITY = 3;

void HomeButton::updateSound() {
    AxSoundMain();
    for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        controllers_[i]->updateSound();
    }
}

void HomeButton::playSound(int sound) {
    int result = HBM_SOUND_PLAY;
    if (info_->sound_callback != NULL) {
        result = info_->sound_callback(HBM_EVENT_PLAY_SOUND, sound);
    }
    if (result == HBM_SOUND_PLAY) {
        PlaySeq(sound);
    }
}

void HomeButton::fadeSound(f32 gain) {
    if (selected_ == HBM_SELECT_BTN3) {
        return;
    }
    if (isSoundInitialized_) {
        AXSetAuxAReturnVolume(gain * 32768.0f);
    }
    SetVolumeAllSeq(gain);
}

// The operations guide has its own archive, but also uses files of the one of the menu
void HomeButton::createGuide(const HBMDataInfoEx* info) {
    guideInfo_ = info;
    char name[32] = "arc_";

    if (void* memory = HBMAllocMem(sizeof(MultiArcResourceAccessor))) {
        guideAccessor_ = new (memory) MultiArcResourceAccessor();
    }
    if (void* memory = HBMAllocMem(sizeof(ArcResourceLink))) {
        guideArchive_ = new (memory) ArcResourceLink();
    }
    if (void* memory = HBMAllocMem(sizeof(ArcResourceLink))) {
        menuArchive_ = new (memory) ArcResourceLink();
    }
    guideArchive_->Set(guideInfo_->layoutBuf, "arc");
    menuArchive_->Set(info_->layoutBuf, "arc");
    guideAccessor_->Attach(guideArchive_);
    guideAccessor_->Attach(menuArchive_);

    if (void* memory = HBMAllocMem(sizeof(Layout))) {
        guideLayout_ = new (memory) Layout();
    }
    void* layoutFile = guideAccessor_->GetResource(0, "arc.brlyt", NULL);
    guideLayout_->Build(layoutFile, guideAccessor_);
    void* fontFile = guideAccessor_->GetResource(0, FONT_FILENAME, NULL);
    if (void* memory = HBMAllocMem(sizeof(ResFont))) {
        guideFont_ = new (memory) ResFont();
    }
    guideFont_->SetResource(fontFile);

    for (int i = 0; i < GUIDE_ANIMATION_COUNT; i++) {
        name[4] = '\0';
        strcat(name, sGuideAnimationNames[i]);
        strcat(name, ".brlan");
        void* file = guideAccessor_->GetResource(0, name, NULL);
        if (void* memory = HBMAllocMem(sizeof(GroupAnmController))) {
            guideAnimations_[i] = new (memory) GroupAnmController();
        }
        guideAnimations_[i]->animation = guideLayout_->CreateAnimTransform(file, guideAccessor_);
        guideAnimations_[i]->group = guideLayout_->GetGroupContainer()->FindGroupByName(sGuideGroupNames[i]);
        PaneLinkList& panes = *guideAnimations_[i]->group->GetPaneList();
        for (PaneLinkList::Iterator it = panes.GetBeginIter(); it != panes.GetEndIter(); ++it) {
            it->pane->BindAnimation(guideAnimations_[i]->animation, false);
        }
        f32 length = guideAnimations_[i]->animation->GetFrameSize();
        guideAnimations_[i]->init(FrameController::ANIMATION_FORWARD, length, 0.0f, info_->frameDelta);
    }
    paneManager_->addLayoutScene(*guideLayout_);
    Pane* button = guideLayout_->GetRootPane()->FindPaneByName(sGuidePaneNames[0], true);
    button->SetTranslate(VEC2(-1.33f, -35.0f));
    readGuideText();
}

void HomeButton::destroyGuide() {
    if (guideAccessor_ == NULL) {
        return;
    }
    paneManager_->delLayoutScene(*guideLayout_);
    for (int i = 0; i < GUIDE_ANIMATION_COUNT; i++) {
        guideAnimations_[i]->~GroupAnmController();
        HBMFreeMem(guideAnimations_[i]);
        guideAnimations_[i] = NULL;
    }
    guideAccessor_->~MultiArcResourceAccessor();
    HBMFreeMem(guideAccessor_);
    HBMFreeMem(guideArchive_);
    HBMFreeMem(menuArchive_);
    guideAccessor_ = NULL;
    guideLayout_->~Layout();
    HBMFreeMem(guideLayout_);
    guideLayout_ = NULL;
    guideFont_->~ResFont();
    HBMFreeMem(guideFont_);
}

void HomeButton::readGuideText() {
    int i = 0;
    int region = 0;
    int text = 0;
    bool isInside = false;
    wchar_t* file = static_cast<wchar_t*>(guideInfo_->msgBuf);
    for (; file[i] != L'\0'; i++) {
        if (file[i] == L'"') {
            if (!isInside) {
                isInside = true;
                guideTexts_[region][text] = &file[i + 1];
                region++;
                if (region == REGION_COUNT) {
                    region = 0;
                    text++;
                }
            } else {
                isInside = false;
            }
        }
    }
}

} // namespace homebutton
