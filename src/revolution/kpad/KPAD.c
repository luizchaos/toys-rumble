#include "math.h"
#include "revolution/kpad.h"
#include "revolution/os.h"
#include "revolution/os/OSInterrupt.h"
#include "string.h"

#define BUTTON_MASK 0xFFFF
#define CORE_BUTTON_MASK 0x9F1F
#define FS_BUTTON_MASK (WPAD_BUTTON_Z | WPAD_BUTTON_C)

// Stands for a button state that no sample had
#define NO_BUTTONS BUTTON_MASK

// The remote sends 200 samples per second
#define SAMPLE_RATE 200.0f
#define REPEAT_WRAP 20000
#define REPEAT_NEVER 40000

#define RING_SAMPLES 16
#define REGULAR_SPOTS 2

// Distance in meters at which the sensor bar fills half of the camera image, divided by its length
#define VIEW_SCALE 0.383864f

#define ASPECT_RATIO ((f32)WPAD_DPD_HEIGHT / WPAD_DPD_WIDTH)
#define SPOT_SCALE (2.0f / (f32)WPAD_DPD_WIDTH)
#define SPOT_CENTER_X ((f32)(WPAD_DPD_WIDTH - 1) / (f32)WPAD_DPD_WIDTH)
#define SPOT_CENTER_Y ((f32)(WPAD_DPD_HEIGHT - 1) / (f32)WPAD_DPD_WIDTH)
#define SENSOR_BAR_OFFSET 0.2f
#define TRUSTED_SAMPLES 200

// Problems of a spot
#define SPOT_OUTSIDE 1
#define SPOT_DUPLICATE 2
#define SPOT_MISSING -1

#define SPOT_SEEN 0
#define SPOT_GUESSED -1

// Buttons of all samples of a read together, or of each one
#define BUTTONS_MERGED 0
#define BUTTONS_PER_SAMPLE 1

// Setup of the balance board, after it was turned on and its calibration was read
#define BOARD_START 0
#define BOARD_SETTLING 1
#define BOARD_ZEROING 2
#define BOARD_READY 3

#define BOARD_SENSORS 4
#define BOARD_CHAN WPAD_CHAN3
#define BOARD_TEMP_IS_BAD(temp) ((temp) == 127 || (temp) == -128)

#define BOARD_ERR_BATTERY -1
#define BOARD_ERR_NOT_READY -2
#define BOARD_ERR_TEMP -3
#define BOARD_ERR_NEGATIVE -4

#define HAS_CLASSIC_BUTTONS(dev) ((dev) == WPAD_DEV_CLASSIC || (dev) == WPAD_DEV_TRAIN || (dev) == WPAD_DEV_GUITAR)

// The sensor bar has a light at each end, which the camera sees as spots
typedef struct KPADSpot {
    Vec2 center;
    s8 error;
    s8 state;
    s8 unused[2];
} KPADSpot;

typedef union KPADSample {
    KPADStatus status;
    KPADUnifiedWpadStatus raw;
} KPADSample;

typedef struct KPADControlBlock {
    KPADStatus status;

    f32 posRadius;
    f32 posSensitivity;
    f32 horizonRadius;
    f32 horizonSensitivity;
    f32 distRadius;
    f32 distSensitivity;
    f32 accRadius;
    f32 accSensitivity;

    f32 originDist;
    Vec2 accHorizonOrigin;
    Vec2 barHorizonOrigin;
    Vec2 centerOrigin;
    f32 posScale;

    KPADSpot spots[WPAD_DPD_MAX_OBJECTS];
    KPADSpot bar[REGULAR_SPOTS]; // left and right end of the sensor bar
    s16 validSpots;

    u8 ringIndex;
    u8 ringCount;
    KPADUnifiedWpadStatus ring[RING_SAMPLES];
    KPADUnifiedWpadStatus* extraRing;
    u32 extraRingSize;

    f32 barLength;
    Vec2 barDirection;
    f32 barDist;
    f32 trustedBarLength;

    Vec rawAcc;
    Vec2 barHorizon;
    Vec2 accHorizon;
    Vec2 steadyHorizon; // follows accHorizon slowly
    u16 steadyWait;     // zero when the remote is steady enough to trust accHorizon
    u8 trustedCount;
    u8 locked;

    u16 repeatTime;
    u16 repeatNext;
    u16 repeatDelay;
    u16 repeatPulse;
    u16 clRepeatTime;
    u16 clRepeatNext;

    KPADControlDpdCallback dpdCallback;

    f32 accScaleX;
    f32 accScaleY;
    f32 accScaleZ;
    f32 fsAccScaleX;
    f32 fsAccScaleY;
    f32 fsAccScaleZ;

    Vec2 frameMin;
    Vec2 frameMax;
    f32 awaySpeedScale;
    f32 nearSpeedScale;
    f32 steadyRadiusSquared;
    f32 distScale;
    f32 minDist;

    WPADSamplingCallback samplingCallback;
    WPADConnectCallback connectCallback;

    u8 resetRequest;
    u8 extensionResetRequest;
    u8 dpdWanted;
    u8 dpdEnabled;
    u8 dpdBusy;
    u8 dpdFormat;
    u8 dpdStartReported;
    u8 dpdDoneReported;
    u8 aimRequest;
    u8 aimEnabled;
    u8 fsTiltFix;
    u8 buttonMode;

    KPADPlayMode posMode;
    KPADPlayMode horizonMode;
    KPADPlayMode distMode;
    KPADPlayMode accMode;

    u32 lastDevice;
    u8 gravityRequest;
} KPADControlBlock;

typedef void (*StickClamp)(Vec2* stick, s32 x, s32 y, s32 min, s32 max);

static const char* __KPADVersion = "<< RVL_SDK - KPAD \trelease build: Jun 22 2009 18:32:13 (0x4302_145) >>";

static Vec2 sDefaultCenter = {0.0f, 0.0f};
static f32 sDefaultDist = 1.0f;
static Vec2 sDefaultAccHorizon = {0.0f, -1.0f};
static Vec2 sDefaultBarHorizon = {1.0f, 0.0f};

// Length of the sensor bar in meters
f32 kp_obj_interval = 0.2f;

f32 kp_acc_horizon_pw = 0.05f;
f32 kp_ah_circle_radius = 0.07f;
f32 kp_ah_circle_pw = 0.06f;
u16 kp_ah_circle_ct = 100;
BOOL kp_stick_clamp_cross = FALSE;

f32 kp_err_outside_frame = 0.05f;
f32 kp_err_dist_min;
f32 kp_err_dist_max = 3.0f;
f32 kp_err_dist_speed = 0.04f;
f32 kp_err_first_inpr = 0.9f;
f32 kp_err_next_inpr = 0.9f;
f32 kp_err_acc_inpr = 0.9f;
f32 kp_err_up_inpr = 0.7f;
f32 kp_err_near_pos = 0.1f;

static f32 sDistScale;

static s32 sFSStickMin = 15;
static s32 sFSStickMax = 71;
static s32 sCLStickMin = 60;
static s32 sCLStickMax = 308;
static s32 sCLTriggerMin = 30;
static s32 sCLTriggerMax = 180;
static f32 sCoreAccMax = 3.4f;
static f32 sFSAccMax = 2.1f;
static s32 sTRTriggerMax = 256;
static s32 sGTRStickMax = 1024;
static u8 sBoardSettleSamples = 50;
static f32 sBoardSamples = 400.0f;
static f32 sFSTiltDegrees = 24.0f;

KPADControlBlock inside_kpads[WPAD_MAX_CONTROLLERS];
static s32 sTRTriggerMin = 0;
static s32 sGTRStickMin = 0;
static u8 sInitialized = FALSE;
static Vec2 sZero = {0.0f, 0.0f};
static Mtx sFSTiltMtx;
static f64 sBoardAverage[BOARD_SENSORS];
static f64 sBoardWeights[BOARD_SENSORS];
static f64 sBoardTGCWeight = 0.0;
static u16 sBoardSampleCount = 0;
static u8 sBoardState = BOARD_START;
static u8 sBoardWeighing = FALSE;
static u8 sBoardCalibrated = FALSE;
static u8 sBoardEnabled = FALSE;
static u8 sBoardBusy = FALSE;

// Pointer format and data format, without and with the pointer
static u8 sModes[][2] = {
    {WPAD_DPD_DISABLE, WPAD_FMT_CORE_ACC},        {WPAD_DPD_STANDARD, WPAD_FMT_CORE_ACC_DPD},
    {WPAD_DPD_DISABLE, WPAD_FMT_FREESTYLE_ACC},   {WPAD_DPD_BASIC, WPAD_FMT_FREESTYLE_ACC_DPD},
    {WPAD_DPD_DISABLE, WPAD_FMT_CLASSIC_ACC},     {WPAD_DPD_BASIC, WPAD_FMT_CLASSIC_ACC_DPD},
    {WPAD_DPD_DISABLE, WPAD_FMT_GUITAR},          {WPAD_DPD_BASIC, WPAD_FMT_GUITAR},
    {WPAD_DPD_DISABLE, WPAD_FMT_BALANCE_CHECKER}, {WPAD_DPD_DISABLE, WPAD_FMT_BALANCE_CHECKER},
    {WPAD_DPD_DISABLE, WPAD_FMT_TRAIN},           {WPAD_DPD_DISABLE, WPAD_FMT_TRAIN},
};

