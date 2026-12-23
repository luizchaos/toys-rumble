#include "math.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/wpad/WPADInternal.h"
#include "revolution/wud.h"
#include "string.h"

// Reads the input reports of the remote. The first byte of a report is its number, the second and the third one are
// the buttons in most of them, together with some bits of the accelerometer

#define FIRST_REPORT 0x20
#define LAST_REPORT 0x3F
#define REPORT_HALF_3E 0x3E
#define REPORT_HALF_3F 0x3F

#define BUTTON_MASK 0x9F1F
#define FS_BUTTON_MASK (WPAD_BUTTON_Z | WPAD_BUTTON_C)

#define MAX_X (WPAD_DPD_WIDTH - 1)
#define MAX_Y (WPAD_DPD_HEIGHT - 1)
#define PI_F 3.141592f

#define EXTENSION_DATA_SIZE 21
#define EXTENSION_RETRIES 32
#define EXTENSION_REMOVED_WAIT 300

#define STICK_MIN -128
#define STICK_MAX 127
#define CL_STICK_CENTER 512
#define CL_STICK_MIN -512
#define CL_STICK_MAX 511

#define GET_BUTTONS(high, low) \
    ((u16)((u16)((u16)((u16)(low) & 0x00FF) | (u16)((u16)((high) << 8) & 0xFF00)) & BUTTON_MASK))

// 10-bit values with the low bits in another byte
#define ACC_X(high, low) ((u16)(((u16)(high) << 2) & 0xFFFC) | (u16)(((u16)(low) >> 4) & 0x0003))
#define ACC_Y(high, low) ((u16)(((u16)(high) << 2) & 0xFFFC) | (u16)(((u16)(low) >> 2) & 0x0003))
#define ACC_Z(high, low) ((u16)(((u16)(high) << 2) & 0xFFFC) | (u16)((u16)(low) & 0x0003))

typedef void (*ReportParser)(u8 chan, u8* report, void* status);

static void ParseStatusReport(u8 chan, u8* report, void* buffer);
static void ParseReadReport(u8 chan, u8* report, void* buffer);
static void ParseAckReport(u8 chan, u8* report, void* buffer);
static void ParseReport30(u8 chan, u8* report, void* buffer);
static void ParseReport31(u8 chan, u8* report, void* buffer);
static void ParseReport32(u8 chan, u8* report, void* buffer);
static void ParseReport33(u8 chan, u8* report, void* buffer);
static void ParseReport34(u8 chan, u8* report, void* buffer);
static void ParseReport35(u8 chan, u8* report, void* buffer);
static void ParseReport36(u8 chan, u8* report, void* buffer);
static void ParseReport37(u8 chan, u8* report, void* buffer);
static void ParseReport3D(u8 chan, u8* report, void* buffer);
static void ParseReport3E(u8 chan, u8* report, void* buffer);
static void ParseReport3F(u8 chan, u8* report, void* buffer);
static void IgnoreReport(u8 chan, u8* report, void* buffer);
static void InitExtension(s32 chan);

// What the remote sends when the extension does not answer
static const u8 sNoData[EXTENSION_DATA_SIZE] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
};

static ReportParser sReportParsers[] = {
    ParseStatusReport, ParseReadReport, ParseAckReport, IgnoreReport,  IgnoreReport,  IgnoreReport,  IgnoreReport,
    IgnoreReport,      IgnoreReport,    IgnoreReport,   IgnoreReport,  IgnoreReport,  IgnoreReport,  IgnoreReport,
    IgnoreReport,      IgnoreReport,    ParseReport30,  ParseReport31, ParseReport32, ParseReport33, ParseReport34,
    ParseReport35,     ParseReport36,   ParseReport37,  IgnoreReport,  IgnoreReport,  IgnoreReport,  IgnoreReport,
    IgnoreReport,      ParseReport3D,   ParseReport3E,  ParseReport3F,
};

static f32 sPointerOffsetX[WPAD_MAX_CONTROLLERS];
static f32 sPointerOffsetY[WPAD_MAX_CONTROLLERS];
static f32 sPointerCenterX[WPAD_MAX_CONTROLLERS];
static f32 sPointerCenterY[WPAD_MAX_CONTROLLERS];
static f32 sPointerRoll[WPAD_MAX_CONTROLLERS];
static u8 sEncryptedData[EXTENSION_DATA_SIZE];

static u8 sDevTypes[WPAD_MAX_CONTROLLERS];
static u8 sDevModes[WPAD_MAX_CONTROLLERS];
static u8 sClassicCompatible[WPAD_MAX_CONTROLLERS];
static u8 sExtensionRetries[WPAD_MAX_CONTROLLERS];
static u8 sHalf3FReceived[WPAD_MAX_CONTROLLERS];
static u8 sHalf3EReceived[WPAD_MAX_CONTROLLERS];

static void ExtensionStepCallback(s32 chan, s32 result) {
    WPADControlBlock* wpd = _wpdcb[chan];
    u8 devType;

    if (result == WPAD_ERR_NONE) {
        return;
    }

    WPADiClearQueue(&wpd->extensionQueue);
    wpd->cipher = WPAD_CIPHER_NONE;

    if (result == WPAD_ERR_NO_CONTROLLER) {
        devType = WPAD_DEV_NOT_FOUND;
    } else if (wpd->info.attach) {
        if (sExtensionRetries[chan]++ < EXTENSION_RETRIES) {
            InitExtension(chan);
            return;
        }
        devType = WPAD_DEV_NOT_SUPPORTED;
    } else {
        DEBUGPrint("detaching extension during initialization.\n");
        WPADiSendSetReportType(&wpd->extensionQueue, wpd->dataFormat, wpd->continuous, NULL);
        return;
    }

    wpd->devType = devType;
    wpd->lastDevType = devType;
    wpd->extensionRemoved = FALSE;

    if (wpd->extensionCallback) {
        wpd->extensionCallback(chan, devType);
    }
}

#define SPOT_X(low, high, mask, shift) ((s16)((s16)((low) & 0xFF) | (u16)((u16)((u16)(high) & (mask)) << (shift))))
#define SPOT_Y(low, high, mask, shift) \
    ((s16)(MAX_Y - (s16)((s16)((low) & 0xFF) | (u16)((u16)((u16)(high) & (mask)) << (shift)))))

#define READ_SPOT(i, xLow, yLow, high, xMask, xShift, yMask, yShift) \
    obj[i].x = SPOT_X(data[index + (xLow)], data[index + (high)], xMask, xShift); \
    obj[i].y = SPOT_Y(data[index + (yLow)], data[index + (high)], yMask, yShift); \
    obj[i].size = wpd->dummySpotSize; \
    obj[i].traceId = i

#define USE_SPOT(i) \
    wpd->calibration.obj[i].x = obj[j].x; \
    wpd->calibration.obj[i].y = obj[j].y; \
    wpd->calibration.obj[i].size = obj[j].size; \
    wpd->calibration.obj[i].traceId = obj[j].traceId

