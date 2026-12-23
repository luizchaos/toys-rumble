#include "revolution/sc.h"

#define MAX_DISPLAY_OFFSET 32

// Seconds added to the hardware clock when no bias was saved
#define DEFAULT_COUNTER_BIAS 189388800

#define MIN_DPD_SENSIBILITY 1
#define MAX_DPD_SENSIBILITY 5
#define DEFAULT_DPD_SENSIBILITY 2

#define MAX_SPEAKER_VOLUME 127
#define DEFAULT_SPEAKER_VOLUME 89

u8 SCGetAspectRatio(void) {
    u8 value;

    if (!SCFindU8Item(&value, SC_ITEM_IPL_ASPECT_RATIO)) {
        value = SC_ASPECT_RATIO_4_3;
    } else {
        if (value != SC_ASPECT_RATIO_16_9) {
            value = SC_ASPECT_RATIO_4_3;
        }
    }
    return value;
}

s8 SCGetDisplayOffsetH(void) {
    s8 offset;

    if (!SCFindS8Item(&offset, SC_ITEM_IPL_DISPLAY_OFFSET_H)) {
        offset = 0;
    } else {
        if (offset < -MAX_DISPLAY_OFFSET) {
            offset = -MAX_DISPLAY_OFFSET;
        } else if (offset > MAX_DISPLAY_OFFSET) {
            offset = MAX_DISPLAY_OFFSET;
        }
    }
    offset &= ~1;
    return offset;
}

u8 SCGetEuRgb60Mode(void) {
    u8 value;

    if (!SCFindU8Item(&value, SC_ITEM_IPL_EURGB60_MODE)) {
        value = 0;
    } else {
        if (value != 1) {
            value = 0;
        }
    }
    return value;
}

BOOL SCGetIdleMode(SCIdleModeInfo* info) {
    return SCFindByteArrayItem(info, sizeof(*info), SC_ITEM_IPL_IDLE_MODE);
}

u8 SCGetLanguage(void) {
    u8 language;
    s8 area;

    if (!SCFindU8Item(&language, SC_ITEM_IPL_LANGUAGE)) {
        area = SCGetProductArea();
        if (area == SC_AREA_JPN) {
            language = SC_LANG_JAPANESE;
        } else {
            language = SC_LANG_ENGLISH;
        }
    } else {
        if (language > SC_LANG_KOREAN) {
            language = SC_LANG_ENGLISH;
        }
    }
    return language;
}

u8 SCGetScreenSaverMode(void) {
    u8 value;

    if (!SCFindU8Item(&value, SC_ITEM_IPL_SCREEN_SAVER_MODE)) {
        value = 1;
    } else {
        if (value != 1) {
            value = 0;
        }
    }
    return value;
}

u8 SCGetSoundMode(void) {
    u8 value;

    if (!SCFindU8Item(&value, SC_ITEM_IPL_SOUND_MODE)) {
        value = SC_SOUND_MODE_STEREO;
    } else {
        if (value != SC_SOUND_MODE_MONO && value != SC_SOUND_MODE_STEREO && value != SC_SOUND_MODE_SURROUND) {
            value = SC_SOUND_MODE_STEREO;
        }
    }
    return value;
}

u32 SCGetCounterBias(void) {
    u32 bias;

    if (!SCFindU32Item(&bias, SC_ITEM_IPL_COUNTER_BIAS)) {
        bias = DEFAULT_COUNTER_BIAS;
    }
    return bias;
}

BOOL SCGetBtDeviceInfoArray(SCBtDeviceInfoArray* array) {
    return SCFindByteArrayItem(array, sizeof(*array), SC_ITEM_BT_DEVICE_INFO);
}

BOOL SCSetBtDeviceInfoArray(const SCBtDeviceInfoArray* array) {
    return SCReplaceByteArrayItem(array, sizeof(*array), SC_ITEM_BT_DEVICE_INFO);
}

BOOL SCGetBtCmpDevInfoArray(SCBtCmpDevInfoArray* array) {
    return SCFindByteArrayItem(array, sizeof(*array), SC_ITEM_BT_COMPACT_DEVICE_INFO);
}

BOOL SCSetBtCmpDevInfoArray(const SCBtCmpDevInfoArray* array) {
    return SCReplaceByteArrayItem(array, sizeof(*array), SC_ITEM_BT_COMPACT_DEVICE_INFO);
}

u32 SCGetBtDpdSensibility(void) {
    u32 sensibility;

    if (!SCFindU32Item(&sensibility, SC_ITEM_BT_DPD_SENSIBILITY)) {
        sensibility = DEFAULT_DPD_SENSIBILITY;
    } else {
        if (sensibility < MIN_DPD_SENSIBILITY) {
            sensibility = MIN_DPD_SENSIBILITY;
        } else if (sensibility > MAX_DPD_SENSIBILITY) {
            sensibility = MAX_DPD_SENSIBILITY;
        }
    }
    return sensibility;
}

u8 SCGetWpadMotorMode(void) {
    u8 value;

    if (!SCFindU8Item(&value, SC_ITEM_BT_MOTOR_MODE)) {
        value = 1;
    } else {
        if (value != 1) {
            value = 0;
        }
    }
    return value;
}

BOOL SCSetWpadMotorMode(u8 mode) {
    return SCReplaceU8Item(mode, SC_ITEM_BT_MOTOR_MODE);
}

u8 SCGetWpadSensorBarPosition(void) {
    u8 value;

    if (!SCFindU8Item(&value, SC_ITEM_BT_SENSOR_BAR_POSITION)) {
        value = 0;
    } else {
        if (value != 1) {
            value = 0;
        }
    }
    return value;
}

u8 SCGetWpadSpeakerVolume(void) {
    u8 value;

    if (!SCFindU8Item(&value, SC_ITEM_BT_SPEAKER_VOLUME)) {
        value = DEFAULT_SPEAKER_VOLUME;
    } else {
        if (value > MAX_SPEAKER_VOLUME) {
            value = MAX_SPEAKER_VOLUME;
        }
    }
    return value;
}

BOOL SCSetWpadSpeakerVolume(u8 volume) {
    return SCReplaceU8Item(volume, SC_ITEM_BT_SPEAKER_VOLUME);
}