void KPADiSamplingCallback(s32 chan);
void KPADiConnectCallback(s32 chan, s32 result);
void KPADiControlDpdCallback(s32 chan, s32 result);
s32 KPADiRead(s32 chan, KPADStatus* samples, u32 count, s32* error, BOOL keepLast);

void KPADSetBtnRepeat(s32 chan, f32 delay, f32 pulse) {
    KPADControlBlock* kpad = &inside_kpads[chan];

    if (pulse) {
        kpad->repeatDelay = (u16)(s32)(delay * SAMPLE_RATE + 0.5f);
        kpad->repeatPulse = (u16)(s32)(pulse * SAMPLE_RATE + 0.5f);
    } else {
        kpad->repeatDelay = REPEAT_NEVER;
        kpad->repeatPulse = 0;
    }

    kpad->repeatTime = 0;
    kpad->repeatNext = kpad->repeatDelay;
    kpad->clRepeatTime = 0;
    kpad->clRepeatNext = kpad->repeatDelay;
}

void KPADSetPosParam(s32 chan, f32 playRadius, f32 sensitivity) {
    inside_kpads[chan].posRadius = playRadius;
    inside_kpads[chan].posSensitivity = sensitivity;
}

void KPADSetHoriParam(s32 chan, f32 playRadius, f32 sensitivity) {
    inside_kpads[chan].horizonRadius = playRadius;
    inside_kpads[chan].horizonSensitivity = sensitivity;
}

void KPADSetDistParam(s32 chan, f32 playRadius, f32 sensitivity) {
    inside_kpads[chan].distRadius = playRadius;
    inside_kpads[chan].distSensitivity = sensitivity;
}

void KPADSetAccParam(s32 chan, f32 playRadius, f32 sensitivity) {
    inside_kpads[chan].accRadius = playRadius;
    inside_kpads[chan].accSensitivity = sensitivity;
}

void reset_kpad(KPADControlBlock* kpad) {
    KPADSpot* spot;
    KPADStatus* status = &kpad->status;

    kpad->resetRequest = FALSE;

    kpad->frameMin.x = -1.0f + kp_err_outside_frame;
    kpad->frameMax.x = 1.0f - kp_err_outside_frame;
    kpad->frameMin.y = -ASPECT_RATIO + kp_err_outside_frame;
    kpad->frameMax.y = ASPECT_RATIO - kp_err_outside_frame;

    kpad->awaySpeedScale = 1.0f / kp_err_dist_speed;
    kpad->nearSpeedScale = -1.0f / kp_err_dist_speed;
    kpad->steadyRadiusSquared = kp_ah_circle_radius * kp_ah_circle_radius;
    kpad->minDist = kp_err_dist_min;
    kpad->distScale = sDistScale;

    status->hold = status->trig = status->release = 0;
    kpad->repeatTime = 0;
    kpad->repeatNext = kpad->repeatDelay;

    status->dpd_valid_fg = 0;
    kpad->trustedCount = 0;

    status->pos = status->vec = sZero;
    status->speed = 0.0f;

    status->horizon.x = kpad->accHorizon.x = kpad->barHorizon.x = 1.0f;
    status->horizon.y = kpad->accHorizon.y = kpad->barHorizon.y = 0.0f;
    status->hori_vec = sZero;
    status->hori_speed = 0.0f;

    status->acc_vertical.x = 1.0f;
    status->acc_vertical.y = 0.0f;

    status->dist = kpad->originDist;
    status->dist_vec = status->dist_speed = 0.0f;

    kpad->barDist = status->dist;
    kpad->barLength = kpad->trustedBarLength = kpad->distScale / kpad->barDist;
    kpad->barDirection = kpad->barHorizonOrigin;

    status->acc.x = status->acc.z = 0.0f;
    status->acc.y = -1.0f;
    status->acc_value = 1.0f;
    status->acc_speed = 0.0f;
    kpad->rawAcc = status->acc;

    kpad->steadyHorizon = kpad->accHorizon;
    kpad->steadyWait = kp_ah_circle_ct;

    kpad->validSpots = 0;

    spot = &kpad->spots[WPAD_DPD_MAX_OBJECTS - 1];
    do {
        spot->error = SPOT_MISSING;
    } while (--spot >= kpad->spots);

    spot = &kpad->bar[REGULAR_SPOTS - 1];
    do {
        spot->error = SPOT_MISSING;
    } while (--spot >= kpad->bar);

    kpad->ringCount = 0;
    kpad->extensionResetRequest = TRUE;
}

void KPADEnableAimingMode(s32 chan) {
    inside_kpads[chan].aimRequest = TRUE;
    inside_kpads[chan].aimEnabled = TRUE;
}

#define REPEAT_BUTTONS(buttons, time, next) \
    if ((buttons).trig != 0 || (buttons).release != 0) { \
        kpad->time = 0; \
        kpad->next = kpad->repeatDelay; \
        if ((buttons).trig && kpad->repeatPulse) { \
            (buttons).hold |= KPAD_BUTTON_REPEAT; \
        } \
    } else if ((buttons).hold != 0) { \
        kpad->time += count; \
        if (kpad->time >= REPEAT_NEVER) { \
            kpad->time -= REPEAT_NEVER; \
        } \
        if (kpad->time >= kpad->next) { \
            (buttons).hold |= KPAD_BUTTON_REPEAT; \
            kpad->next += kpad->repeatPulse; \
            if (kpad->time >= REPEAT_WRAP) { \
                kpad->time -= REPEAT_WRAP; \
                kpad->next -= REPEAT_WRAP; \
            } \
        } \
    }

void calc_button_repeat(KPADControlBlock* kpad, u32 device, u32 count) {
    KPADStatus* status = &kpad->status;
    KPADEXStatus* extension = &kpad->status.ex_status;

    REPEAT_BUTTONS(*status, repeatTime, repeatNext);

    if (HAS_CLASSIC_BUTTONS(device)) {
        REPEAT_BUTTONS(extension->cl, clRepeatTime, clRepeatNext);
    }
}

void read_kpad_button(KPADControlBlock* kpad, u32 device, u32 count, u32 core, u32 freestyle, u32 classic) {
    KPADStatus* status = &kpad->status;
    KPADEXStatus* extension = &kpad->status.ex_status;
    u32 before;
    u32 changed;

    before = status->hold & BUTTON_MASK;
    status->hold = core & (BUTTON_MASK & ~FS_BUTTON_MASK);
    if (device == WPAD_DEV_FREESTYLE) {
        status->hold |= (kpad->extensionResetRequest ? 0 : freestyle) & FS_BUTTON_MASK;
    }
    changed = status->hold ^ before;
    status->trig = changed & status->hold;
    status->release = changed & before;

    if (HAS_CLASSIC_BUTTONS(device)) {
        u32 buttons = kpad->extensionResetRequest ? 0 : classic;

        before = extension->cl.hold & BUTTON_MASK;
        extension->cl.hold = buttons & BUTTON_MASK;
        changed = extension->cl.hold ^ before;
        extension->cl.trig = changed & extension->cl.hold;
        extension->cl.release = changed & before;
    }

    calc_button_repeat(kpad, device, count);
}

// Moves one axis towards its new value
void calc_acc(KPADControlBlock* kpad, f32* acc, f32 target) {
    f32 factor;
    f32 change;

    change = target - *acc;

    if (kpad->accMode == KPAD_PLAY_MODE_LOOSE) {
        if (change < 0.0f) {
            factor = -change;
        } else {
            factor = change;
        }

        if (factor >= kpad->accRadius) {
            factor = 1.0f;
        } else {
            factor /= kpad->accRadius;
            factor *= factor;
            factor *= factor;
        }

        factor *= kpad->accSensitivity;
        *acc += factor * change;
    } else {
        if (change < -kpad->accRadius) {
            *acc += (change + kpad->accRadius) * kpad->accSensitivity;
        } else if (change > kpad->accRadius) {
            *acc += (change - kpad->accRadius) * kpad->accSensitivity;
        }
    }
}

// Finds how far the remote is rolled. The accelerometer only shows it while gravity is the strongest force
void calc_acc_horizon(KPADControlBlock* kpad) {
    f32 length;
    f32 dx;
    f32 dy;
    f32 x;
    f32 y;

    length = sqrt(kpad->rawAcc.x * kpad->rawAcc.x + kpad->rawAcc.y * kpad->rawAcc.y);
    if (length == 0.0f || length >= 2.0f) {
        return;
    }

    x = kpad->rawAcc.x / length;
    y = kpad->rawAcc.y / length;

    if (length > 1.0f) {
        length = 2.0f - length;
    }
    length *= length * kp_acc_horizon_pw;

    dx = kpad->accHorizonOrigin.x * x + kpad->accHorizonOrigin.y * y;
    dy = kpad->accHorizonOrigin.y * x - kpad->accHorizonOrigin.x * y;
    x = (dx - kpad->accHorizon.x) * length + kpad->accHorizon.x;
    y = (dy - kpad->accHorizon.y) * length + kpad->accHorizon.y;

    length = sqrt(x * x + y * y);
    if (length == 0.0f) {
        return;
    }

    kpad->accHorizon.x = x / length;
    kpad->accHorizon.y = y / length;

    kpad->steadyHorizon.x += (kpad->accHorizon.x - kpad->steadyHorizon.x) * kp_ah_circle_pw;
    kpad->steadyHorizon.y += (kpad->accHorizon.y - kpad->steadyHorizon.y) * kp_ah_circle_pw;

    dx = kpad->accHorizon.x - kpad->steadyHorizon.x;
    dy = kpad->accHorizon.y - kpad->steadyHorizon.y;
    if (dx * dx + dy * dy <= kpad->steadyRadiusSquared) {
        if (kpad->steadyWait) {
            kpad->steadyWait--;
        }
    } else {
        kpad->steadyWait = kp_ah_circle_ct;
    }
}