// The factory measures where the camera sees four known spots, and the accelerometer without and with gravity. There
// are two copies of both, each one with a checksum
static void ReadCalibration(s32 chan, s32 result) {
    WPADControlBlock* wpd = _wpdcb[chan];
    u8* data = (u8*)wpd->readBuffer;
    u8 checksum;
    u8 i;
    int j;
    int index;
    f32 x;
    f32 y;
    f32 angleX;
    f32 angleY;
    DPDObject obj[WPAD_DPD_MAX_OBJECTS];
    f32 spotX[WPAD_DPD_MAX_OBJECTS];
    f32 spotY[WPAD_DPD_MAX_OBJECTS];
    f32 angles[WPAD_DPD_MAX_OBJECTS];
    f32 idealAngles[WPAD_DPD_MAX_OBJECTS];
    s16 idealX[WPAD_DPD_MAX_OBJECTS] = {127, 896, 896, 127};
    s16 idealY[WPAD_DPD_MAX_OBJECTS] = {93, 93, 674, 674};

    for (i = 0; i < WPAD_DPD_MAX_OBJECTS; i++) {
        wpd->calibration.obj[i].x = idealX[i];
        wpd->calibration.obj[i].y = idealY[i];
        wpd->calibration.obj[i].size = wpd->dummySpotSize;
        wpd->calibration.obj[i].traceId = i;
    }

    wpd->calibration.acc0G.x = 530;
    wpd->calibration.acc0G.y = 530;
    wpd->calibration.acc0G.z = 530;
    wpd->calibration.acc1G.x = 636;
    wpd->calibration.acc1G.y = 636;
    wpd->calibration.acc1G.z = 636;
    wpd->calibration.volume = 0;
    wpd->calibration.motor = 0;

    if (result != WPAD_ERR_NONE) {
        return;
    }

    if (wpd->oldFirmware == FALSE) {
        for (i = 0; i < 2; i++) {
            checksum = 0;
            index = i * 11;
            for (j = index; j < index + 10; j++) {
                checksum += data[j];
            }
            checksum += 0x55;

            if (checksum == data[index + 10]) {
                DEBUGPrint("Dpd Setting is ok.\n");

                READ_SPOT(0, 0, 1, 2, 0x30, 4, 0xC0, 2);
                READ_SPOT(1, 3, 4, 2, 0x03, 8, 0x0C, 6);
                READ_SPOT(2, 5, 6, 7, 0x30, 4, 0xC0, 2);
                READ_SPOT(3, 8, 9, 7, 0x03, 8, 0x0C, 6);

                // Sort the spots by the corner that they are in
                for (j = 0; j < WPAD_DPD_MAX_OBJECTS; j++) {
                    if (obj[j].x < WPAD_DPD_WIDTH / 2 && obj[j].y < WPAD_DPD_HEIGHT / 2) {
                        USE_SPOT(0);
                    }
                    if (obj[j].x > WPAD_DPD_WIDTH / 2 && obj[j].y < WPAD_DPD_HEIGHT / 2) {
                        USE_SPOT(1);
                    }
                    if (obj[j].x > WPAD_DPD_WIDTH / 2 && obj[j].y > WPAD_DPD_HEIGHT / 2) {
                        USE_SPOT(2);
                    }
                    if (obj[j].x < WPAD_DPD_WIDTH / 2 && obj[j].y > WPAD_DPD_HEIGHT / 2) {
                        USE_SPOT(3);
                    }
                }
                break;
            }

            DEBUGPrint("Dpd Setting is broken.\n");
        }
    } else {
        DEBUGPrint("Old Firmware uses default values because it has no Dpd Setting.\n");
    }

    x = y = 0.0f;
    for (i = 0; i < WPAD_DPD_MAX_OBJECTS; i++) {
        spotX[i] = wpd->calibration.obj[i].x;
        spotY[i] = wpd->calibration.obj[i].y;
        x += wpd->calibration.obj[i].x - idealX[i];
        y += wpd->calibration.obj[i].y - idealY[i];
        DEBUGPrint("x = %lf, y = %lf\n", spotX[i], spotY[i]);
    }

    x = x / 4.0f;
    y = y / 4.0f;

    angleX = (f32)atan((x + 126.5f) / 1332.5f) - (f32)atan(0.09493433684110641);
    angleY = (f32)atan((y + 93.0f) / 1337.4f) - (f32)atan(0.06953790783882141);

    sPointerOffsetX[chan] = (f32)tan(angleX) * -1.0f * 1332.5f;
    sPointerOffsetY[chan] = (f32)tan(angleY) * -1.0f * 1337.4f;

    DEBUGPrint("difaveX = %lf, difaveY = %lf\n", x, y);
    DEBUGPrint("deltaX  = %lf, deltaY  = %lf\n", angleX, angleY);
    DEBUGPrint("_wpadCalibrationX = %lf, _wpadCalibrationY = %lf\n", sPointerOffsetX[chan], sPointerOffsetY[chan]);

    sPointerCenterX[chan] = sPointerCenterY[chan] = 0.0f;
    for (i = 0; i < WPAD_DPD_MAX_OBJECTS; i++) {
        spotX[i] += sPointerOffsetX[chan];
        spotY[i] += sPointerOffsetY[chan];
        sPointerCenterX[chan] += spotX[i];
        sPointerCenterY[chan] += spotY[i];
    }

    sPointerCenterX[chan] = sPointerCenterX[chan] / 4.0f;
    sPointerCenterY[chan] = sPointerCenterY[chan] / 4.0f;

    DEBUGPrint("centX  = %lf, centY  = %lf\n", sPointerCenterX[chan], sPointerCenterY[chan]);

    sPointerRoll[chan] = 0.0f;
    for (i = 0; i < WPAD_DPD_MAX_OBJECTS; i++) {
        angles[i] = atan((spotY[i] - sPointerCenterY[chan]) / (spotX[i] - sPointerCenterX[chan]));
        idealAngles[i] = atan((idealY[i] - 383.5f) / (idealX[i] - 511.5f));
        sPointerRoll[chan] += angles[i] - idealAngles[i];
    }

    sPointerRoll[chan] = sPointerRoll[chan] / 4.0f;

    DEBUGPrint("_wpadRolag  = %lf\n", sPointerRoll[chan]);

    for (i = 0; i < 2; i++) {
        checksum = 0;
        index = i * 10;
        if (wpd->oldFirmware == FALSE) {
            index += 22;
        }
        for (j = index; j < index + 9; j++) {
            checksum += data[j];
        }
        checksum += 0x55;

        if (checksum == data[index + 9]) {
            DEBUGPrint("Acc is ok.\n");
            wpd->calibration.acc0G.x = ACC_X(data[index + 0], data[index + 3]);
            wpd->calibration.acc0G.y = ACC_Y(data[index + 1], data[index + 3]);
            wpd->calibration.acc0G.z = ACC_Z(data[index + 2], data[index + 3]);
            wpd->calibration.acc1G.x = ACC_X(data[index + 4], data[index + 7]);
            wpd->calibration.acc1G.y = ACC_Y(data[index + 5], data[index + 7]);
            wpd->calibration.acc1G.z = ACC_Z(data[index + 6], data[index + 7]);
            wpd->calibration.volume = (u8)(data[index + 8] & 0x7F);
            wpd->calibration.motor = (u8)(data[index + 8] & 0x80);
            break;
        }

        DEBUGPrint("Acc is broken.\n");
    }

    DEBUGPrint("0G:  accX = %d,  accY = %d,  accZ = %d\n", wpd->calibration.acc0G.x, wpd->calibration.acc0G.y,
               wpd->calibration.acc0G.z);
    DEBUGPrint("1G:  accX = %d,  accY = %d,  accZ = %d\n", wpd->calibration.acc1G.x, wpd->calibration.acc1G.y,
               wpd->calibration.acc1G.z);
    DEBUGPrint("Volume: %d,   Motor: %d\n", wpd->calibration.volume, wpd->calibration.motor);
}

