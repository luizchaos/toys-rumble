#ifndef REVOLUTION_KPAD_H
#define REVOLUTION_KPAD_H

#include "revolution/mtx.h"
#include "revolution/wpad.h"
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

// Turns the raw data of a Wii Remote into a pointer position, an angle, a distance to the sensor bar and an
// acceleration in units of gravity

// Set in the held buttons when a button repeats
#define KPAD_BUTTON_REPEAT 0x80000000

// Results of a read
#define KPAD_READ_ERR_NONE 0
#define KPAD_READ_ERR_NO_DATA -1
#define KPAD_READ_ERR_NO_CONTROLLER -2
#define KPAD_READ_ERR_NOT_READY -3
#define KPAD_READ_ERR_LOCKED -4
#define KPAD_READ_ERR_NOT_INITIALIZED -5

// Reasons to call the pointer callback
#define KPAD_DPD_CHANGE_START 0
#define KPAD_DPD_CHANGE_DONE 1

typedef struct Vec2 {
    f32 x;
    f32 y;
} Vec2;

typedef enum KPADPlayMode {
    KPAD_PLAY_MODE_LOOSE,
    KPAD_PLAY_MODE_TIGHT,
} KPADPlayMode;

typedef union KPADEXStatus {
    struct {
        Vec2 stick;
        Vec acc;
        f32 acc_value;
        f32 acc_speed;
    } fs;
    struct {
        u32 hold;
        u32 trig;
        u32 release;
        Vec2 lstick;
        Vec2 rstick;
        f32 ltrigger;
        f32 rtrigger;
    } cl;
    struct {
        f64 tgc_weight;
        f64 weight[4];
        f64 weight_ave[4];
        s32 weight_err;
        s32 tgc_weight_err;
    } bl;
} KPADEXStatus;

typedef struct KPADStatus {
    u32 hold;
    u32 trig;
    u32 release;
    Vec acc;
    f32 acc_value;
    f32 acc_speed;
    Vec2 pos;
    Vec2 vec;
    f32 speed;
    Vec2 horizon;
    Vec2 hori_vec;
    f32 hori_speed;
    f32 dist;
    f32 dist_vec;
    f32 dist_speed;
    Vec2 acc_vertical;
    u8 dev_type;
    s8 wpad_err;
    s8 dpd_valid_fg; // spots that are seen, negative while one of them is a guess
    u8 data_format;
    KPADEXStatus ex_status;
} KPADStatus;

// A raw sample. A game can give a buffer of these to KPADInitEx
typedef struct KPADUnifiedWpadStatus {
    union {
        WPADStatus core;
        WPADFSStatus fs;
        WPADCLStatus cl;
        WPADTRStatus tr;
        WPADBLStatus bl;
    } u;
    u8 fmt;
    u8 padding;
} KPADUnifiedWpadStatus;

typedef void (*KPADControlDpdCallback)(s32 chan, s32 reason);

void KPADInit(void);
void KPADInitEx(KPADUnifiedWpadStatus* buffer, u32 count);
void KPADReset(void);

// The newest sample comes first. Returns the number of samples
s32 KPADRead(s32 chan, KPADStatus* samples, u32 count);

// Values inside the play radius are smoothed. The sensitivity goes from 0 to 1
void KPADSetPosParam(s32 chan, f32 playRadius, f32 sensitivity);
void KPADSetHoriParam(s32 chan, f32 playRadius, f32 sensitivity);
void KPADSetDistParam(s32 chan, f32 playRadius, f32 sensitivity);
void KPADSetAccParam(s32 chan, f32 playRadius, f32 sensitivity);

void KPADSetBtnRepeat(s32 chan, f32 delay, f32 pulse);
void KPADSetObjInterval(f32 interval);
void KPADEnableAimingMode(s32 chan);
void KPADDisableDPD(s32 chan);
void KPADEnableDPD(s32 chan);
WPADConnectCallback KPADSetConnectCallback(s32 chan, WPADConnectCallback callback);

#ifdef __cplusplus
}
#endif

#endif