static void ClampTrigger(f32* trigger, s32 value, s32 min, s32 max) {
    if (value <= min) {
        *trigger = 0.0f;
    } else if (value >= max) {
        *trigger = 1.0f;
    } else {
        *trigger = (f32)(value - min) / (f32)(max - min);
    }
}

// Finds how far the remote points up or down
void calc_acc_vertical(KPADControlBlock* kpad) {
    KPADStatus* status = &kpad->status;
    f32 length;
    f32 flat;
    f32 x;
    f32 y;

    x = sqrt(flat = kpad->rawAcc.x * kpad->rawAcc.x + kpad->rawAcc.y * kpad->rawAcc.y);
    y = -kpad->rawAcc.z;
    length = sqrt(flat + y * y);
    if (length == 0.0f || length >= 2.0f) {
        return;
    }

    flat = x / length;
    y /= length;

    if (length > 1.0f) {
        length = 2.0f - length;
    }
    length *= length * kp_acc_horizon_pw;

    x = (flat - status->acc_vertical.x) * length + status->acc_vertical.x;
    y = (y - status->acc_vertical.y) * length + status->acc_vertical.y;

    length = sqrt(x * x + y * y);
    if (length == 0.0f) {
        return;
    }

    status->acc_vertical.x = x / length;
    status->acc_vertical.y = y / length;
}

static f32 ClampAcc(f32 acc, f32 max) {
    if (acc < 0.0f) {
        if (acc < -max) {
            return -max;
        }
    } else {
        if (acc > max) {
            return max;
        }
    }

    return acc;
}

void read_kpad_acc(KPADControlBlock* kpad, KPADUnifiedWpadStatus* raw) {
    KPADStatus* status = &kpad->status;
    Vec fsAcc;
    Vec change;

    switch (raw->fmt) {
        case WPAD_FMT_CORE_ACC:
        case WPAD_FMT_CORE_ACC_DPD:
        case WPAD_FMT_FREESTYLE_ACC:
        case WPAD_FMT_FREESTYLE_ACC_DPD:
        case WPAD_FMT_CLASSIC_ACC:
        case WPAD_FMT_CLASSIC_ACC_DPD:
        case WPAD_FMT_GUITAR:
            break;
        default:
            return;
    }

    kpad->rawAcc.x = ClampAcc((f32)(s32)-raw->u.core.accX * kpad->accScaleX, sCoreAccMax);
    kpad->rawAcc.y = ClampAcc((f32)(s32)-raw->u.core.accZ * kpad->accScaleZ, sCoreAccMax);
    kpad->rawAcc.z = ClampAcc((f32)(s32)raw->u.core.accY * kpad->accScaleY, sCoreAccMax);

    change = status->acc;

    calc_acc(kpad, &status->acc.x, kpad->rawAcc.x);
    calc_acc(kpad, &status->acc.y, kpad->rawAcc.y);
    calc_acc(kpad, &status->acc.z, kpad->rawAcc.z);
    status->acc_value =
        sqrt(status->acc.x * status->acc.x + status->acc.y * status->acc.y + status->acc.z * status->acc.z);

    change.x -= status->acc.x;
    change.y -= status->acc.y;
    change.z -= status->acc.z;
    status->acc_speed = sqrt(change.x * change.x + change.y * change.y + change.z * change.z);

    calc_acc_horizon(kpad);
    calc_acc_vertical(kpad);

    if (raw->u.fs.err != WPAD_ERR_NONE || raw->u.fs.dev != WPAD_DEV_FREESTYLE ||
        (raw->fmt != WPAD_FMT_FREESTYLE_ACC && raw->fmt != WPAD_FMT_FREESTYLE_ACC_DPD)) {
        return;
    }

    fsAcc.x = ClampAcc((f32)(s32)-raw->u.fs.fsAccX * kpad->fsAccScaleX, sFSAccMax);
    fsAcc.y = ClampAcc((f32)(s32)-raw->u.fs.fsAccZ * kpad->fsAccScaleZ, sFSAccMax);
    fsAcc.z = ClampAcc((f32)(s32)raw->u.fs.fsAccY * kpad->fsAccScaleY, sFSAccMax);

    if (kpad->fsTiltFix) {
        PSMTXMultVec(sFSTiltMtx, &fsAcc, &fsAcc);
    }

    change = status->ex_status.fs.acc;

    calc_acc(kpad, &status->ex_status.fs.acc.x, fsAcc.x);
    calc_acc(kpad, &status->ex_status.fs.acc.y, fsAcc.y);
    calc_acc(kpad, &status->ex_status.fs.acc.z, fsAcc.z);
    status->ex_status.fs.acc_value = sqrt(status->ex_status.fs.acc.x * status->ex_status.fs.acc.x +
                                          status->ex_status.fs.acc.y * status->ex_status.fs.acc.y +
                                          status->ex_status.fs.acc.z * status->ex_status.fs.acc.z);

    change.x -= status->ex_status.fs.acc.x;
    change.y -= status->ex_status.fs.acc.y;
    change.z -= status->ex_status.fs.acc.z;
    status->ex_status.fs.acc_speed = sqrt(change.x * change.x + change.y * change.y + change.z * change.z);
}

// Gets the roll of the line between two spots. Returns its distance to the camera
static f32 GetHorizon(KPADControlBlock* kpad, Vec2* left, Vec2* right, Vec2* horizon) {
    f32 scale;
    f32 length;
    f32 x;
    f32 y;

    x = right->x - left->x;
    y = right->y - left->y;
    length = sqrt(x * x + y * y);
    scale = 1.0f / length;
    x *= scale;
    y *= scale;

    horizon->x = kpad->barHorizonOrigin.x * x + kpad->barHorizonOrigin.y * y;
    horizon->y = kpad->barHorizonOrigin.y * x - kpad->barHorizonOrigin.x * y;

    return kpad->distScale * scale;
}

// Looks for the two spots that fit the roll of the accelerometer best
s8 select_2obj_first(KPADControlBlock* kpad) {
    KPADSpot* first;
    KPADSpot* second;
    KPADSpot* left;
    KPADSpot* right;
    Vec2 horizon;
    f32 value;
    f32 best = kp_err_first_inpr;

    first = kpad->spots;
    do {
        if (first->error != 0) {
            continue;
        }

        second = first + 1;
        do {
            if (second->error != 0) {
                continue;
            }

            value = GetHorizon(kpad, &first->center, &second->center, &horizon);
            if (value <= kpad->minDist || value >= kp_err_dist_max) {
                continue;
            }

            value = kpad->accHorizon.x * horizon.x + kpad->accHorizon.y * horizon.y;
            if (value < 0.0f) {
                if (-value > best) {
                    best = -value;
                    left = second;
                    right = first;
                }
            } else {
                if (value > best) {
                    best = value;
                    left = first;
                    right = second;
                }
            }
        } while (++second <= &kpad->spots[WPAD_DPD_MAX_OBJECTS - 1]);
    } while (++first < &kpad->spots[WPAD_DPD_MAX_OBJECTS - 1]);

    if (best == kp_err_first_inpr) {
        return 0;
    }

    kpad->bar[0] = *left;
    kpad->bar[1] = *right;
    return 2;
}

// Looks for the two spots that moved the least since the last sample
s8 select_2obj_continue(KPADControlBlock* kpad) {
    KPADSpot* first;
    KPADSpot* second;
    KPADSpot* left;
    KPADSpot* right;
    Vec2 direction;
    s32 swapped;
    f32 value;
    f32 cosine;
    f32 length;
    f32 x;
    f32 y;
    f32 best = 2.0f;

    first = kpad->spots;
    do {
        if (first->error != 0) {
            continue;
        }

        second = first + 1;
        do {
            if (second->error != 0) {
                continue;
            }

            x = second->center.x - first->center.x;
            y = second->center.y - first->center.y;
            length = sqrt(x * x + y * y);
            value = 1.0f / length;
            direction.x = x * value;
            direction.y = y * value;

            value *= kpad->distScale;
            if (value <= kpad->minDist || value >= kp_err_dist_max) {
                continue;
            }

            value -= kpad->barDist;
            if (value < 0.0f) {
                value *= kpad->nearSpeedScale;
            } else {
                value *= kpad->awaySpeedScale;
            }
            if (value >= 1.0f) {
                continue;
            }

            cosine = kpad->barDirection.x * direction.x + kpad->barDirection.y * direction.y;
            if (cosine < 0.0f) {
                cosine = -cosine;
                swapped = TRUE;
            } else {
                swapped = FALSE;
            }
            if (cosine <= kp_err_next_inpr) {
                continue;
            }

            cosine = (1.0f - cosine) / (1.0f - kp_err_next_inpr);
            value += cosine;
            if (value < best) {
                best = value;
                if (swapped) {
                    left = second;
                    right = first;
                } else {
                    left = first;
                    right = second;
                }
            }
        } while (++second <= &kpad->spots[WPAD_DPD_MAX_OBJECTS - 1]);
    } while (++first < &kpad->spots[WPAD_DPD_MAX_OBJECTS - 1]);

    if (best == 2.0f) {
        return 0;
    }

    kpad->bar[0] = *left;
    kpad->bar[1] = *right;
    return 2;
}