static void ReadExtensionCalibration(s32 chan, s32 result) {
    WPADControlBlock* wpd = _wpdcb[chan];
    u8* data = (u8*)wpd->readBuffer;
    int valid = -1;
    int start;
    int i;
    int j;
    u32 sum;

    switch (result) {
        case WPAD_ERR_NO_CONTROLLER:
            wpd->devType = WPAD_DEV_NOT_FOUND;
            wpd->lastDevType = wpd->devType;
            wpd->extensionRemoved = FALSE;
            break;
        case WPAD_ERR_NONE:
            wpd->devType = sDevTypes[chan];
            break;
        default:
            wpd->devType = WPAD_DEV_NOT_SUPPORTED;
            wpd->lastDevType = wpd->devType;
            wpd->extensionRemoved = FALSE;
            break;
    }

    wpd->devMode = sDevModes[chan];

    if (wpd->devType == WPAD_DEV_FREESTYLE || wpd->devType == WPAD_DEV_CLASSIC) {
        for (i = 0, start = 0; i < 2; i++, start += 16) {
            sum = 0;
            for (j = start; j < start + 14; j++) {
                sum += data[j];
            }
            if ((u8)(sum + 0x55) == data[start + 14] && (u8)(sum + 0xAA) == data[start + 15]) {
                valid = start;
            }
        }

        switch (wpd->devType) {
            case WPAD_DEV_FREESTYLE:
                if (valid < 0) {
                    DEBUGPrint("check sum error.\n");
                    wpd->extensionCalibration.fs.acc0G.x = 512;
                    wpd->extensionCalibration.fs.acc0G.y = 512;
                    wpd->extensionCalibration.fs.acc0G.z = 512;
                    wpd->extensionCalibration.fs.acc1G.x = 716;
                    wpd->extensionCalibration.fs.acc1G.y = 716;
                    wpd->extensionCalibration.fs.acc1G.z = 716;
                    break;
                }

                wpd->extensionCalibration.fs.acc0G.x = ACC_X(data[valid + 0], data[valid + 3]);
                wpd->extensionCalibration.fs.acc0G.y = ACC_Y(data[valid + 1], data[valid + 3]);
                wpd->extensionCalibration.fs.acc0G.z = ACC_Z(data[valid + 2], data[valid + 3]);
                wpd->extensionCalibration.fs.acc1G.x = ACC_X(data[valid + 4], data[valid + 7]);
                wpd->extensionCalibration.fs.acc1G.y = ACC_Y(data[valid + 5], data[valid + 7]);
                wpd->extensionCalibration.fs.acc1G.z = ACC_Z(data[valid + 6], data[valid + 7]);
                wpd->extensionCalibration.fs.stick.xMax = (s8)data[valid + 8];
                wpd->extensionCalibration.fs.stick.xMin = (s8)data[valid + 9];
                wpd->extensionCalibration.fs.stick.yMax = (s8)data[valid + 11];
                wpd->extensionCalibration.fs.stick.yMin = (s8)data[valid + 12];
                if (!wpd->stickOriginSet) {
                    wpd->extensionCalibration.fs.stick.x = (s8)data[valid + 10];
                    wpd->extensionCalibration.fs.stick.y = (s8)data[valid + 13];
                }

                DEBUGPrint("0G:  fsaccX = %d,  fsaccY = %d,  fsaccZ = %d\n", wpd->extensionCalibration.fs.acc0G.x,
                           wpd->extensionCalibration.fs.acc0G.y, wpd->extensionCalibration.fs.acc0G.z);
                DEBUGPrint("1G:  fsaccX = %d,  fsaccY = %d,  fsaccZ = %d\n", wpd->extensionCalibration.fs.acc1G.x,
                           wpd->extensionCalibration.fs.acc1G.y, wpd->extensionCalibration.fs.acc1G.z);
                DEBUGPrint("FS:  X = %d,  X max = %d,  X min = %d\n", wpd->extensionCalibration.fs.stick.x,
                           wpd->extensionCalibration.fs.stick.xMax, wpd->extensionCalibration.fs.stick.xMin);
                DEBUGPrint("FS:  Y = %d,  Y max = %d,  Y min = %d\n", wpd->extensionCalibration.fs.stick.y,
                           wpd->extensionCalibration.fs.stick.yMax, wpd->extensionCalibration.fs.stick.yMin);
                break;
            case WPAD_DEV_CLASSIC:
                wpd->extensionCalibration.cl.left.xMax = (s8)data[valid + 0];
                wpd->extensionCalibration.cl.left.xMin = (s8)data[valid + 1];
                wpd->extensionCalibration.cl.left.yMax = (s8)data[valid + 3];
                wpd->extensionCalibration.cl.left.yMin = (s8)data[valid + 4];
                wpd->extensionCalibration.cl.right.xMax = (s8)data[valid + 6];
                wpd->extensionCalibration.cl.right.xMin = (s8)data[valid + 7];
                wpd->extensionCalibration.cl.right.yMax = (s8)data[valid + 9];
                wpd->extensionCalibration.cl.right.yMin = (s8)data[valid + 10];
                if (!wpd->stickOriginSet) {
                    wpd->extensionCalibration.cl.left.x = (s8)data[valid + 2];
                    wpd->extensionCalibration.cl.left.y = (s8)data[valid + 5];
                    wpd->extensionCalibration.cl.right.x = (s8)data[valid + 8];
                    wpd->extensionCalibration.cl.right.y = (s8)data[valid + 11];
                    wpd->extensionCalibration.cl.triggerL = data[valid + 12];
                    wpd->extensionCalibration.cl.triggerR = data[valid + 13];
                }

                DEBUGPrint("CL:  X = %d,  X max = %d,  X min = %d\n", wpd->extensionCalibration.cl.left.x,
                           wpd->extensionCalibration.cl.left.xMax, wpd->extensionCalibration.cl.left.xMin);
                DEBUGPrint("CL:  Y = %d,  Y max = %d,  Y min = %d\n", wpd->extensionCalibration.cl.left.y,
                           wpd->extensionCalibration.cl.left.yMax, wpd->extensionCalibration.cl.left.yMin);
                DEBUGPrint("CR:  X = %d,  X max = %d,  X min = %d\n", wpd->extensionCalibration.cl.right.x,
                           wpd->extensionCalibration.cl.right.xMax, wpd->extensionCalibration.cl.right.xMin);
                DEBUGPrint("CR:  Y = %d,  Y max = %d,  Y min = %d\n", wpd->extensionCalibration.cl.right.y,
                           wpd->extensionCalibration.cl.right.yMax, wpd->extensionCalibration.cl.right.yMin);
                DEBUGPrint("LR:  L = %d,  R = %d\n", wpd->extensionCalibration.cl.triggerL,
                           wpd->extensionCalibration.cl.triggerR);
                break;
        }
    }

    // The last step of the setup has the callback of the game as its result callback
    if (wpd->devType != WPAD_DEV_BALANCE_CHECKER || wpd->readLength != 1) {
        if (wpd->resultCallback && wpd->resultCallback == (WPADCallback)wpd->extensionCallback) {
            wpd->resultCallback(chan, wpd->devType);
            wpd->resultCallback = NULL;
        }
    }
}

static BOOL UsesFirstPartyCipher(u8 devType) {
    if (devType == WPAD_DEV_FREESTYLE || devType == WPAD_DEV_CLASSIC || devType == WPAD_DEV_BALANCE_CHECKER ||
        devType == WPAD_DEV_VSM || devType == WPAD_DEV_GUITAR || devType == WPAD_DEV_DRUM) {
        return TRUE;
    }
    return FALSE;
}

static void ReadExtensionType(s32 chan, s32 result) {
    WPADControlBlock* wpd = _wpdcb[chan];
    u8* data = (u8*)wpd->readBuffer;
    WPADCommandQueue* queue = &wpd->extensionQueue;

    if (result == WPAD_ERR_NONE) {
        DEBUGPrint("devId: %d, subId: %d\n", data[5], data[0]);

        sClassicCompatible[chan] = FALSE;
        sDevModes[chan] = data[4];

        switch (data[5]) {
            case 0:
                sDevTypes[chan] = WPAD_DEV_FREESTYLE;
                break;
            case 1:
                sDevTypes[chan] = WPAD_DEV_CLASSIC;
                break;
            case 2:
                sDevTypes[chan] = WUDIsLinkedWBC() ? WPAD_DEV_BALANCE_CHECKER : WPAD_DEV_FUTURE;
                break;
            case 4:
                sDevTypes[chan] = WPADIsEnabledVSM() ? WPAD_DEV_VSM : WPAD_DEV_FUTURE;
                break;
            case 16:
                sDevTypes[chan] = WPADIsEnabledTRN() ? WPAD_DEV_TRAIN : WPAD_DEV_FUTURE;
                break;
            case 3:
                // The Wii Menu uses instruments as classic controllers
                if (__OSInIPL) {
                    sDevTypes[chan] = WPAD_DEV_CLASSIC;
                    sDevModes[chan] = WPAD_DEV_MODE_CLASSIC_REDUCED;
                    sClassicCompatible[chan] = TRUE;
                } else {
                    switch (data[0]) {
                        case 0:
                            sDevTypes[chan] = WPADIsEnabledGTR() ? WPAD_DEV_GUITAR : WPAD_DEV_FUTURE;
                            break;
                        case 1:
                            sDevTypes[chan] = WPADIsEnabledDRM() ? WPAD_DEV_DRUM : WPAD_DEV_FUTURE;
                            break;
                        default:
                            sDevTypes[chan] = WPAD_DEV_FUTURE;
                            break;
                    }
                }
                break;
            default:
                sDevTypes[chan] = WPAD_DEV_FUTURE;
                break;
        }

        if (sDevTypes[chan] == WPAD_DEV_CLASSIC && (sDevModes[chan] < WPAD_DEV_MODE_CLASSIC_REDUCED ||
                                                    sDevModes[chan] > WPAD_DEV_MODE_CLASSIC_STANDARD)) {
            sDevTypes[chan] = WPAD_DEV_NOT_SUPPORTED;
        }

        DEBUGPrint("type : %d\n", sDevTypes[chan]);
        DEBUGPrint("mode : %d\n", sDevModes[chan]);
        DEBUGPrint("last : %d\n", wpd->lastDevType);

        if (wpd->extensionRemoved && wpd->lastDevType == sDevTypes[chan]) {
            if (wpd->stickOriginSet) {
                DEBUGPrint("Keep calibration!\n");
                wpd->stickOriginSet = TRUE;
            }
        } else {
            DEBUGPrint("Recalibration!\n");
            wpd->stickOriginSet = FALSE;
        }

        wpd->lastDevType = sDevTypes[chan];
        wpd->extensionRemoved = FALSE;

        if (sDevTypes[chan] == WPAD_DEV_FUTURE || sDevTypes[chan] == WPAD_DEV_NOT_SUPPORTED) {
            wpd->devType = sDevTypes[chan];
            wpd->devMode = sDevModes[chan];
            if (wpd->extensionCallback) {
                wpd->extensionCallback(chan, wpd->devType);
            }
        } else {
            if (UsesFirstPartyCipher(sDevTypes[chan])) {
                wpd->cipher = WPAD_CIPHER_FIRST_PARTY;
                WPADiCreateKey(chan);
            } else {
                wpd->cipher = WPAD_CIPHER_THIRD_PARTY;
                WPADiCreateKeyFor3rd(chan);
            }

            WPADiSendWriteDataCmd(queue, 0xAA, EXTENSION_INIT, ExtensionStepCallback);
            WPADiSendWriteData(queue, &wpd->key[0], 6, EXTENSION_KEY + 0, ExtensionStepCallback);
            WPADiSendWriteData(queue, &wpd->key[6], 6, EXTENSION_KEY + 6, ExtensionStepCallback);
            WPADiSendWriteData(queue, &wpd->key[12], 4, EXTENSION_KEY + 12, ExtensionStepCallback);

            if (sDevTypes[chan] == WPAD_DEV_BALANCE_CHECKER) {
                WPADiSendWriteDataCmd(queue, WPAD_BLC_ENABLE, EXTENSION_BOARD_POWER, ExtensionStepCallback);
                WPADiSendWriteDataCmd(queue, WPAD_BLC_ENABLE, EXTENSION_BOARD_POWER, ExtensionStepCallback);
                WPADiSendWriteDataCmd(queue, WPAD_BLC_ENABLE, EXTENSION_BOARD_POWER, ExtensionStepCallback);
            }

            WPADiSendReadData(queue, wpd->readData, 32, EXTENSION_CALIBRATION, (WPADCallback)wpd->extensionCallback);
        }
    } else {
        wpd->devType = WPAD_DEV_NOT_SUPPORTED;
        wpd->devMode = WPAD_DEV_MODE_NORMAL;
        wpd->lastDevType = wpd->devType;
        wpd->extensionRemoved = FALSE;
    }
}