// With a single spot, the other end of the bar has to be outside of the image. That tells which end it is
s8 select_1obj_first(KPADControlBlock* kpad) {
    KPADSpot* spot;
    f32 x;
    f32 y;
    Vec2 left;
    Vec2 right;

    x = kpad->barHorizonOrigin.x * kpad->accHorizon.x + kpad->barHorizonOrigin.y * kpad->accHorizon.y;
    y = kpad->barHorizonOrigin.y * kpad->accHorizon.x - kpad->barHorizonOrigin.x * kpad->accHorizon.y;

    x *= kpad->trustedBarLength;
    y *= kpad->trustedBarLength;

    spot = kpad->spots;
    do {
        if (spot->error != 0) {
            continue;
        }

        left.x = spot->center.x - x;
        left.y = spot->center.y - y;
        right.x = spot->center.x + x;
        right.y = spot->center.y + y;

        if (left.x <= kpad->frameMin.x || left.x >= kpad->frameMax.x || left.y <= kpad->frameMin.y ||
            left.y >= kpad->frameMax.y) {
            if (right.x > kpad->frameMin.x && right.x < kpad->frameMax.x && right.y > kpad->frameMin.y &&
                right.y < kpad->frameMax.y) {
                kpad->bar[1] = *spot;
                kpad->bar[0].center = left;
                kpad->bar[0].error = 0;
                kpad->bar[0].state = SPOT_GUESSED;
                return -1;
            }
        } else {
            if (right.x <= kpad->frameMin.x || right.x >= kpad->frameMax.x || right.y <= kpad->frameMin.y ||
                right.y >= kpad->frameMax.y) {
                kpad->bar[0] = *spot;
                kpad->bar[1].center = right;
                kpad->bar[1].error = 0;
                kpad->bar[1].state = SPOT_GUESSED;
                return -1;
            }
        }
    } while (++spot < &kpad->spots[WPAD_DPD_MAX_OBJECTS]);

    return 0;
}

// Follows the spot that is closest to an end of the bar in the last sample, and guesses the other end
s8 select_1obj_continue(KPADControlBlock* kpad) {
    KPADSpot* end;
    KPADSpot* spot;
    KPADSpot* bestEnd;
    KPADSpot* bestSpot;
    f32 distance;
    f32 x;
    f32 y;
    f32 best = kp_err_near_pos * kp_err_near_pos;

    end = kpad->bar;
    do {
        if (end->error != 0) {
            continue;
        }
        if (end->state != SPOT_SEEN) {
            continue;
        }

        spot = kpad->spots;
        do {
            if (spot->error != 0) {
                continue;
            }

            x = end->center.x - spot->center.x;
            y = end->center.y - spot->center.y;
            distance = x * x + y * y;
            if (distance < best) {
                best = distance;
                bestEnd = end;
                bestSpot = spot;
            }
        } while (++spot < &kpad->spots[WPAD_DPD_MAX_OBJECTS]);
    } while (++end < &kpad->bar[REGULAR_SPOTS]);

    if (best == kp_err_near_pos * kp_err_near_pos) {
        return 0;
    }

    *bestEnd = *bestSpot;
    kpad->barDirection.x =
        kpad->barHorizonOrigin.x * kpad->accHorizon.x + kpad->barHorizonOrigin.y * kpad->accHorizon.y;
    kpad->barDirection.y =
        kpad->barHorizonOrigin.y * kpad->accHorizon.x - kpad->barHorizonOrigin.x * kpad->accHorizon.y;

    x = kpad->barLength * kpad->barDirection.x;
    y = kpad->barLength * kpad->barDirection.y;
    if (bestEnd == &kpad->bar[0]) {
        kpad->bar[1].center.x = bestEnd->center.x + x;
        kpad->bar[1].center.y = bestEnd->center.y + y;
        kpad->bar[1].error = 0;
        kpad->bar[1].state = SPOT_GUESSED;
    } else {
        kpad->bar[0].center.x = bestEnd->center.x - x;
        kpad->bar[0].center.y = bestEnd->center.y - y;
        kpad->bar[0].error = 0;
        kpad->bar[0].state = SPOT_GUESSED;
    }

    if (kpad->status.dpd_valid_fg < 0) {
        return -1;
    } else {
        return 1;
    }
}

// Updates the roll, the distance and the position of the pointer from the two ends of the sensor bar
void calc_dpd_variable(KPADControlBlock* kpad, s8 valid) {
    KPADStatus* status = &kpad->status;
    f32 a;
    f32 b;
    f32 dist;
    Vec2 target;
    Vec2 change;

    if (valid == 0) {
        status->dpd_valid_fg = 0;
        return;
    }

    target.x = kpad->barHorizonOrigin.x * kpad->barDirection.x + kpad->barHorizonOrigin.y * kpad->barDirection.y;
    target.y = kpad->barHorizonOrigin.y * kpad->barDirection.x - kpad->barHorizonOrigin.x * kpad->barDirection.y;

    if (status->dpd_valid_fg == 0) {
        status->horizon = target;
        status->hori_vec = sZero;
        status->hori_speed = 0.0f;
    } else {
        change.x = target.x - status->horizon.x;
        change.y = target.y - status->horizon.y;
        a = sqrt(change.x * change.x + change.y * change.y);

        if (kpad->horizonMode == KPAD_PLAY_MODE_LOOSE) {
            if (a >= kpad->horizonRadius) {
                b = 1.0f;
            } else {
                b = a / kpad->horizonRadius;
                b *= b;
                b *= b;
            }
            b *= kpad->horizonSensitivity;

            change.x = b * change.x + status->horizon.x;
            change.y = b * change.y + status->horizon.y;
            a = sqrt(change.x * change.x + change.y * change.y);
            change.x /= a;
            change.y /= a;

            status->hori_vec.x = change.x - status->horizon.x;
            status->hori_vec.y = change.y - status->horizon.y;
            status->hori_speed =
                sqrt(status->hori_vec.x * status->hori_vec.x + status->hori_vec.y * status->hori_vec.y);
            status->horizon = change;
        } else {
            if (a > kpad->horizonRadius) {
                a = (a - kpad->horizonRadius) / a * kpad->horizonSensitivity;
                change.x = change.x * a + status->horizon.x;
                change.y = change.y * a + status->horizon.y;
                a = sqrt(change.x * change.x + change.y * change.y);
                change.x /= a;
                change.y /= a;

                status->hori_vec.x = change.x - status->horizon.x;
                status->hori_vec.y = change.y - status->horizon.y;
                status->hori_speed =
                    sqrt(status->hori_vec.x * status->hori_vec.x + status->hori_vec.y * status->hori_vec.y);
                status->horizon = change;
            } else {
                status->hori_vec = sZero;
                status->hori_speed = 0.0f;
            }
        }
    }

    dist = kpad->distScale / kpad->barLength;

    if (status->dpd_valid_fg == 0) {
        status->dist = dist;
        status->dist_vec = 0.0f;
        status->dist_speed = 0.0f;
    } else {
        b = dist - status->dist;
        if (b < 0.0f) {
            a = -b;
        } else {
            a = b;
        }

        if (kpad->distMode == KPAD_PLAY_MODE_LOOSE) {
            if (a >= kpad->distRadius) {
                a = 1.0f;
            } else {
                a /= kpad->distRadius;
                a *= a;
                a *= a;
            }
            a *= kpad->distSensitivity;

            status->dist_vec = a * b;
            if (status->dist_vec < 0.0f) {
                status->dist_speed = -status->dist_vec;
            } else {
                status->dist_speed = status->dist_vec;
            }
            status->dist += status->dist_vec;
        } else {
            if (a > kpad->distRadius) {
                a = (a - kpad->distRadius) / a * kpad->distSensitivity;
                status->dist_vec = a * b;
                if (status->dist_vec < 0.0f) {
                    status->dist_speed = -status->dist_vec;
                } else {
                    status->dist_speed = status->dist_vec;
                }
                status->dist += status->dist_vec;
            } else {
                status->dist_vec = 0.0f;
                status->dist_speed = 0.0f;
            }
        }
    }

    target.x = (kpad->bar[0].center.x + kpad->bar[1].center.x) * 0.5f;
    target.y = (kpad->bar[0].center.y + kpad->bar[1].center.y) * 0.5f;

    // Undo the roll
    a = kpad->barDirection.x * kpad->barHorizonOrigin.x + kpad->barDirection.y * kpad->barHorizonOrigin.y;
    b = -kpad->barDirection.y * kpad->barHorizonOrigin.x + kpad->barDirection.x * kpad->barHorizonOrigin.y;
    change.x = a * target.x - b * target.y;
    change.y = b * target.x + a * target.y;

    change.x = (kpad->centerOrigin.x - change.x) * kpad->posScale;
    change.y = (kpad->centerOrigin.y - change.y) * kpad->posScale;

    target.x = -kpad->accHorizonOrigin.y * change.x + kpad->accHorizonOrigin.x * change.y;
    target.y = -kpad->accHorizonOrigin.x * change.x - kpad->accHorizonOrigin.y * change.y;

    if (status->dpd_valid_fg == 0) {
        status->pos = target;
        status->vec = sZero;
        status->speed = 0.0f;
    } else {
        change.x = target.x - status->pos.x;
        change.y = target.y - status->pos.y;
        a = sqrt(change.x * change.x + change.y * change.y);

        if (kpad->posMode == KPAD_PLAY_MODE_LOOSE) {
            if (a >= kpad->posRadius) {
                b = 1.0f;
            } else {
                b = a / kpad->posRadius;
                b *= b;
                b *= b;
            }
            b *= kpad->posSensitivity;

            status->vec.x = b * change.x;
            status->vec.y = b * change.y;
            status->speed = sqrt(status->vec.x * status->vec.x + status->vec.y * status->vec.y);
            status->pos.x += status->vec.x;
            status->pos.y += status->vec.y;
        } else {
            if (a > kpad->posRadius) {
                a = (a - kpad->posRadius) / a * kpad->posSensitivity;
                status->vec.x = a * change.x;
                status->vec.y = a * change.y;
                status->speed = sqrt(status->vec.x * status->vec.x + status->vec.y * status->vec.y);
                status->pos.x += status->vec.x;
                status->pos.y += status->vec.y;
            } else {
                status->vec = sZero;
                status->speed = 0.0f;
            }
        }
    }

    status->dpd_valid_fg = valid;
}