static void ReadGameInfo(s32 chan, s32 result, u8 copy) {
    WPADControlBlock* wpd = _wpdcb[chan];
    int i;
    u8* stored = (u8*)wpd->readBuffer;
    u8* data = (u8*)wpd->readBuffer;
    u8 checksum = 0;

    if (result == WPAD_ERR_NONE) {
        for (i = 0; i < WPAD_GAME_INFO_CHECKED_SIZE; i++) {
            checksum += data[i];
        }
        checksum += 0x55;

        if (stored[WPAD_GAME_INFO_CHECKED_SIZE] == checksum) {
            memcpy(&wpd->gameInfo, data, sizeof(WPADGameInfo));
            wpd->gameInfoResults[copy] = WPAD_ERR_NONE;
        } else {
            wpd->gameInfoResults[copy] = WPAD_ERR_INVALID;
        }
    } else {
        wpd->gameInfoResults[copy] = WPAD_ERR_INVALID;
    }
}

static void InitExtension(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];

    WPADiClearQueue(&wpd->extensionQueue);
    WPADiSendSetReportType(&wpd->extensionQueue, wpd->dataFormat, wpd->continuous, ExtensionStepCallback);
    wpd->cipher = WPAD_CIPHER_INIT;
    WPADiSendWriteDataCmd(&wpd->extensionQueue, 0x55, EXTENSION_INIT, ExtensionStepCallback);
    WPADiSendWriteDataCmd(&wpd->extensionQueue, 0x00, EXTENSION_INIT2, ExtensionStepCallback);
    WPADiSendReadData(&wpd->extensionQueue, wpd->readData, 6, EXTENSION_TYPE, ExtensionStepCallback);
}

static void SwapBuffers(u8 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];

    wpd->rxIndex = (u8)(wpd->rxIndex ? 0 : 1);
}

static void* GetBackBuffer(u8 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    void* buffer = wpd->rxBuffers[wpd->rxIndex];

    return buffer;
}

s32 WPADiHIDParser(u8 chan, u8* report) {
    u8* buffer;
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled;
    s32 result = 0;

    if (report[0] >= FIRST_REPORT && report[0] <= LAST_REPORT) {
        enabled = OSDisableInterrupts();

        // Reports 3E and 3F fill one buffer together
        buffer = GetBackBuffer(chan);
        if (report[0] != REPORT_HALF_3E && report[0] != REPORT_HALF_3F) {
            memset(buffer, 0, WPAD_RX_BUFFER_SIZE);
        }

        sReportParsers[report[0] - FIRST_REPORT](chan, report, buffer);

        if (!wpd->setup) {
            ((WPADStatus*)buffer)->err = WPAD_ERR_INVALID;
        }

        if (report[0] != REPORT_HALF_3E && report[0] != REPORT_HALF_3F) {
            SwapBuffers(chan);
        }

        OSRestoreInterrupts(enabled);

        WPADiExcludeButton(chan);
        WPADiCopyOut(chan);
    } else {
        result = -1;
    }

    return result;
}

static void* GetFrontBuffer(u8 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    u32 index = wpd->rxIndex ? 0 : 1;

    return wpd->rxBuffers[index];
}

// The reports that answer a command only have new buttons
static void UpdateButtons(WPADControlBlock* wpd, u8 chan, u8* report, WPADStatus* status) {
    u16 extensionButtons;

    memcpy(status, GetFrontBuffer(chan), WPAD_RX_BUFFER_SIZE);
    extensionButtons = (u16)(status->button & FS_BUTTON_MASK);
    status->button = GET_BUTTONS(report[2], report[1]);
    status->button |= extensionButtons;

    if (status->dev != wpd->devType) {
        status->dev = wpd->devType;
        status->err = WPAD_ERR_INVALID;
    }
}

static void ParseStatusReport(u8 chan, u8* report, void* buffer) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled;
    BOOL wasAttached = wpd->info.attach;
    WPADStatus* status = (WPADStatus*)buffer;
    WPADExtensionCallback callback;

    DEBUGPrint("Received report 20\n");
    enabled = OSDisableInterrupts();

    if (!wpd->setup) {
        OSRestoreInterrupts(enabled);
        return;
    }

    wpd->info.attach = (report[3] & 0x02) >> 1;
    wpd->info.lowBat = report[3] & 0x01;
    wpd->info.led = (u8)((report[3] & 0xF0) >> 4);
    wpd->info.protocol = (u8)((report[5] & 0x0F) >> 4);
    wpd->info.firmware = (u8)((report[5] & 0xF0) >> 0);
    wpd->info.nearEmpty = (u8)((report[1] & 0x80) >> 7);
    wpd->info.dpd = (report[3] & 0x08) >> 3;
    wpd->info.speaker = (report[3] & 0x04) >> 2;

    if (wpd->devType == WPAD_DEV_BALANCE_CHECKER) {
        wpd->info.battery = wpd->boardBattery;
    } else if (report[6] >= 0x55) {
        wpd->info.battery = WPAD_BATTERY_LEVEL_MAX;
    } else if (report[6] >= 0x44) {
        wpd->info.battery = WPAD_BATTERY_LEVEL_HIGH;
    } else if (report[6] >= 0x33) {
        wpd->info.battery = WPAD_BATTERY_LEVEL_MEDIUM;
    } else if (report[6] >= 0x03) {
        wpd->info.battery = WPAD_BATTERY_LEVEL_LOW;
    } else {
        wpd->info.battery = WPAD_BATTERY_LEVEL_CRITICAL;
    }

    if (wpd->info.attach) {
        if (!wasAttached) {
            DEBUGPrint("initialize attachment\n");
            sExtensionRetries[chan] = 0;
            callback = wpd->extensionCallback;
            InitExtension(chan);
            wpd->devType = WPAD_DEV_INITIALIZING;
            wpd->devMode = WPAD_DEV_MODE_NORMAL;
            if (callback) {
                callback(chan, WPAD_DEV_INITIALIZING);
            }
        }
    } else {
        wpd->devType = WPAD_DEV_CORE;
        wpd->devMode = WPAD_DEV_MODE_NORMAL;
        WPADiClearQueue(&wpd->extensionQueue);
        WPADiSendSetReportType(&wpd->extensionQueue, wpd->dataFormat, wpd->continuous, NULL);
        if (wasAttached) {
            wpd->extensionRemoved = TRUE;
            wpd->extensionRemovedWait = EXTENSION_REMOVED_WAIT;
            if (wpd->extensionCallback) {
                wpd->extensionCallback(chan, WPAD_DEV_CORE);
            }
        }
    }

    if (wpd->infoDest) {
        memcpy(wpd->infoDest, &wpd->info, sizeof(WPADInfo));
        wpd->infoDest = NULL;
    }

    UpdateButtons(wpd, chan, report, status);

    if (wpd->resultCallback && wpd->waitingStatus) {
        wpd->resultCallback(chan, WPAD_ERR_NONE);
        wpd->resultCallback = NULL;
    }

    wpd->waitingStatus = FALSE;
    OSRestoreInterrupts(enabled);
}

static void ParseReadReport(u8 chan, u8* report, void* buffer) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    u16 address;
    u16 firstLow;
    u16 firstHigh;
    s16 offset;
    u8 size;
    s32 result;
    WPADStatus* status = (WPADStatus*)buffer;

    if (report[3] & 0x0F) {
        DEBUGPrint("read error happens!\n");
        wpd->readError = -1;
        if (wpd->resultCallback) {
            if (!wpd->extensionCallback || wpd->extensionCallback != (WPADExtensionCallback)wpd->resultCallback) {
                wpd->resultCallback(chan, WPAD_ERR_TRANSFER);
            }
            wpd->resultCallback = NULL;
        }
        wpd->status = WPAD_ERR_NONE;
    }

    size = (u8)((report[3] >> 4) + 1);
    address = (u16)((u16)((u16)report[4] << 8) & 0xFF00) | (u16)((u16)report[5] & 0x00FF);
    firstLow = (u16)(wpd->readAddress & 0xFFFF);
    firstHigh = (u16)((wpd->readAddress & 0xFFFF0000) >> 16);
    offset = (s16)(address - firstLow);

    if (address >= firstLow && address <= firstLow + wpd->readLength) {
        memcpy((u8*)wpd->readBuffer + offset, &report[6], size);

        if (firstLow + wpd->readLength == address + size) {
            DEBUGPrint("base addr: %08x\n", wpd->readAddress);
            DEBUGPrint("length   : %d\n", wpd->readLength);
            result = wpd->readError < 0 ? WPAD_ERR_TRANSFER : WPAD_ERR_NONE;
            DEBUGPrint("i2c = %04x\n", firstHigh);
            DEBUGPrint("enc = %d\n", wpd->cipher);

            if (firstHigh == (EXTENSION_BASE >> 16)) {
                DEBUGPrint("Access to extension register.\n");
                if (wpd->cipher == WPAD_CIPHER_FIRST_PARTY || wpd->cipher == WPAD_CIPHER_THIRD_PARTY) {
                    DEBUGPrint("Decode!!!!\n");
                    DEBUGPrint("    len = %d, addr = %04x\n", size, firstLow);
                    WPADiDecode(chan, wpd->readBuffer, size, firstLow);
                }
            }

            if ((wpd->readAddress == MEMORY_CALIBRATION && wpd->oldFirmware == FALSE) ||
                (wpd->readAddress == MEMORY_CALIBRATION_OLD && wpd->oldFirmware == TRUE)) {
                ReadCalibration(chan, result);
            }

            if (wpd->readAddress == EXTENSION_CALIBRATION) {
                ReadExtensionCalibration(chan, result);
            }

            if (wpd->readAddress == EXTENSION_TYPE) {
                ReadExtensionType(chan, result);
            }

            if (wpd->readAddress == MEMORY_GAME_INFO) {
                ReadGameInfo(chan, result, 0);
            }

            if (wpd->readAddress == MEMORY_GAME_INFO_COPY) {
                ReadGameInfo(chan, result, 1);
            }

            if (wpd->resultCallback) {
                wpd->resultCallback(chan, result);
                wpd->resultCallback = NULL;
            }

            wpd->status = WPAD_ERR_NONE;
        }
    } else {
        DEBUGPrint("received data is out of range!\n");
    }

    UpdateButtons(wpd, chan, report, status);
    OSRestoreInterrupts(enabled);
}

static void ParseAckReport(u8 chan, u8* report, void* buffer) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    WPADStatus* status = (WPADStatus*)buffer;
    u8 id;
    u8 error;
    s32 result;

    DEBUGPrint("Received ack!\n");
    UpdateButtons(wpd, chan, report, status);

    id = report[3];
    error = report[4];
    result = error == 0 ? WPAD_ERR_NONE : WPAD_ERR_TRANSFER;
    DEBUGPrint("ack --> report ID = %02x, error code = %d\n", id, error);

    if (wpd->lastReport == id) {
        if (wpd->resultCallback) {
            wpd->resultCallback(chan, result);
            wpd->resultCallback = NULL;
        }
        wpd->status = WPAD_ERR_NONE;
    } else {
        DEBUGPrint("invalid ack!\n");
    }

    OSRestoreInterrupts(enabled);
}

#define CLEAR_SPOT(i) \
    status[0]->obj[i].x = 0; \
    status[0]->obj[i].y = MAX_Y; \
    status[0]->obj[i].size = 0

static void ParsePointer(s32 chan, WPADStatus** status, u8 format, u8* data, u8 length) {
    WPADControlBlock* wpd = _wpdcb[chan];
    u8 i;
    u8 x;
    u8 y;
    u8 high;
    f32 fx;
    f32 fy;
    DPDObject* obj;

    if (wpd->dpdBusy) {
        status[0]->err = WPAD_ERR_INVALID;
        return;
    }

    if (format == WPAD_DPD_STANDARD) {
        // Three bytes per spot, with its size
        for (i = 0; i < WPAD_DPD_MAX_OBJECTS; i++) {
            if (i * 3 + 2 < length) {
                x = ((u8*)(data + i * 3))[0];
                y = ((u8*)(data + i * 3))[1];
                high = ((u8*)(data + i * 3))[2];
                status[0]->obj[i].x = (s16)((s16)(x & 0xFF) | (u16)(((u16)high & 0x30) << 4));
                status[0]->obj[i].y = (s16)(MAX_Y - (s16)((s16)(y & 0xFF) | (u16)(((u16)high & 0xC0) << 2)));
                status[0]->obj[i].size = (u16)(high & 0x0F);
                status[0]->obj[i].size = (u8)((f32)status[0]->obj[i].size * (f32)status[0]->obj[i].size * PI_F);
                if (status[0]->obj[i].size == 0 || status[0]->obj[i].x == MAX_X || status[0]->obj[i].y == MAX_Y) {
                    CLEAR_SPOT(i);
                }
                status[0]->obj[i].traceId = i;
            } else {
                CLEAR_SPOT(i);
                status[0]->obj[i].traceId = i;
            }
        }
    } else if (format == WPAD_DPD_BASIC) {
        // Five bytes per two spots, without the size
        for (i = 0; i < WPAD_DPD_MAX_OBJECTS; i++) {
            x = ((u8*)((u32)data + i * 3 - i / 2))[0];
            y = ((u8*)((u32)data + i * 3 - i / 2))[1];
            high = ((u8*)((u32)data + 5 * (i / 2)))[2];
            if (i % 2 == 0) {
                status[0]->obj[i].x = SPOT_X(x, high, 0x30, 4);
                status[0]->obj[i].y = SPOT_Y(y, high, 0xC0, 2);
            } else {
                status[0]->obj[i].x = SPOT_X(x, high, 0x03, 8);
                status[0]->obj[i].y = SPOT_Y(y, high, 0x0C, 6);
            }
            if (status[0]->obj[i].x == MAX_X || status[0]->obj[i].y == MAX_Y) {
                CLEAR_SPOT(i);
            } else {
                status[0]->obj[i].size = 12;
            }
            status[0]->obj[i].traceId = i;
        }
    }

    // Undo the offset and the roll of the camera
    for (i = 0; i < WPAD_DPD_MAX_OBJECTS; i++) {
        if (status[0]->obj[i].x != 0 || status[0]->obj[i].y != MAX_Y) {
            fx = (f32)status[0]->obj[i].x + sPointerOffsetX[chan] - sPointerCenterX[chan];
            fy = (f32)status[0]->obj[i].y + sPointerOffsetY[chan] - sPointerCenterY[chan];
            obj = &status[0]->obj[i];
            obj->x = (s16)(sPointerCenterX[chan] + (fx * (f32)cos(sPointerRoll[chan] * -1.0f) -
                                                    fy * (f32)sin(sPointerRoll[chan] * -1.0f)));
            status[0]->obj[i].y = sPointerCenterY[chan] + (fx * (f32)sin(sPointerRoll[chan] * -1.0f) +
                                                           fy * (f32)cos(sPointerRoll[chan] * -1.0f));
        }
    }
}