static void MeasureBar(KPADControlBlock* kpad) {
    f32 length;
    f32 scale;
    f32 x;
    f32 y;

    x = kpad->bar[1].center.x - kpad->bar[0].center.x;
    y = kpad->bar[1].center.y - kpad->bar[0].center.y;
    length = sqrt(x * x + y * y);
    kpad->barLength = length;

    scale = 1.0f / length;
    kpad->barDist = kpad->distScale * scale;

    x *= scale;
    y *= scale;
    kpad->barDirection.x = x;
    kpad->barDirection.y = y;

    kpad->barHorizon.x = kpad->barHorizonOrigin.x * x + kpad->barHorizonOrigin.y * y;
    kpad->barHorizon.y = kpad->barHorizonOrigin.y * x - kpad->barHorizonOrigin.x * y;
}

// Scales the camera image to -1..1 horizontally
static void ReadSpots(KPADControlBlock* kpad, DPDObject* object) {
    KPADSpot* spot;

    spot = &kpad->spots[WPAD_DPD_MAX_OBJECTS - 1];
    do {
        if (object->size) {
            spot->center.x = (f32)(s32)object->x * SPOT_SCALE - SPOT_CENTER_X;
            spot->center.y = (f32)(s32)object->y * SPOT_SCALE - SPOT_CENTER_Y;
            spot->error = 0;
            spot->state = SPOT_SEEN;
        } else {
            spot->error = SPOT_MISSING;
        }

        object--;
    } while (--spot >= kpad->spots);
}

static void MarkOutside(KPADControlBlock* kpad, KPADSpot* spots) {
    KPADSpot* spot = &spots[WPAD_DPD_MAX_OBJECTS - 1];

    do {
        if (spot->error < 0) {
            continue;
        }

        if (spot->center.x <= kpad->frameMin.x || spot->center.x >= kpad->frameMax.x ||
            spot->center.y <= kpad->frameMin.y || spot->center.y >= kpad->frameMax.y) {
            spot->error |= SPOT_OUTSIDE;
        }
    } while (--spot >= spots);
}

static void MarkDuplicates(KPADSpot* spots) {
    KPADSpot* first;
    KPADSpot* second;

    first = spots;
    do {
        if (first->error != 0) {
            continue;
        }

        second = first + 1;
        do {
            if (second->error != 0) {
                continue;
            }

            if (first->center.x == second->center.x && first->center.y == second->center.y) {
                second->error |= SPOT_DUPLICATE;
            }
        } while (++second <= &spots[WPAD_DPD_MAX_OBJECTS - 1]);
    } while (++first < &spots[WPAD_DPD_MAX_OBJECTS - 1]);
}

void read_kpad_dpd(KPADControlBlock* kpad, KPADUnifiedWpadStatus* raw) {
    KPADStatus* status = &kpad->status;
    KPADSpot* spot;
    s8 valid;

    if (raw->fmt == WPAD_FMT_CORE_ACC_DPD || raw->fmt == WPAD_FMT_FREESTYLE_ACC_DPD ||
        raw->fmt == WPAD_FMT_CLASSIC_ACC_DPD || (raw->fmt == WPAD_FMT_GUITAR && kpad->dpdEnabled)) {
        ReadSpots(kpad, &raw->u.core.obj[WPAD_DPD_MAX_OBJECTS - 1]);
    } else {
        spot = &kpad->spots[WPAD_DPD_MAX_OBJECTS - 1];
        do {
            spot->error = SPOT_MISSING;
        } while (--spot >= kpad->spots);
    }

    MarkOutside(kpad, kpad->spots);
    MarkDuplicates(kpad->spots);

    kpad->validSpots = 0;
    spot = &kpad->spots[WPAD_DPD_MAX_OBJECTS - 1];
    do {
        if (spot->error == 0) {
            kpad->validSpots++;
        }
    } while (--spot >= kpad->spots);

    // The roll is not known when the remote points straight up or down
    if (status->acc_vertical.x <= kp_err_up_inpr) {
        goto lost;
    }

    if (status->dpd_valid_fg == 2 || status->dpd_valid_fg == -2) {
        if (kpad->validSpots >= 2) {
            valid = select_2obj_continue(kpad);
            if (valid) {
                goto found;
            }
        }
        if (kpad->validSpots >= 1) {
            valid = select_1obj_continue(kpad);
            if (valid) {
                goto found;
            }
        }
    } else if (status->dpd_valid_fg == 1 || status->dpd_valid_fg == -1) {
        if (kpad->validSpots >= 2) {
            valid = select_2obj_first(kpad);
            if (valid) {
                goto found;
            }
        }
        if (kpad->validSpots >= 1) {
            valid = select_1obj_continue(kpad);
            if (valid) {
                goto found;
            }
        }
    } else {
        if (kpad->validSpots >= 2) {
            valid = select_2obj_first(kpad);
            if (valid) {
                goto found;
            }
        }
        if (kpad->validSpots == 1) {
            valid = select_1obj_first(kpad);
            if (valid) {
                goto found;
            }
        }
    }

lost:
    valid = 0;

found:
    if (valid) {
        MeasureBar(kpad);

        // The spots are something else when they do not agree with a steady accelerometer
        if (kpad->steadyWait == 0) {
            if (kpad->barHorizon.x * kpad->accHorizon.x + kpad->barHorizon.y * kpad->accHorizon.y <=
                kp_err_acc_inpr) {
                valid = 0;
                kpad->bar[0].error = kpad->bar[1].error = 1;
            }
        }

        if (status->dpd_valid_fg == 2 && valid == 2) {
            if (kpad->trustedCount == TRUSTED_SAMPLES) {
                kpad->trustedBarLength = kpad->barLength;
            } else {
                kpad->trustedCount++;
            }
        } else {
            kpad->trustedCount = 0;
        }
    } else {
        kpad->trustedCount = 0;
    }

    calc_dpd_variable(kpad, valid);
}

void clamp_stick_circle(Vec2* stick, s32 x, s32 y, s32 min, s32 max) {
    f32 length;
    f32 fx = (f32)x;
    f32 fy = (f32)y;
    f32 fmin = (f32)min;
    f32 fmax = (f32)max;

    length = sqrt(fx * fx + fy * fy);

    if (length <= fmin) {
        stick->x = stick->y = 0.0f;
    } else if (length >= fmax) {
        stick->x = fx / length;
        stick->y = fy / length;
    } else {
        length = (length - fmin) / (fmax - fmin) / length;
        stick->x = fx * length;
        stick->y = fy * length;
    }
}

void clamp_stick_cross(Vec2* stick, s32 x, s32 y, s32 min, s32 max) {
    f32 length;

    if (x < 0) {
        ClampTrigger(&stick->x, -x, min, max);
        stick->x = -stick->x;
    } else {
        ClampTrigger(&stick->x, x, min, max);
    }

    if (y < 0) {
        ClampTrigger(&stick->y, -y, min, max);
        stick->y = -stick->y;
    } else {
        ClampTrigger(&stick->y, y, min, max);
    }

    length = stick->x * stick->x + stick->y * stick->y;
    if (length > 1.0f) {
        length = sqrt(length);
        stick->x /= length;
        stick->y /= length;
    }
}

static inline void ResetBoardWeights(void) {
    s32 i;

    sBoardState = BOARD_START;
    sBoardSampleCount = 0;
    sBoardWeighing = FALSE;
    for (i = 0; i < BOARD_SENSORS; i++) {
        sBoardAverage[i] = 0.0;
        sBoardWeights[i] = 0.0;
    }
}

static inline void ResetClassic(KPADControlBlock* kpad, KPADEXStatus* extension) {
    if (kpad->extensionResetRequest) {
        kpad->extensionResetRequest = FALSE;
        extension->cl.lstick = sZero;
        extension->cl.rstick = sZero;
        extension->cl.ltrigger = extension->cl.rtrigger = 0.0f;
        extension->cl.hold = extension->cl.trig = extension->cl.release = 0;
        kpad->clRepeatTime = 0;
        kpad->clRepeatNext = kpad->repeatDelay;
    }
}

void read_kpad_stick(KPADControlBlock* kpad, KPADUnifiedWpadStatus* raw) {
    StickClamp clamp = clamp_stick_circle;
    KPADEXStatus* extension = &kpad->status.ex_status;
    s32 i;

    if (kp_stick_clamp_cross != FALSE) {
        clamp = clamp_stick_cross;
    }

    if (raw->u.core.dev == WPAD_DEV_FREESTYLE && raw->fmt >= WPAD_FMT_FREESTYLE &&
        raw->fmt <= WPAD_FMT_FREESTYLE_ACC_DPD) {
        if (kpad->extensionResetRequest) {
            kpad->extensionResetRequest = FALSE;
            extension->fs.stick = sZero;
            extension->fs.acc.x = extension->fs.acc.z = 0.0f;
            extension->fs.acc.y = -1.0f;
            extension->fs.acc_value = 1.0f;
            extension->fs.acc_speed = 0.0f;
        }
        clamp(&extension->fs.stick, raw->u.fs.fsStickX, raw->u.fs.fsStickY, sFSStickMin, sFSStickMax);
    } else if (raw->u.core.dev == WPAD_DEV_CLASSIC && raw->fmt >= WPAD_FMT_CLASSIC &&
               raw->fmt <= WPAD_FMT_CLASSIC_ACC_DPD) {
        ResetClassic(kpad, extension);
        clamp(&extension->cl.lstick, raw->u.cl.clLStickX, raw->u.cl.clLStickY, sCLStickMin, sCLStickMax);
        clamp(&extension->cl.rstick, raw->u.cl.clRStickX, raw->u.cl.clRStickY, sCLStickMin, sCLStickMax);
        ClampTrigger(&extension->cl.ltrigger, raw->u.cl.clTriggerL, sCLTriggerMin, sCLTriggerMax);
        ClampTrigger(&extension->cl.rtrigger, raw->u.cl.clTriggerR, sCLTriggerMin, sCLTriggerMax);
    } else if (raw->u.core.dev == WPAD_DEV_GUITAR && raw->fmt == WPAD_FMT_GUITAR) {
        ResetClassic(kpad, extension);
        clamp(&extension->cl.lstick, raw->u.cl.clLStickX, raw->u.cl.clLStickY, sCLStickMin, sCLStickMax);
        ClampTrigger(&extension->cl.rstick.x, raw->u.cl.clRStickX, sGTRStickMin, sGTRStickMax);
        ClampTrigger(&extension->cl.rstick.y, raw->u.cl.clRStickY, sGTRStickMin, sGTRStickMax);
        ClampTrigger(&extension->cl.ltrigger, raw->u.cl.clTriggerL, sTRTriggerMin, sTRTriggerMax);
        ClampTrigger(&extension->cl.rtrigger, raw->u.cl.clTriggerR, sTRTriggerMin, sTRTriggerMax);
    } else if (raw->u.core.dev == WPAD_DEV_TRAIN && raw->fmt == WPAD_FMT_TRAIN) {
        ResetClassic(kpad, extension);
        extension->cl.lstick.x = extension->cl.lstick.y = 0.0f;
        extension->cl.rstick.x = extension->cl.rstick.y = 0.0f;
        ClampTrigger(&extension->cl.ltrigger, raw->u.tr.brake, sTRTriggerMin, sTRTriggerMax);
        ClampTrigger(&extension->cl.rtrigger, raw->u.tr.mascon, sTRTriggerMin, sTRTriggerMax);
    } else if (raw->u.core.dev == WPAD_DEV_BALANCE_CHECKER && raw->fmt == WPAD_FMT_BALANCE_CHECKER) {
        if (kpad->extensionResetRequest) {
            kpad->extensionResetRequest = FALSE;
            ResetBoardWeights();
        }

        if (WBCGetBatteryLevel(raw->u.bl.battery) == 0) {
            extension->bl.weight_err = BOARD_ERR_BATTERY;
        } else if (sBoardState < BOARD_READY) {
            extension->bl.weight_err = BOARD_ERR_NOT_READY;
        } else if (BOARD_TEMP_IS_BAD(raw->u.bl.temp)) {
            extension->bl.weight_err = BOARD_ERR_TEMP;
        } else {
            extension->bl.weight_err = WBCRead(&raw->u.bl, extension->bl.weight, BOARD_SENSORS);

            if (extension->bl.weight_err >= 0) {
                for (i = 0; i < BOARD_SENSORS; i++) {
                    sBoardWeights[i] =
                        (sBoardSamples * sBoardWeights[i] + extension->bl.weight[i]) / (1.0f + sBoardSamples);
                }

                if (sBoardWeighing) {
                    sBoardSampleCount++;
                    for (i = 0; i < BOARD_SENSORS; i++) {
                        sBoardAverage[i] = ((sBoardSampleCount - 1) * sBoardAverage[i] + extension->bl.weight[i]) /
                                           sBoardSampleCount;
                    }

                    if (sBoardSampleCount == sBoardSamples) {
                        sBoardWeighing = FALSE;
                        extension->bl.weight_err =
                            WBCGetTGCWeight(sBoardAverage[0] + sBoardAverage[1] + sBoardAverage[2] + sBoardAverage[3],
                                            &sBoardTGCWeight, &raw->u.bl);
                        if (sBoardTGCWeight < -0.5) {
                            extension->bl.weight_err = BOARD_ERR_NEGATIVE;
                        }
                    }
                }
            }

            for (i = 0; i < BOARD_SENSORS; i++) {
                extension->bl.weight_ave[i] = sBoardWeights[i];
            }
            extension->bl.tgc_weight = sBoardTGCWeight;
            extension->bl.tgc_weight_err = sBoardWeighing;
        }
    }
}

static KPADUnifiedWpadStatus* GetRingSample(KPADControlBlock* kpad, s32 index) {
    return index >= RING_SAMPLES ? &kpad->extraRing[index - RING_SAMPLES] : &kpad->ring[index];
}

s32 KPADRead(s32 chan, KPADStatus* samples, u32 count) {
    return KPADiRead(chan, samples, count, NULL, FALSE);
}

#define UPDATE_DEVICE() \
    if (kpad->status.dev_type != raw->u.core.dev) { \
        kpad->status.dev_type = raw->u.core.dev; \
        kpad->extensionResetRequest = TRUE; \
    }

#define READ_EXTENSION_BUTTONS() \
    if (device == WPAD_DEV_FREESTYLE) { \
        fsButtons = raw->u.fs.button; \
        clButtons = 0; \
    } else if (HAS_CLASSIC_BUTTONS(device)) { \
        fsButtons = 0; \
        clButtons = raw->u.cl.clButton; \
    } else { \
        fsButtons = clButtons = 0; \
    }

// Buttons that no sample had stay as they were
#define KEEP_BUTTONS() \
    if (coreButtons == NO_BUTTONS) { \
        coreButtons = kpad->status.hold & CORE_BUTTON_MASK; \
    } \
    if (fsButtons == NO_BUTTONS) { \
        fsButtons = kpad->status.hold; \
    } \
    if (clButtons == NO_BUTTONS) { \
        clButtons = kpad->status.ex_status.cl.hold; \
    }

#define READ_MOTION() \
    switch (raw->u.core.err) { \
        case WPAD_ERR_NONE: \
            read_kpad_stick(kpad, raw); \
        case WPAD_ERR_CORRUPTED: \
            read_kpad_acc(kpad, raw); \
            read_kpad_dpd(kpad, raw); \
            break; \
        default: \
            if (!keepLast) { \
                kpad->status.dpd_valid_fg = 0; \
            } \
            break; \
    }