// Nine bytes per spot, with its bounds and brightness
static void ParsePointerFull(s32 chan, WPADStatusEx** status, u8 i, u8* data, u8 length) {
    (*status)->obj[i].x = (s16)((s16)(data[0] & 0xFF) | (u16)((u16)(data[2] & 0x30) << 4));
    (*status)->obj[i].y = (s16)(MAX_Y - (s16)((s16)(data[1] & 0xFF) | (u16)((u16)(data[2] & 0xC0) << 2)));
    (*status)->exp[i].pixel = (u16)((s16)((s16)(((u16)data[7] << 8) & 0xFF00) | (u16)(data[8] & 0xFF)) << 6);
    (*status)->exp[i].radius = (s8)(data[2] & 0x0F);
    (*status)->exp[i].rangeX1 = (s16)((s8)data[3] == -1 ? 0 : data[3]);
    (*status)->exp[i].rangeY1 = (s16)((s8)data[4] == -1 ? 0 : data[4]);
    (*status)->exp[i].rangeX2 = (s16)((s8)data[5] == -1 ? 0 : data[5]);
    (*status)->exp[i].rangeY2 = (s16)((s8)data[6] == -1 ? 0 : data[6]);
    (*status)->exp[i].rangeX1 = (s16)((*status)->exp[i].rangeX1 << 3);
    (*status)->exp[i].rangeY1 = (s16)(MAX_Y - (s16)((*status)->exp[i].rangeY1 << 3));
    (*status)->exp[i].rangeX2 = (s16)((*status)->exp[i].rangeX2 << 3);
    (*status)->exp[i].rangeY2 = (s16)(MAX_Y - (s16)((*status)->exp[i].rangeY2 << 3));
    (*status)->obj[i].size = (u16)((f32)(*status)->exp[i].radius * (f32)(*status)->exp[i].radius * PI_F);

    if ((*status)->obj[i].size == 0 || (*status)->obj[i].x == MAX_X || (*status)->obj[i].y == MAX_Y ||
        (*status)->exp[i].radius == 15) {
        (*status)->obj[i].x = 0;
        (*status)->obj[i].y = MAX_Y;
        (*status)->obj[i].size = 0;
        (*status)->exp[i].pixel = 0;
        (*status)->exp[i].radius = 0;
    }
    (*status)->obj[i].traceId = i;
}

#define ACC_VALUE(high, low, shift, mask) \
    ((s16)((s16)((s16)((s16)(high) << 2) & ~3) | (s16)((s16)(u16)((low) >> (shift)) & (mask))))

// Format 0 has all axes. The other ones are the halves in reports 3E and 3F, which split Z between them
static void ParseAcc(s32 chan, WPADStatus** status, u8 format, u8* data, u8 length) {
    WPADControlBlock* wpd = _wpdcb[chan];

    switch (format) {
        case 0:
            (*status)->accX = ACC_VALUE(data[2], data[0], 5, 3) - wpd->calibration.acc0G.x;
            (*status)->accY = ACC_VALUE(data[3], data[1], 4, 2) - wpd->calibration.acc0G.y;
            (*status)->accZ = ACC_VALUE(data[4], data[1], 5, 2) - wpd->calibration.acc0G.z;
            break;
        case 1:
            (*status)->accX = ACC_VALUE(data[2], data[0], 6, 2) - wpd->calibration.acc0G.x;
            (*status)->accZ |=
                (s16)((s16)((s16)((s16)data[1] << 3) & ~0xFF) | (s16)((s16)(u16)(data[0] << 1) & 0xC0));
            break;
        case 2:
            (*status)->accY = ACC_VALUE(data[2], data[0], 6, 2) - wpd->calibration.acc0G.y;
            (*status)->accZ |=
                (s16)((s16)((s16)((s16)data[1] >> 1) & 0x30) | (s16)((s16)(u16)(data[0] >> 3) & 0x0C));
            break;
    }
}

static s16 Clamp(s16 value, s16 min, s16 max) {
    s16 result = value;

    if (value < min) {
        result = min;
    }
    if (value > max) {
        result = max;
    }
    return result;
}

#define FS_ACC_VALUE(high, low, shift) \
    ((s16)((s16)((s16)((s16)(high) << 2) & ~3) | (s16)((s16)((low) >> (shift)) & 3)))

static void ParseFreestyle(s32 chan, WPADFSStatus** status, u8 mode, u8* data, u8 length) {
    WPADControlBlock* wpd = _wpdcb[chan];

    (*status)->fsStickX = (s8)data[0];
    (*status)->fsStickY = (s8)data[1];
    (*status)->fsAccX = FS_ACC_VALUE(data[2], data[5], 2) - wpd->extensionCalibration.fs.acc0G.x;
    (*status)->fsAccY = FS_ACC_VALUE(data[3], data[5], 4) - wpd->extensionCalibration.fs.acc0G.y;
    (*status)->fsAccZ = FS_ACC_VALUE(data[4], data[5], 6) - wpd->extensionCalibration.fs.acc0G.z;
    (*status)->button |= (u16)(((u16)~data[5] << 13) & FS_BUTTON_MASK);

    // The first position after connecting is the center
    if (!wpd->stickOriginSet) {
        wpd->stickOriginSet = TRUE;
        wpd->extensionCalibration.fs.stick.x = (*status)->fsStickX;
        wpd->extensionCalibration.fs.stick.y = (*status)->fsStickY;
    }

    (*status)->fsStickX =
        (s8)Clamp((u8)(*status)->fsStickX - (u8)wpd->extensionCalibration.fs.stick.x, STICK_MIN, STICK_MAX);
    (*status)->fsStickY =
        (s8)Clamp((u8)(*status)->fsStickY - (u8)wpd->extensionCalibration.fs.stick.y, STICK_MIN, STICK_MAX);
}

#define CL_BUTTONS(high, low) ((u16)((u16)(((u16)((u16)(high) << 8) & 0xFF00) | (u8)(low)) ^ 0xFFFF))
#define CL_STICK_VALUE(high, low) (s16)((s16)((s16)(high) << 2) & ~3) | (s16)((s16)(low) & 3)

static void ParseClassic(s32 chan, WPADCLStatus** status, u8 mode, u8* data, u8 length) {
    WPADControlBlock* wpd = _wpdcb[chan];

    switch (mode) {
        case WPAD_DEV_MODE_CLASSIC_EXTENDED:
            (*status)->clLStickX = CL_STICK_VALUE(data[0], data[4]);
            (*status)->clRStickX = CL_STICK_VALUE(data[1], (s16)data[4] >> 2);
            (*status)->clLStickY = CL_STICK_VALUE(data[2], (s16)data[4] >> 4);
            (*status)->clRStickY = CL_STICK_VALUE(data[3], (s16)data[4] >> 6);
            (*status)->clTriggerL = data[5];
            (*status)->clTriggerR = (u8)(length < 9 ? 0 : data[6]);
            (*status)->clButton = (u16)(length < 9 ? 0 : CL_BUTTONS(data[7], data[8]));
            break;
        case WPAD_DEV_MODE_CLASSIC_STANDARD:
            (*status)->clLStickX = (s16)((s16)(data[0] & 0xFF) << 2);
            (*status)->clRStickX = (s16)((s16)(data[1] & 0xFF) << 2);
            (*status)->clLStickY = (s16)((s16)(data[2] & 0xFF) << 2);
            (*status)->clRStickY = (s16)((s16)(data[3] & 0xFF) << 2);
            (*status)->clTriggerL = data[4];
            (*status)->clTriggerR = data[5];
            (*status)->clButton = (u16)(length < 8 ? 0 : CL_BUTTONS(data[6], data[7]));
            break;
        default:
            (*status)->clLStickX = (s16)((s16)(data[0] & 0x3F) << 4);
            (*status)->clLStickY = (s16)((s16)(data[1] & 0x3F) << 4);
            (*status)->clRStickX = (s16)((s16)((s16)((s16)((s16)data[0] >> 3) & 0x18) |
                                               (s16)((s16)((s16)data[1] >> 5) & 0x06) |
                                               (s16)((s16)((s16)data[2] >> 7) & 0x01))
                                         << 5);
            (*status)->clRStickY = (s16)((s16)(data[2] & 0x1F) << 5);
            (*status)->clTriggerL =
                (u8)((u8)((u8)((u8)(data[2] >> 2) & 0x18) | (u8)((u8)(data[3] >> 5) & 0x07)) << 3);
            (*status)->clTriggerR = (u8)((u8)(data[3] & 0x1F) << 3);
            (*status)->clButton = CL_BUTTONS(data[4], data[5]);
            break;
    }

    // Guitars and drums only have the left stick
    if (wpd->devType == WPAD_DEV_CLASSIC) {
        (*status)->clLStickX -= CL_STICK_CENTER;
        (*status)->clLStickY -= CL_STICK_CENTER;
        (*status)->clRStickX -= CL_STICK_CENTER;
        (*status)->clRStickY -= CL_STICK_CENTER;
    } else {
        (*status)->clLStickX -= CL_STICK_CENTER;
        (*status)->clLStickY -= CL_STICK_CENTER;
    }

    if (!wpd->stickOriginSet) {
        wpd->stickOriginSet = TRUE;
        wpd->extensionCalibration.cl.left.x = (*status)->clLStickX;
        wpd->extensionCalibration.cl.left.y = (*status)->clLStickY;
        if (wpd->devType == WPAD_DEV_CLASSIC) {
            wpd->extensionCalibration.cl.right.x = (*status)->clRStickX;
            wpd->extensionCalibration.cl.right.y = (*status)->clRStickY;
            wpd->extensionCalibration.cl.triggerL = (*status)->clTriggerL;
            wpd->extensionCalibration.cl.triggerR = (*status)->clTriggerR;
        } else {
            wpd->extensionCalibration.cl.right.x = 0;
            wpd->extensionCalibration.cl.right.y = 0;
            wpd->extensionCalibration.cl.triggerL = 0;
            wpd->extensionCalibration.cl.triggerR = 0;
        }
    }

    (*status)->clLStickX =
        Clamp((*status)->clLStickX - wpd->extensionCalibration.cl.left.x, CL_STICK_MIN, CL_STICK_MAX);
    (*status)->clLStickY =
        Clamp((*status)->clLStickY - wpd->extensionCalibration.cl.left.y, CL_STICK_MIN, CL_STICK_MAX);

    if (wpd->devType == WPAD_DEV_CLASSIC) {
        (*status)->clRStickX =
            Clamp((*status)->clRStickX - wpd->extensionCalibration.cl.right.x, CL_STICK_MIN, CL_STICK_MAX);
        (*status)->clRStickY =
            Clamp((*status)->clRStickY - wpd->extensionCalibration.cl.right.y, CL_STICK_MIN, CL_STICK_MAX);
        (*status)->clTriggerL = (u8)Clamp((*status)->clTriggerL - wpd->extensionCalibration.cl.triggerL, 0, 255);
        (*status)->clTriggerR = (u8)Clamp((*status)->clTriggerR - wpd->extensionCalibration.cl.triggerR, 0, 255);
    }

    if (sClassicCompatible[chan]) {
        (*status)->clRStickX = 0;
        (*status)->clRStickY = 0;
        (*status)->clTriggerL = 0;
        (*status)->clTriggerR = 0;
    }
}

static void ParseTrain(s32 chan, WPADTRStatus** status, u8 mode, u8* data, u8 length) {
    WPADTRStatus* train = *status;

    train->brake = data[2];
    train->mascon = data[3];
    train->trButton = CL_BUTTONS(data[6], data[7]);
}

#define VS_VALUE(high, low, shift) \
    (u16)((u16)((u16)(high) << 2) & 0xFFFC) | (u16)((u16)((low) >> (shift)) & 3)

static void ParseVitality(s32 chan, WPADVSStatus** status, u8 format, u8* data, u8 length) {
    (*status)->lastSampleCount = data[0];
    (*status)->lastSamples[0] = VS_VALUE(data[1], data[6], 6);
    (*status)->lastSamples[1] = VS_VALUE(data[2], data[6], 4);
    (*status)->lastSamples[2] = VS_VALUE(data[3], data[6], 2);
    (*status)->lastSamples[3] = VS_VALUE(data[4], data[6], 0);
    (*status)->lastSamples[4] = VS_VALUE(data[5], data[7], 6);
    (*status)->sampleCount = data[8];
    (*status)->samples[0] = VS_VALUE(data[9], data[14], 6);
    (*status)->samples[1] = VS_VALUE(data[10], data[14], 4);
    (*status)->samples[2] = VS_VALUE(data[11], data[14], 2);
    (*status)->samples[3] = VS_VALUE(data[12], data[14], 0);
    (*status)->samples[4] = VS_VALUE(data[13], data[15], 6);
    (*status)->baseline = (u16)((u16)((u16)((u16)data[7] << 4) & 0xF3F0)) | (u16)((u16)(data[15] >> 2) & 0x000F);
    (*status)->state = (u8)(data[15] & 3);

    if (length < 21) {
        (*status)->level = 0;
        (*status)->extra[0] = 0;
        (*status)->extra[1] = 0;
        (*status)->extra[2] = 0;
    } else {
        (*status)->level = VS_VALUE(data[16], data[17], 6);
        (*status)->extra[0] = (u8)(data[18] & 7);
        (*status)->extra[1] = data[19];
        (*status)->extra[2] = data[20];
    }
}

#define NEAR_EMPTY(report) ((u8)(((report)[1] & 0x80) >> 7))

// A report without the data that the game asked for is not valid
#define SET_ERROR(valid) \
    if (valid) { \
        status->err = WPAD_ERR_NONE; \
    } else { \
        status->err = WPAD_ERR_INVALID; \
    }

#define DECODE_EXTENSION(start, length) \
    memcpy(sEncryptedData, &report[start], length); \
    WPADiDecode(chan, &report[start], length, 0)

#define CHECK_EXTENSION(length) \
    if (memcmp(sEncryptedData, sNoData, length) == 0 && status->err == WPAD_ERR_NONE) { \
        status->err = WPAD_ERR_CORRUPTED; \
    }

// Buttons
static void ParseReport30(u8 chan, u8* report, void* buffer) {
    WPADControlBlock* wpd = _wpdcb[chan];
    WPADStatus* status = (WPADStatus*)buffer;

    status->button = GET_BUTTONS(report[2], report[1]);
    status->dev = wpd->devType;
    SET_ERROR(wpd->dataFormat == WPAD_FMT_CORE);
    wpd->info.nearEmpty = NEAR_EMPTY(report);
}

// Buttons and accelerometer
static void ParseReport31(u8 chan, u8* report, void* buffer) {
    WPADControlBlock* wpd = _wpdcb[chan];
    WPADStatus* status = (WPADStatus*)buffer;

    status->button = GET_BUTTONS(report[2], report[1]);
    status->dev = wpd->devType;
    SET_ERROR(wpd->dataFormat == WPAD_FMT_CORE || wpd->dataFormat == WPAD_FMT_CORE_ACC);
    wpd->info.nearEmpty = NEAR_EMPTY(report);
    ParseAcc(chan, &status, 0, &report[1], 0);
}

// Buttons and 8 bytes of the extension
static void ParseReport32(u8 chan, u8* report, void* buffer) {
    WPADControlBlock* wpd = _wpdcb[chan];
    WPADStatus* status = (WPADStatus*)buffer;

    status->button = GET_BUTTONS(report[2], report[1]);
    SET_ERROR(wpd->dataFormat == WPAD_FMT_CORE || wpd->dataFormat == WPAD_FMT_FREESTYLE ||
              wpd->dataFormat == WPAD_FMT_CLASSIC || wpd->dataFormat == WPAD_FMT_TRAIN);
    status->dev = wpd->devType;
    wpd->info.nearEmpty = NEAR_EMPTY(report);
    DECODE_EXTENSION(3, 8);

    if (wpd->info.attach) {
        if (wpd->devType == WPAD_DEV_FREESTYLE) {
            ParseFreestyle(chan, (WPADFSStatus**)&buffer, wpd->devMode, &report[3], 8);
        } else if (wpd->devType == WPAD_DEV_CLASSIC) {
            ParseClassic(chan, (WPADCLStatus**)&buffer, wpd->devMode, &report[3], 8);
        } else if (wpd->devType == WPAD_DEV_TRAIN) {
            ParseTrain(chan, (WPADTRStatus**)&buffer, wpd->devMode, &report[3], 8);
        }
        CHECK_EXTENSION(8);
    }
}

// Buttons, accelerometer and pointer
static void ParseReport33(u8 chan, u8* report, void* buffer) {
    WPADControlBlock* wpd = _wpdcb[chan];
    WPADStatus* status = (WPADStatus*)buffer;

    status->button = GET_BUTTONS(report[2], report[1]);
    status->dev = wpd->devType;
    SET_ERROR(wpd->dataFormat == WPAD_FMT_CORE || wpd->dataFormat == WPAD_FMT_CORE_ACC ||
              wpd->dataFormat == WPAD_FMT_CORE_ACC_DPD);
    wpd->info.nearEmpty = NEAR_EMPTY(report);
    ParseAcc(chan, &status, 0, &report[1], 0);
    ParsePointer(chan, &status, wpd->dpdFormat, &report[6], 12);
}