// The raw samples are copied to the buffer of the caller first, and then converted in place
s32 KPADiRead(s32 chan, KPADStatus* samples, u32 count, s32* error, BOOL keepLast) {
    KPADSample* sample = (KPADSample*)samples;
    KPADSample* buttonSample;
    KPADStatus last;
    KPADControlBlock* kpad = &inside_kpads[chan];
    KPADUnifiedWpadStatus* raw;
    s32 result = KPAD_READ_ERR_NONE;
    s32 index;
    s32 left;
    u32 read = 0;
    u32 available;
    BOOL enabled;
    BOOL corrupted;
    BOOL deviceChanged;
    u32 coreButtons;
    u32 fsButtons;
    u32 clButtons;
    u32 device;

    if (!sInitialized) {
        result = KPAD_READ_ERR_NOT_INITIALIZED;
        goto finish;
    }

    if (WPADGetStatus() != WPAD_STATE_SETUP) {
        result = KPAD_READ_ERR_NOT_READY;
        goto finish;
    }

    enabled = OSDisableInterrupts();
    if (kpad->locked) {
        OSRestoreInterrupts(enabled);
        result = KPAD_READ_ERR_LOCKED;
        goto finish;
    }
    kpad->locked = TRUE;

    if (WPADProbe(chan, NULL) == WPAD_ERR_NO_CONTROLLER) {
        reset_kpad(kpad);
        if (kpad->dpdCallback && kpad->dpdStartReported && !kpad->dpdDoneReported) {
            KPADiControlDpdCallback(chan, WPAD_ERR_NONE);
        }
        kpad->locked = FALSE;
        OSRestoreInterrupts(enabled);
        result = KPAD_READ_ERR_NO_CONTROLLER;
        goto finish;
    }
    OSRestoreInterrupts(enabled);

    if (kpad->resetRequest) {
        kpad->status.wpad_err = WPAD_ERR_INVALID;
        reset_kpad(kpad);
    }

    last = *samples;
    if (kpad->ringCount <= 1 || !samples || !count) {
        goto unlock;
    }

    enabled = OSDisableInterrupts();
    available = kpad->ringCount;
    if (available > count) {
        available = count;
    }

    // From the newest sample to the oldest one, mark the ones that cannot be trusted
    left = available;
    corrupted = FALSE;
    deviceChanged = FALSE;
    index = kpad->ringIndex - 1;
    if (index < 0) {
        index += RING_SAMPLES + kpad->extraRingSize;
    }
    raw = GetRingSample(kpad, index);
    do {
        if (corrupted) {
            if (raw->u.core.err == WPAD_ERR_NONE) {
                raw->u.core.err = WPAD_ERR_CORRUPTED;
                corrupted = FALSE;
            } else if (raw->u.core.err == WPAD_ERR_BUSY) {
                corrupted = FALSE;
            }
        } else if (raw->u.core.err == WPAD_ERR_CORRUPTED) {
            corrupted = TRUE;
        }

        if (kpad->status.dev_type != raw->u.core.dev) {
            deviceChanged = TRUE;
        }
        if (deviceChanged) {
            raw->u.core.err = WPAD_ERR_INVALID;
        }

        if (--index < 0) {
            index += RING_SAMPLES + kpad->extraRingSize;
        }
        raw = GetRingSample(kpad, index);
    } while (--left > 0);

    // The newest sample stays in the ring, because the next one can still show that it is corrupted
    read = 1;
    kpad->ringCount = 1;
    if (available > 1) {
        read = available - 1;
    }

    left = read;
    sample += read;
    index = kpad->ringIndex - read - 1;
    if (index < 0) {
        index += RING_SAMPLES + kpad->extraRingSize;
    }
    do {
        sample[-1].raw = *GetRingSample(kpad, index);
        sample--;
        if (++index >= RING_SAMPLES + kpad->extraRingSize) {
            index = 0;
        }
    } while (--left > 0);
    OSRestoreInterrupts(enabled);

    left = read;
    sample = (KPADSample*)samples + left;
    buttonSample = sample;

    if (kpad->buttonMode == BUTTONS_PER_SAMPLE) {
        do {
            buttonSample--;
            raw = &buttonSample->raw;
            UPDATE_DEVICE();
            kpad->status.wpad_err = raw->u.core.err;
            coreButtons = fsButtons = clButtons = NO_BUTTONS;
            kpad->status.data_format = raw->fmt;
            device = kpad->status.dev_type;

            switch (raw->u.core.err) {
                case WPAD_ERR_NONE:
                    READ_EXTENSION_BUTTONS();
                    coreButtons = raw->u.core.button & CORE_BUTTON_MASK;
                    break;
                case WPAD_ERR_CORRUPTED:
                    fsButtons = clButtons = 0;
                    // fallthrough
                case WPAD_ERR_BUSY:
                    coreButtons = raw->u.core.button & CORE_BUTTON_MASK;
                    break;
            }

            KEEP_BUTTONS();
            read_kpad_button(kpad, device, 1, coreButtons, fsButtons, clButtons);
            READ_MOTION();
            buttonSample->status = kpad->status;
        } while (--left > 0);
    } else {
        coreButtons = fsButtons = clButtons = NO_BUTTONS;
        do {
            buttonSample--;
            raw = &buttonSample->raw;
            UPDATE_DEVICE();
            device = raw->u.core.dev;

            switch (raw->u.core.err) {
                case WPAD_ERR_NONE:
                    READ_EXTENSION_BUTTONS();
                    // fallthrough
                case WPAD_ERR_CORRUPTED:
                case WPAD_ERR_BUSY:
                    coreButtons = raw->u.core.button & CORE_BUTTON_MASK;
                    break;
            }
        } while (--left > 0);

        KEEP_BUTTONS();
        read_kpad_button(kpad, device, read, coreButtons, fsButtons, clButtons);

        left = read;
        do {
            sample--;
            raw = &sample->raw;
            kpad->status.wpad_err = raw->u.core.err;
            kpad->status.data_format = raw->fmt;
            READ_MOTION();
            sample->status = kpad->status;
        } while (--left > 0);
    }

unlock:
    kpad->locked = FALSE;

finish:
    if (!read) {
        if (!result) {
            if (keepLast) {
                *samples = last;
            }
            result = KPAD_READ_ERR_NO_DATA;
        } else if (result == KPAD_READ_ERR_NO_CONTROLLER && keepLast) {
            samples->dev_type = WPAD_DEV_NOT_FOUND;
            samples->data_format = WPAD_FMT_CORE;
            samples->wpad_err = WPAD_ERR_NO_CONTROLLER;
        }
    }

    if (error) {
        *error = result;
    }

    return read;
}

void KPADSetObjInterval(f32 interval) {
    BOOL enabled = OSDisableInterrupts();

    kp_obj_interval = interval;
    kp_err_dist_min = interval / VIEW_SCALE;
    sDistScale = interval / VIEW_SCALE;
    OSRestoreInterrupts(enabled);
}

// The pointer has to reach the edges of the screen before the camera loses the sensor bar
static void UpdatePosScale(KPADControlBlock* kpad) {
    f32 diagonal;
    f32 x;
    f32 y;

    x = 1.0f;
    y = ASPECT_RATIO;
    diagonal = sqrt(x * x + y * y);

    if (kpad->centerOrigin.x < 0.0f) {
        x += kpad->centerOrigin.x;
    } else {
        x -= kpad->centerOrigin.x;
    }

    if (kpad->centerOrigin.y < 0.0f) {
        y += kpad->centerOrigin.y;
    } else {
        y -= kpad->centerOrigin.y;
    }

    kpad->posScale = diagonal / ((x < y) ? x : y);
}

void KPADReset(void) {
    s32 chan;

    KPADSetObjInterval(kp_obj_interval);

    chan = WPAD_MAX_CONTROLLERS - 1;
    do {
        if (WPADGetStatus() == WPAD_STATE_SETUP) {
            WPADControlMotor(chan, WPAD_MOTOR_STOP);
        }
        inside_kpads[chan].resetRequest = TRUE;
    } while (--chan >= 0);
}

void KPADInit(void) {
    KPADInitEx(NULL, 0);
}

#define RESET_BOARD_SENSOR(i) \
    sBoardAverage[i] = 0.0; \
    sBoardWeights[i] = 0.0

#define RESET_BOARD() \
    sBoardBusy = FALSE; \
    sBoardEnabled = FALSE; \
    sBoardCalibrated = FALSE; \
    sBoardState = BOARD_START; \
    sBoardSampleCount = 0; \
    sBoardWeighing = FALSE; \
    RESET_BOARD_SENSOR(0); \
    RESET_BOARD_SENSOR(1); \
    RESET_BOARD_SENSOR(2); \
    RESET_BOARD_SENSOR(3)

#define CLEAR_RING() \
    for (i = 0; i < RING_SAMPLES; ++i) { \
        kpad->ring[i].u.core.err = WPAD_ERR_NO_CONTROLLER; \
    } \
    for (i = 0; i < kpad->extraRingSize; ++i) { \
        kpad->extraRing[i].u.core.err = WPAD_ERR_NO_CONTROLLER; \
    }

void KPADInitEx(KPADUnifiedWpadStatus* buffer, u32 count) {
    s32 chan;
    KPADControlBlock* kpad;
    u32 i;

    if (sInitialized) {
        return;
    }

    WPADInit();
    memset(inside_kpads, 0, sizeof(inside_kpads));
    kp_err_dist_max = 1.0f + (f32)WPADGetDpdSensitivity();

    chan = 0;
    do {
        kpad = &inside_kpads[chan];
        kpad->connectCallback = WPADSetConnectCallback(chan, KPADiConnectCallback);
        kpad->samplingCallback = WPADSetSamplingCallback(chan, KPADiSamplingCallback);
        kpad->dpdEnabled = FALSE;
        RESET_BOARD();
        kpad->dpdWanted = TRUE;
        kpad->dpdFormat = WPADGetDpdFormat(chan);
        kpad->status.dev_type = WPAD_DEV_NOT_FOUND;
        kpad->status.data_format = WPAD_FMT_CORE;

        kpad->originDist = sDefaultDist;
        kpad->accHorizonOrigin = sDefaultAccHorizon;
        kpad->barHorizonOrigin = sDefaultBarHorizon;
        kpad->centerOrigin = sDefaultCenter;
        UpdatePosScale(kpad);

        kpad->posRadius = kpad->horizonRadius = kpad->distRadius = kpad->accRadius = 0.0f;
        kpad->posSensitivity = kpad->horizonSensitivity = kpad->distSensitivity = kpad->accSensitivity = 1.0f;
        kpad->posMode = kpad->horizonMode = kpad->distMode = kpad->accMode = KPAD_PLAY_MODE_LOOSE;

        KPADSetBtnRepeat(chan, 0.0f, 0.0f);
        kpad->buttonMode = BUTTONS_MERGED;
        KPADEnableAimingMode(chan);
        kpad->gravityRequest = TRUE;
        kpad->fsTiltFix = FALSE;

        if (count && buffer) {
            kpad->extraRingSize = count / WPAD_MAX_CONTROLLERS;
            kpad->extraRing = buffer + chan * kpad->extraRingSize;
        } else {
            kpad->extraRingSize = 0;
            kpad->extraRing = NULL;
        }

        CLEAR_RING();
    } while (++chan < WPAD_MAX_CONTROLLERS);

    WPADSetCallbackByKPAD(TRUE);
    KPADReset();

    sFSTiltMtx[0][0] = 1;
    sFSTiltMtx[0][1] = 0;
    sFSTiltMtx[0][2] = 0;
    sFSTiltMtx[0][3] = 0;
    sFSTiltMtx[1][0] = 0;
    sFSTiltMtx[1][1] = (f32)cos(MTX_DEG_TO_RAD(sFSTiltDegrees));
    sFSTiltMtx[1][2] = (f32)-sin(MTX_DEG_TO_RAD(sFSTiltDegrees));
    sFSTiltMtx[1][3] = 0;
    sFSTiltMtx[2][0] = 0;
    sFSTiltMtx[2][1] = (f32)sin(MTX_DEG_TO_RAD(sFSTiltDegrees));
    sFSTiltMtx[2][2] = (f32)cos(MTX_DEG_TO_RAD(sFSTiltDegrees));
    sFSTiltMtx[2][3] = 0;

    sInitialized = TRUE;
    OSRegisterVersion(__KPADVersion);
}