// Buttons and 19 bytes of the extension. The balance board uses it
static void ParseReport34(u8 chan, u8* report, void* buffer) {
    WPADControlBlock* wpd = _wpdcb[chan];
    WPADBLStatus* status = (WPADBLStatus*)buffer;
    int battery;

    status->button = GET_BUTTONS(report[2], report[1]);
    SET_ERROR(wpd->dataFormat == WPAD_FMT_BALANCE_CHECKER);
    status->dev = wpd->devType;
    wpd->info.nearEmpty = NEAR_EMPTY(report);
    DECODE_EXTENSION(3, 19);

    if (wpd->info.attach) {
        if (wpd->devType == WPAD_DEV_BALANCE_CHECKER) {
            status->press[0] = (u16)((u16)(report[3] << 8) & 0xFF00) | (u16)(report[4] & 0x00FF);
            status->press[1] = (u16)((u16)(report[5] << 8) & 0xFF00) | (u16)(report[6] & 0x00FF);
            status->press[2] = (u16)((u16)(report[7] << 8) & 0xFF00) | (u16)(report[8] & 0x00FF);
            status->press[3] = (u16)((u16)(report[9] << 8) & 0xFF00) | (u16)(report[10] & 0x00FF);
            status->temp = (s8)report[11];
            status->battery = report[13];

            battery = status->battery << 1;
            if (battery >= 260) {
                wpd->boardBattery = WPAD_BATTERY_LEVEL_MAX;
            } else if (battery < 260 && battery >= 250) {
                wpd->boardBattery = WPAD_BATTERY_LEVEL_HIGH;
            } else if (battery < 250 && battery >= 240) {
                wpd->boardBattery = WPAD_BATTERY_LEVEL_MEDIUM;
            } else if (battery < 240 && battery >= 212) {
                wpd->boardBattery = WPAD_BATTERY_LEVEL_LOW;
            } else {
                wpd->boardBattery = WPAD_BATTERY_LEVEL_CRITICAL;
            }

            if (!wpd->stickOriginSet) {
                wpd->stickOriginSet = TRUE;
            }
        }
        CHECK_EXTENSION(19);
    }
}

// Buttons, accelerometer and 16 bytes of the extension
static void ParseReport35(u8 chan, u8* report, void* buffer) {
    WPADControlBlock* wpd = _wpdcb[chan];
    WPADStatus* status = (WPADStatus*)buffer;

    status->button = GET_BUTTONS(report[2], report[1]);
    SET_ERROR(wpd->dataFormat == WPAD_FMT_CORE || wpd->dataFormat == WPAD_FMT_CORE_ACC ||
              wpd->dataFormat == WPAD_FMT_FREESTYLE || wpd->dataFormat == WPAD_FMT_FREESTYLE_ACC ||
              wpd->dataFormat == WPAD_FMT_CLASSIC || wpd->dataFormat == WPAD_FMT_CLASSIC_ACC ||
              wpd->dataFormat == WPAD_FMT_VSM);
    status->dev = wpd->devType;
    wpd->info.nearEmpty = NEAR_EMPTY(report);
    ParseAcc(chan, &status, 0, &report[1], 0);
    DECODE_EXTENSION(6, 16);

    if (wpd->info.attach) {
        if (wpd->devType == WPAD_DEV_FREESTYLE) {
            ParseFreestyle(chan, (WPADFSStatus**)&buffer, wpd->devMode, &report[6], 16);
        } else if (wpd->devType == WPAD_DEV_CLASSIC) {
            ParseClassic(chan, (WPADCLStatus**)&buffer, wpd->devMode, &report[6], 16);
        } else if (wpd->devType == WPAD_DEV_VSM) {
            ParseVitality(chan, (WPADVSStatus**)&buffer, (u8)wpd->dataFormat, &report[6], 16);
        }
        CHECK_EXTENSION(16);
    }
}

// Buttons, pointer and 9 bytes of the extension. No data format uses it
static void ParseReport36(u8 chan, u8* report, void* buffer) {
    WPADControlBlock* wpd = _wpdcb[chan];
    WPADStatus* status = (WPADStatus*)buffer;

    status->button = GET_BUTTONS(report[2], report[1]);
    status->err = WPAD_ERR_INVALID;
    status->dev = wpd->devType;
    wpd->info.nearEmpty = NEAR_EMPTY(report);
    ParsePointer(chan, &status, wpd->dpdFormat, &report[3], 10);
    DECODE_EXTENSION(13, 9);

    if (wpd->info.attach) {
        CHECK_EXTENSION(9);
    }
}

// Buttons, accelerometer, pointer and 6 bytes of the extension
static void ParseReport37(u8 chan, u8* report, void* buffer) {
    WPADControlBlock* wpd = _wpdcb[chan];
    WPADStatus* status = (WPADStatus*)buffer;

    status->button = GET_BUTTONS(report[2], report[1]);
    SET_ERROR(wpd->dataFormat == WPAD_FMT_CORE || wpd->dataFormat == WPAD_FMT_CORE_ACC ||
              wpd->dataFormat == WPAD_FMT_CORE_ACC_DPD || wpd->dataFormat == WPAD_FMT_FREESTYLE ||
              wpd->dataFormat == WPAD_FMT_FREESTYLE_ACC || wpd->dataFormat == WPAD_FMT_FREESTYLE_ACC_DPD ||
              wpd->dataFormat == WPAD_FMT_CLASSIC || wpd->dataFormat == WPAD_FMT_CLASSIC_ACC ||
              wpd->dataFormat == WPAD_FMT_CLASSIC_ACC_DPD || wpd->dataFormat == WPAD_FMT_GUITAR ||
              wpd->dataFormat == WPAD_FMT_DRUM);
    status->dev = wpd->devType;
    wpd->info.nearEmpty = NEAR_EMPTY(report);
    ParseAcc(chan, &status, 0, &report[1], 0);
    ParsePointer(chan, &status, wpd->dpdFormat, &report[6], 10);
    DECODE_EXTENSION(16, 6);

    if (wpd->info.attach) {
        if (wpd->devType == WPAD_DEV_FREESTYLE) {
            ParseFreestyle(chan, (WPADFSStatus**)&buffer, wpd->devMode, &report[16], 6);
        } else if (wpd->devType == WPAD_DEV_CLASSIC || wpd->devType == WPAD_DEV_GUITAR ||
                   wpd->devType == WPAD_DEV_DRUM) {
            ParseClassic(chan, (WPADCLStatus**)&buffer, wpd->devMode, &report[16], 6);
        }
        CHECK_EXTENSION(6);
    }
}

// 21 bytes of the extension
static void ParseReport3D(u8 chan, u8* report, void* buffer) {
    WPADControlBlock* wpd = _wpdcb[chan];
    WPADStatus* status = (WPADStatus*)buffer;

    SET_ERROR(wpd->dataFormat == WPAD_FMT_VSM_EXTENDED);
    status->dev = wpd->devType;
    DECODE_EXTENSION(1, 21);

    if (wpd->info.attach) {
        if (wpd->devType == WPAD_DEV_VSM) {
            ParseVitality(chan, (WPADVSStatus**)&buffer, (u8)wpd->dataFormat, &report[1], 21);
        }
        CHECK_EXTENSION(21);
    }
}

// Reports 3E and 3F are the two halves of the buttons, the accelerometer and the full pointer data
#define PARSE_HALF(accFormat, firstSpot) \
    if (sHalf3EReceived[chan] == 0 && sHalf3FReceived[chan] == 0) { \
        memset(status, 0, WPAD_RX_BUFFER_SIZE); \
    } \
    status->button = GET_BUTTONS(report[2], report[1]); \
    SET_ERROR(wpd->dataFormat == WPAD_FMT_CORE || wpd->dataFormat == WPAD_FMT_CORE_ACC || \
              wpd->dataFormat == WPAD_FMT_CORE_ACC_DPD_FULL); \
    status->dev = wpd->devType; \
    wpd->info.nearEmpty = FALSE; \
    ParseAcc(chan, &status, accFormat, &report[1], 0); \
    ParsePointerFull(chan, (WPADStatusEx**)&buffer, firstSpot, &report[4], 0); \
    ParsePointerFull(chan, (WPADStatusEx**)&buffer, (firstSpot) + 1, &report[13], 0)

#define FINISH_HALF(received) \
    enabled = OSDisableInterrupts(); \
    received[chan] = 1; \
    if (sHalf3EReceived[chan] && sHalf3FReceived[chan]) { \
        status->accZ -= wpd->calibration.acc0G.z; \
        wpd->rxIndex = (u8)(wpd->rxIndex ? 0 : 1); \
        sHalf3EReceived[chan] = sHalf3FReceived[chan] = 0; \
    } \
    OSRestoreInterrupts(enabled)

static void ParseReport3E(u8 chan, u8* report, void* buffer) {
    WPADStatus* status = (WPADStatus*)buffer;
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled;

    PARSE_HALF(1, 0);
    FINISH_HALF(sHalf3EReceived);
}

static void ParseReport3F(u8 chan, u8* report, void* buffer) {
    WPADStatus* status = (WPADStatus*)buffer;
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled;

    PARSE_HALF(2, 2);
    FINISH_HALF(sHalf3FReceived);
}

static void IgnoreReport(u8 chan, u8* report, void* buffer) {}