void KPADiConnectCallback(s32 chan, s32 result) {
    KPADControlBlock* kpad = &inside_kpads[chan];
    u32 i;

    if (result == WPAD_ERR_NONE) {
        kpad->lastDevice = WPAD_DEV_CORE;
        kpad->gravityRequest = TRUE;

        // Avoids the warning about replacing the callback of this library
        WPADSetCallbackByKPAD(FALSE);
        WPADSetSamplingCallback(chan, KPADiSamplingCallback);
        WPADSetCallbackByKPAD(TRUE);

        kpad->dpdEnabled = FALSE;
        kpad->dpdFormat = WPAD_DPD_DISABLE;
        if (chan == BOARD_CHAN) {
            RESET_BOARD();
        }
    } else {
        CLEAR_RING();
    }

    if (kpad->connectCallback) {
        kpad->connectCallback(chan, result);
    }
}

WPADConnectCallback KPADSetConnectCallback(s32 chan, WPADConnectCallback callback) {
    BOOL enabled = OSDisableInterrupts();
    WPADConnectCallback old = inside_kpads[chan].connectCallback;

    inside_kpads[chan].connectCallback = callback;
    OSRestoreInterrupts(enabled);
    return old;
}

void KPADiBalanceControlCallback(s32 chan, s32 result) {
    sBoardEnabled = result == WPAD_ERR_NONE;
    sBoardBusy = FALSE;
}

void KPADiBalanceCalibrationCallback(s32 chan, s32 result) {
    sBoardState = result == WPAD_ERR_NONE;
    sBoardBusy = FALSE;
}

void KPADDisableDPD(s32 chan) {
    inside_kpads[chan].dpdWanted = FALSE;
}

void KPADEnableDPD(s32 chan) {
    inside_kpads[chan].dpdWanted = TRUE;
}

void KPADiControlDpdCallback(s32 chan, s32 result) {
    KPADControlBlock* kpad = &inside_kpads[chan];

    if (result == WPAD_ERR_NONE) {
        if (kpad->dpdCallback && !kpad->dpdDoneReported) {
            kpad->dpdDoneReported = TRUE;
            kpad->dpdCallback(chan, KPAD_DPD_CHANGE_DONE);
            kpad->dpdStartReported = FALSE;
        }
    }

    kpad->dpdEnabled = WPADIsDpdEnabled(chan);
    kpad->dpdBusy = FALSE;
}

#define SET_ACC_SCALE(device, scaleX, scaleY, scaleZ, fallback) \
    WPADGetAccGravityUnit(chan, device, &gravity); \
    if (gravity.x * gravity.y * gravity.z != 0) { \
        kpad->scaleX = 1.0f / (f32)gravity.x; \
        kpad->scaleY = 1.0f / (f32)gravity.y; \
        kpad->scaleZ = 1.0f / (f32)gravity.z; \
    } else { \
        kpad->scaleX = fallback; \
        kpad->scaleY = fallback; \
        kpad->scaleZ = fallback; \
    }

// Runs for every report of a remote. Stores it, and sets up the device that is connected
void KPADiSamplingCallback(s32 chan) {
    KPADControlBlock* kpad = &inside_kpads[chan];
    KPADUnifiedWpadStatus* raw;
    u32 device;
    WPADAcc gravity = {1, 1, 1};
    u32 index;
    s32 mode;
    u32 format;
    u8* wanted;
    s32 i;

    if (WPADProbe(chan, &device) != WPAD_ERR_NO_CONTROLLER) {
        index = kpad->ringIndex;
        if (index >= kpad->extraRingSize + RING_SAMPLES) {
            index = 0;
        }

        if (index >= RING_SAMPLES) {
            raw = &kpad->extraRing[index - RING_SAMPLES];
        } else {
            raw = &kpad->ring[index];
        }

        WPADRead(chan, &raw->u);
        raw->fmt = WPADGetDataFormat(chan);
        kpad->ringIndex = index + 1;
        if (kpad->ringCount < kpad->extraRingSize + RING_SAMPLES) {
            kpad->ringCount++;
        }

        if (device != kpad->lastDevice && device == WPAD_DEV_FREESTYLE) {
            kpad->gravityRequest = TRUE;
        }

        if (kpad->gravityRequest) {
            SET_ACC_SCALE(WPAD_DEV_CORE, accScaleX, accScaleY, accScaleZ, 0.01f);
            SET_ACC_SCALE(WPAD_DEV_FREESTYLE, fsAccScaleX, fsAccScaleY, fsAccScaleZ, 0.005f);
            kpad->gravityRequest = FALSE;
        }

        if (kpad->aimRequest) {
            f32 offset;

            if (kpad->aimEnabled) {
                if (WPADGetSensorBarPosition() == WPAD_SENSOR_BAR_POS_TOP) {
                    offset = SENSOR_BAR_OFFSET;
                } else {
                    offset = -SENSOR_BAR_OFFSET;
                }
            } else {
                offset = 0.0f;
            }

            kpad->centerOrigin.x = 0.0f;
            kpad->centerOrigin.y = -offset;
            UpdatePosScale(kpad);
            kpad->aimRequest = FALSE;
        }

        do {
            switch (device) {
                case WPAD_DEV_CORE:
                case WPAD_DEV_FUTURE:
                case WPAD_DEV_NOT_SUPPORTED:
                case WPAD_DEV_INITIALIZING:
                    mode = 0;
                    break;
                case WPAD_DEV_FREESTYLE:
                    mode = 2;
                    break;
                case WPAD_DEV_CLASSIC:
                    mode = 4;
                    break;
                case WPAD_DEV_GUITAR:
                    mode = 6;
                    break;
                case WPAD_DEV_BALANCE_CHECKER:
                    mode = 8;
                    break;
                case WPAD_DEV_TRAIN:
                    mode = 10;
                    break;
                default:
                    continue;
            }
            if (kpad->dpdWanted) {
                mode++;
            }

            if (WPADIsDpdEnabled(chan)) {
                format = kpad->dpdFormat;
            } else {
                format = WPAD_DPD_DISABLE;
            }

            wanted = sModes[mode];
            if (format != wanted[0]) {
                if (kpad->dpdCallback != NULL && !kpad->dpdStartReported) {
                    kpad->dpdStartReported = TRUE;
                    kpad->dpdCallback(chan, KPAD_DPD_CHANGE_START);
                    kpad->dpdDoneReported = FALSE;
                }
                if (!kpad->dpdBusy) {
                    kpad->dpdBusy = TRUE;
                    if (WPADControlDpd(chan, wanted[0], KPADiControlDpdCallback) == WPAD_ERR_NONE) {
                        kpad->dpdFormat = wanted[0];
                    }
                }
            } else if (raw->fmt != wanted[1]) {
                WPADSetDataFormat(chan, wanted[1]);
            }

            if (device == WPAD_DEV_BALANCE_CHECKER) {
                if (!sBoardBusy && !sBoardEnabled) {
                    if (WPADControlBLC(chan, WPAD_BLC_ENABLE, KPADiBalanceControlCallback) == WPAD_ERR_NONE) {
                        sBoardBusy = TRUE;
                    }
                } else if (sBoardEnabled && !sBoardCalibrated) {
                    if (!sBoardBusy) {
                        if (WBCSetupCalibration() == 0) {
                            sBoardBusy = TRUE;
                        }
                    } else {
                        sBoardCalibrated = WBCGetCalibrationStatus();
                        sBoardBusy = !sBoardCalibrated;
                    }
                } else if (!sBoardBusy && sBoardCalibrated && sBoardState < BOARD_READY) {
                    switch (sBoardState) {
                        case BOARD_START:
                            if (WPADControlBLC(chan, WPAD_BLC_DISABLE, KPADiBalanceCalibrationCallback) ==
                                WPAD_ERR_NONE) {
                                sBoardBusy = TRUE;
                            }
                            break;
                        case BOARD_SETTLING:
                            if (BOARD_TEMP_IS_BAD(raw->u.bl.temp)) {
                                ResetBoardWeights();
                            } else if (++sBoardSampleCount > sBoardSettleSamples) {
                                sBoardState = BOARD_ZEROING;
                                sBoardSampleCount = 0;
                            }
                            break;
                        case BOARD_ZEROING:
                            if (raw->u.core.err == WPAD_ERR_NONE) {
                                sBoardSampleCount++;
                                for (i = 0; i < BOARD_SENSORS; i++) {
                                    sBoardAverage[i] =
                                        ((sBoardSampleCount - 1) * sBoardAverage[i] + raw->u.bl.press[i]) /
                                        sBoardSampleCount;
                                }
                                if (sBoardSampleCount > sBoardSamples) {
                                    sBoardState = BOARD_READY;
                                    WBCSetZEROPoint(sBoardAverage, BOARD_SENSORS);
                                }
                            }
                            break;
                    }
                }
            }
        } while (0);
    }

    if (kpad->samplingCallback != NULL) {
        kpad->samplingCallback(chan);
    }
}
