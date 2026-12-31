#include <string.h>

#include "revolution/ax.h"
#include "revolution/hbm/mix.h"
#include "revolution/os.h"
#include "revolution/os/OSInterrupt.h"

#define MAX_CHANNELS 16

// Volumes in tenths of a decibel
#define SILENCE -904
#define VOLUME_MAX 60

// A volume changes little by little in a frame, and in the next one it stays at the new value
enum {
    MODE_MIX_CHANGING = 1 << 31,
    MODE_NEW_MIX = 1 << 30,
    MODE_INPUT_CHANGING = 1 << 29,
    MODE_NEW_INPUT = 1 << 28,
};

typedef struct HBMMIXChannel {
    AXVPB* axvpb;
    u32 mode;
    int input;
    int auxA;
    int pan;
    int fader;
    // Attenuations of the pan
    int l;
    int r;
    int f;
    int b;
    int l1;
    int r1;
    // Volumes of the mix, now and at the end of the frame
    u16 v;
    u16 v1;
    u16 vL;
    u16 vL1;
    u16 vR;
    u16 vR1;
    u16 vS;
    u16 vS1;
    u16 vAL;
    u16 vAL1;
    u16 vAR;
    u16 vAR1;
    u16 vAS;
    u16 vAS1;
    u16 vBL;
    u16 vBL1;
    u16 vBR;
    u16 vBR1;
    u16 vBS;
    u16 vBS1;
    u16 vCL;
    u16 vCL1;
    u16 vCR;
    u16 vCR1;
    u16 vCS;
    u16 vCS1;
} HBMMIXChannel;

// From SILENCE to VOLUME_MAX. 32768 is the original volume.
static u16 __HBMMIXVolumeTable[965] = {
    0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    9, 9, 9, 9, 9, 9, 9, 9, 9, 10, 10, 10, 10, 10, 10, 10,
    10, 10, 11, 11, 11, 11, 11, 11, 11, 12, 12, 12, 12, 12, 12, 12,
    13, 13, 13, 13, 13, 13, 13, 14, 14, 14, 14, 14, 14, 15, 15, 15,
    15, 15, 16, 16, 16, 16, 16, 17, 17, 17, 17, 17, 18, 18, 18, 18,
    18, 19, 19, 19, 19, 19, 20, 20, 20, 20, 21, 21, 21, 21, 22, 22,
    22, 22, 23, 23, 23, 24, 24, 24, 24, 25, 25, 25, 26, 26, 26, 26,
    27, 27, 27, 28, 28, 28, 29, 29, 29, 30, 30, 30, 31, 31, 32, 32,
    32, 33, 33, 33, 34, 34, 35, 35, 35, 36, 36, 37, 37, 38, 38, 38,
    39, 39, 40, 40, 41, 41, 42, 42, 43, 43, 44, 44, 45, 45, 46, 46,
    47, 47, 48, 49, 49, 50, 50, 51, 51, 52, 53, 53, 54, 55, 55, 56,
    56, 57, 58, 58, 59, 60, 61, 61, 62, 63, 63, 64, 65, 66, 66, 67,
    68, 69, 70, 70, 71, 72, 73, 74, 75, 75, 76, 77, 78, 79, 80, 81,
    82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97,
    98, 100, 101, 102, 103, 104, 106, 107, 108, 109, 111, 112, 113, 114, 116, 117,
    118, 120, 121, 123, 124, 126, 127, 128, 130, 131, 133, 135, 136, 138, 139, 141,
    143, 144, 146, 148, 149, 151, 153, 155, 156, 158, 160, 162, 164, 166, 168, 170,
    171, 173, 175, 178, 180, 182, 184, 186, 188, 190, 192, 195, 197, 199, 202, 204,
    206, 209, 211, 214, 216, 219, 221, 224, 226, 229, 231, 234, 237, 240, 242, 245,
    248, 251, 254, 257, 260, 263, 266, 269, 272, 275, 278, 282, 285, 288, 292, 295,
    298, 302, 305, 309, 312, 316, 320, 323, 327, 331, 335, 339, 343, 347, 351, 355,
    359, 363, 367, 371, 376, 380, 384, 389, 393, 398, 403, 407, 412, 417, 422, 427,
    431, 436, 442, 447, 452, 457, 462, 468, 473, 479, 484, 490, 495, 501, 507, 513,
    519, 525, 531, 537, 543, 550, 556, 562, 569, 576, 582, 589, 596, 603, 610, 617,
    624, 631, 638, 646, 653, 661, 669, 676, 684, 692, 700, 708, 716, 725, 733, 742,
    750, 759, 768, 777, 786, 795, 804, 813, 823, 832, 842, 852, 861, 871, 881, 892,
    902, 912, 923, 934, 945, 955, 967, 978, 989, 1001, 1012, 1024, 1036, 1048, 1060, 1072,
    1085, 1097, 1110, 1123, 1136, 1149, 1162, 1176, 1189, 1203, 1217, 1231, 1245, 1260, 1274, 1289,
    1304, 1319, 1334, 1350, 1365, 1381, 1397, 1414, 1430, 1446, 1463, 1480, 1497, 1515, 1532, 1550,
    1568, 1586, 1604, 1623, 1642, 1661, 1680, 1700, 1719, 1739, 1759, 1780, 1800, 1821, 1842, 1864,
    1885, 1907, 1929, 1951, 1974, 1997, 2020, 2043, 2067, 2091, 2115, 2140, 2164, 2190, 2215, 2241,
    2266, 2293, 2319, 2346, 2373, 2401, 2429, 2457, 2485, 2514, 2543, 2573, 2602, 2632, 2663, 2694,
    2725, 2757, 2789, 2821, 2853, 2887, 2920, 2954, 2988, 3023, 3058, 3093, 3129, 3165, 3202, 3239,
    3276, 3314, 3353, 3391, 3431, 3470, 3511, 3551, 3592, 3634, 3676, 3719, 3762, 3805, 3849, 3894,
    3939, 3985, 4031, 4078, 4125, 4173, 4221, 4270, 4319, 4369, 4420, 4471, 4523, 4575, 4628, 4682,
    4736, 4791, 4846, 4902, 4959, 5017, 5075, 5133, 5193, 5253, 5314, 5375, 5438, 5501, 5564, 5629,
    5694, 5760, 5827, 5894, 5962, 6031, 6101, 6172, 6243, 6316, 6389, 6463, 6538, 6613, 6690, 6767,
    6846, 6925, 7005, 7086, 7168, 7251, 7335, 7420, 7506, 7593, 7681, 7770, 7860, 7951, 8043, 8136,
    8230, 8326, 8422, 8520, 8618, 8718, 8819, 8921, 9025, 9129, 9235, 9342, 9450, 9559, 9670, 9782,
    9895, 10010, 10126, 10243, 10362, 10482, 10603, 10726, 10850, 10976, 11103, 11231, 11361, 11493, 11626, 11761,
    11897, 12035, 12174, 12315, 12458, 12602, 12748, 12895, 13045, 13196, 13349, 13503, 13659, 13818, 13978, 14140,
    14303, 14469, 14636, 14806, 14977, 15151, 15326, 15504, 15683, 15865, 16049, 16234, 16422, 16613, 16805, 17000,
    17196, 17396, 17597, 17801, 18007, 18215, 18426, 18640, 18856, 19074, 19295, 19518, 19744, 19973, 20204, 20438,
    20675, 20914, 21156, 21401, 21649, 21900, 22153, 22410, 22669, 22932, 23197, 23466, 23738, 24013, 24291, 24572,
    24857, 25144, 25436, 25730, 26028, 26329, 26634, 26943, 27255, 27570, 27890, 28213, 28539, 28870, 29204, 29542,
    29884, 30230, 30580, 30934, 31293, 31655, 32022, 32392, 32767, 33147, 33531, 33919, 34312, 34709, 35111, 35518,
    35929, 36345, 36766, 37192, 37622, 38058, 38499, 38944, 39395, 39851, 40313, 40780, 41252, 41730, 42213, 42702,
    43196, 43696, 44202, 44714, 45232, 45756, 46286, 46821, 47364, 47912, 48467, 49028, 49596, 50170, 50751, 51339,
    51933, 52535, 53143, 53758, 54381, 55011, 55648, 56292, 56944, 57603, 58270, 58945, 59627, 60318, 61016, 61723,
    62438, 63161, 63892, 64632, 65380,
};

static int __HBMMIXPanTable[128] = {
    0, 0, -1, -1, -1, -2, -2, -2, -3, -3, -4, -4, -4, -5, -5, -5, -6, -6, -7, -7, -7, -8, -8, -9, -9, -10, -10, -10,
    -11, -11, -12, -12, -13, -13, -14, -14, -14, -15, -15, -16, -16, -17, -17, -18, -18, -19, -20, -20, -21, -21, -22,
    -22, -23, -23, -24, -25, -25, -26, -26, -27, -28, -28, -29, -30, -30, -31, -32, -33, -33, -34, -35, -36, -36, -37,
    -38, -39, -40, -40, -41, -42, -43, -44, -45, -46, -47, -48, -49, -50, -51, -52, -54, -55, -56, -57, -59, -60, -61,
    -63, -64, -66, -67, -69, -71, -72, -74, -76, -78, -80, -83, -85, -87, -90, -93, -96, -99, -102, -106, -110, -115,
    -120, -126, -133, -140, -150, -163, -180, -210, -904,
};

static s16 __HBMMIX_DPL2_front[128] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, -1, -1,
    -1, -1, -2, -2, -2, -2, -3, -3, -3, -4, -4, -4, -5, -5, -6, -6,
    -6, -7, -7, -8, -8, -9, -9, -10, -11, -11, -12, -12, -13, -14, -14, -15,
    -16, -17, -17, -18, -19, -20, -21, -21, -22, -23, -24, -25, -26, -27, -28, -29,
    -30, -31, -32, -34, -35, -36, -37, -38, -40, -41, -42, -44, -45, -47, -48, -50,
    -52, -53, -55, -57, -58, -60, -62, -64, -66, -68, -70, -73, -75, -77, -80, -82,
    -85, -88, -90, -93, -96, -100, -103, -106, -110, -114, -118, -122, -126, -131, -136, -141,
    -146, -152, -159, -166, -173, -181, -190, -201, -212, -225, -241, -261, -286, -321, -381, -960,
};

static s16 __HBMMIX_DPL2_rear[128] = {
    -61, -61, -60, -59, -59, -58, -58, -57, -56, -56, -55, -55, -54, -53, -53, -52,
    -52, -51, -50, -50, -49, -49, -48, -48, -47, -47, -46, -46, -45, -45, -44, -44,
    -43, -43, -42, -42, -41, -41, -40, -40, -39, -39, -38, -38, -38, -37, -37, -36,
    -36, -35, -35, -35, -34, -34, -33, -33, -32, -32, -32, -31, -31, -31, -30, -30,
    -29, -29, -29, -28, -28, -28, -27, -27, -27, -26, -26, -26, -25, -25, -25, -24,
    -24, -24, -23, -23, -23, -22, -22, -22, -21, -21, -21, -20, -20, -20, -20, -19,
    -19, -19, -18, -18, -18, -18, -17, -17, -17, -17, -16, -16, -16, -16, -15, -15,
    -15, -15, -14, -14, -14, -14, -13, -13, -13, -13, -13, -12, -12, -12, -12, -11,
};

static s8 sIndex2IdTable[MAX_CHANNELS];
static s8 sId2IndexTable[AX_MAX_VOICES];

static u32 sSoundMode;
static HBMMIXChannel* sChannel;
static HBMMIXChannel sChannels[MAX_CHANNELS];
static BOOL sInitialized;

static void __HBMMIXSetPan(HBMMIXChannel* c) {
    int pan = c->pan;
    int inversePan = 127 - pan;
    int span = 127; // All the sound comes from the front
    int inverseSpan = 0;

    if (sSoundMode == HBMMIX_SOUND_MODE_DPL2) {
        c->l = __HBMMIX_DPL2_front[pan];
        c->r = __HBMMIX_DPL2_front[inversePan];
        c->f = __HBMMIX_DPL2_front[inverseSpan];
        c->b = __HBMMIX_DPL2_front[span];
        c->l1 = __HBMMIX_DPL2_rear[inversePan];
        c->r1 = __HBMMIX_DPL2_rear[pan];
    } else {
        c->l = __HBMMIXPanTable[pan];
        c->r = __HBMMIXPanTable[inversePan];
        c->f = __HBMMIXPanTable[inverseSpan];
        c->b = __HBMMIXPanTable[span];
        c->l1 = 0;
        c->r1 = 0;
    }
}

static void __HBMMIXResetChannel(HBMMIXChannel* c) {
    c->mode = MODE_NEW_MIX | MODE_NEW_INPUT;
    c->input = 0;
    c->auxA = -960;
    c->fader = 0;
    c->pan = 64;
    c->v = c->vL = c->vR = c->vS = c->vAL = c->vAR = c->vAS = c->vBL = c->vBR = c->vBS = c->vCL = c->vCR = c->vCS = 0;
    __HBMMIXSetPan(c);
}

static int __HBMMIXClampPan(int pan) {
    if (pan < 0) {
        return 0;
    }
    if (pan > 127) {
        return 127;
    }
    return pan;
}

static u16 __HBMMIXGetVolume(int volume) {
    if (volume <= SILENCE) {
        return 0;
    }
    if (volume >= VOLUME_MAX) {
        return 65380;
    }
    return __HBMMIXVolumeTable[volume - SILENCE];
}

void HBMMIXInit(void) {
    int i;

    if (AXIsInit() && !sInitialized) {
        for (int i = 0; i < MAX_CHANNELS; i++) {
            sIndex2IdTable[i] = -1;
        }
        for (int i = 0; i < AX_MAX_VOICES; i++) {
            sId2IndexTable[i] = -1;
        }
        sChannel = sChannels;
        for (i = 0; i < MAX_CHANNELS; i++) {
            sChannel[i].axvpb = NULL;
            __HBMMIXResetChannel(&sChannel[i]);
        }
        sSoundMode = HBMMIX_SOUND_MODE_STEREO;
        sInitialized = TRUE;
    }
}

void HBMMIXQuit(void) {
    sChannel = NULL;
    sInitialized = FALSE;
}

void HBMMIXSetSoundMode(u32 mode) {
    sSoundMode = mode;
}

// Writes the next word of AXPBMIX. AX ignores the words that are zero.
#define WRITE_MIX(value, flag)                                                                                         \
    if ((*mix++ = (value))) {                                                                                          \
        mixerCtrl |= (flag);                                                                                           \
    }

#define WRITE_VOLUME(name)                                                                                             \
    WRITE_MIX(c->v##name, AX_MIXER_CTRL_##name)                                                                        \
    *mix++ = 0;

#define WRITE_VOLUME_AND_DELTA(name, delta)                                                                            \
    WRITE_MIX(c->v##name, AX_MIXER_CTRL_##name)                                                                        \
    WRITE_MIX((c->v##name##1 - c->v##name) / AX_SAMPLES_PER_FRAME, delta)

void HBMMIXInitChannel(AXVPB* axvpb, int input, int auxA, int pan, int fader) {
    BOOL enabled;
    HBMMIXChannel* c;
    u32 mixerCtrl;
    u16* mix;
    int index = HBMGetIndex(axvpb->index);

    c = &sChannel[index];
    c->axvpb = axvpb;
    c->mode = 0;
    c->input = input;
    c->auxA = auxA;
    c->pan = pan;
    c->fader = fader;
    __HBMMIXSetPan(c);
    c->v = __HBMMIXGetVolume(input);
    mixerCtrl = 0;
    switch (sSoundMode) {
    case HBMMIX_SOUND_MODE_MONO:
        c->vL = __HBMMIXGetVolume(c->fader + c->f);
        c->vR = __HBMMIXGetVolume(c->fader + c->f);
        c->vS = __HBMMIXGetVolume(c->fader + c->b - 30);
        c->vAL = __HBMMIXGetVolume(c->fader + c->auxA + c->f);
        c->vAR = __HBMMIXGetVolume(c->fader + c->auxA + c->f);
        c->vAS = __HBMMIXGetVolume(c->fader + c->auxA + c->b - 30);
        c->vBL = 0;
        c->vBR = 0;
        c->vBS = 0;
        c->vCL = 0;
        c->vCR = 0;
        c->vCS = 0;
        break;

    case HBMMIX_SOUND_MODE_STEREO:
        c->vL = __HBMMIXGetVolume(c->fader + c->l + c->f);
        c->vR = __HBMMIXGetVolume(c->fader + c->r + c->f);
        c->vS = __HBMMIXGetVolume(c->fader + c->b - 30);
        c->vAL = __HBMMIXGetVolume(c->fader + c->auxA + c->l + c->f);
        c->vAR = __HBMMIXGetVolume(c->fader + c->auxA + c->r + c->f);
        c->vAS = __HBMMIXGetVolume(c->fader + c->auxA + c->b - 30);
        c->vBL = 0;
        c->vBR = 0;
        c->vBS = 0;
        c->vCL = 0;
        c->vCR = 0;
        c->vCS = 0;
        break;

    case HBMMIX_SOUND_MODE_DPL2:
        c->vL = __HBMMIXGetVolume(c->fader + c->l + c->f);
        c->vR = __HBMMIXGetVolume(c->fader + c->r + c->f);
        c->vS = __HBMMIXGetVolume(c->fader + c->l1 + c->b);
        c->vCL = __HBMMIXGetVolume(c->fader + c->r1 + c->b);
        c->vAL = __HBMMIXGetVolume(c->fader + c->auxA + c->l + c->f);
        c->vAR = __HBMMIXGetVolume(c->fader + c->auxA + c->r + c->f);
        c->vAS = __HBMMIXGetVolume(c->fader + c->auxA + c->l1 + c->b);
        c->vCR = __HBMMIXGetVolume(c->fader + c->auxA + c->r1 + c->b);
        c->vBL = 0;
        c->vBR = 0;
        c->vBS = 0;
        c->vCS = 0;
        mixerCtrl |= AX_MIXER_CTRL_DPL2;
        break;
    }

    enabled = OSDisableInterrupts();
    axvpb->pb.ve.currentVolume = c->v;
    axvpb->pb.ve.currentDelta = 0;
    mix = (u16*)&axvpb->pb.mix;
    WRITE_VOLUME(L);
    WRITE_VOLUME(R);
    WRITE_VOLUME(AL);
    WRITE_VOLUME(AR);
    WRITE_VOLUME(BL);
    WRITE_VOLUME(BR);
    WRITE_VOLUME(CL);
    WRITE_VOLUME(CR);
    WRITE_VOLUME(S);
    WRITE_VOLUME(AS);
    WRITE_VOLUME(BS);
    WRITE_VOLUME(CS);
    axvpb->pb.mixerCtrl = mixerCtrl;
    axvpb->sync |= AX_SYNC_MIXER_CTRL | AX_SYNC_MIX | AX_SYNC_VE;

    mix = (u16*)&axvpb->pb.rmtMix;
    memset(mix, 0, sizeof(axvpb->pb.rmtMix));
    axvpb->pb.rmtMixerCtrl = 0;
    axvpb->sync |= AX_SYNC_REMOTE_MIXER_CTRL | AX_SYNC_REMOTE_MIX;
    OSRestoreInterrupts(enabled);
}

void HBMMIXReleaseChannel(AXVPB* axvpb) {
    int index = HBMGetIndex(axvpb->index);

    sChannel[index].axvpb = NULL;
}

void HBMMIXSetInput(AXVPB* axvpb, int volume) {
    u32 index = HBMGetIndex(axvpb->index);
    HBMMIXChannel* c = sChannel + index;

    c->input = volume;
    c->mode |= MODE_NEW_INPUT;
}

void HBMMIXSetAuxA(AXVPB* axvpb, int volume) {
    u32 index = HBMGetIndex(axvpb->index);
    HBMMIXChannel* c = sChannel + index;

    c->auxA = volume;
    c->mode |= MODE_NEW_MIX;
}

void HBMMIXSetPan(AXVPB* axvpb, int pan) {
    u32 index = HBMGetIndex(axvpb->index);
    HBMMIXChannel* c = sChannel + index;

    c->pan = __HBMMIXClampPan(pan);
    __HBMMIXSetPan(c);
    c->mode |= MODE_NEW_MIX;
}

void HBMMIXSetFader(AXVPB* axvpb, int volume) {
    u32 index = HBMGetIndex(axvpb->index);
    HBMMIXChannel* c = sChannel + index;

    c->fader = volume;
    c->mode |= MODE_NEW_MIX;
}

void HBMMIXUpdateSettings(void) {
    int i;

    if (!sInitialized) {
        return;
    }
    for (i = 0; i < MAX_CHANNELS; i++) {
        int isMixNew;
        int isInputNew;
        HBMMIXChannel* c;
        AXVPB* axvpb;

        isInputNew = FALSE;
        isMixNew = FALSE;
        c = sChannel + i;
        axvpb = c->axvpb;
        if (axvpb != NULL) {
            u32 mixerCtrl = 0;

            if (c->mode & MODE_INPUT_CHANGING) {
                c->v = c->v1;
                c->mode &= ~MODE_INPUT_CHANGING;
                isInputNew = TRUE;
            }
            if (c->mode & MODE_NEW_INPUT) {
                c->v1 = __HBMMIXGetVolume(c->input);
                c->mode &= ~MODE_NEW_INPUT;
                c->mode |= MODE_INPUT_CHANGING;
                isInputNew = TRUE;
            }

            if (c->mode & MODE_MIX_CHANGING) {
                c->vL = c->vL1;
                c->vR = c->vR1;
                c->vS = c->vS1;
                c->vAL = c->vAL1;
                c->vAR = c->vAR1;
                c->vAS = c->vAS1;
                c->vBL = c->vBL1;
                c->vBR = c->vBR1;
                c->vBS = c->vBS1;
                c->vCL = c->vCL1;
                c->vCR = c->vCR1;
                c->vCS = c->vCS1;
                c->mode &= ~MODE_MIX_CHANGING;
                isMixNew = TRUE;
            }
            if (c->mode & MODE_NEW_MIX) {
                switch (sSoundMode) {
                case HBMMIX_SOUND_MODE_MONO:
                    c->vL1 = __HBMMIXGetVolume(c->fader + c->f);
                    c->vR1 = __HBMMIXGetVolume(c->fader + c->f);
                    c->vS1 = __HBMMIXGetVolume(c->fader + c->b - 30);
                    c->vAL1 = __HBMMIXGetVolume(c->fader + c->auxA + c->f);
                    c->vAR1 = __HBMMIXGetVolume(c->fader + c->auxA + c->f);
                    c->vAS1 = __HBMMIXGetVolume(c->fader + c->auxA + c->b - 30);
                    c->vBL1 = 0;
                    c->vBR1 = 0;
                    c->vBS1 = 0;
                    c->vCL1 = 0;
                    c->vCR1 = 0;
                    c->vCS1 = 0;
                    break;

                case HBMMIX_SOUND_MODE_STEREO:
                    c->vL1 = __HBMMIXGetVolume(c->fader + c->l + c->f);
                    c->vR1 = __HBMMIXGetVolume(c->fader + c->r + c->f);
                    c->vS1 = __HBMMIXGetVolume(c->fader + c->b - 30);
                    c->vAL1 = __HBMMIXGetVolume(c->fader + c->auxA + c->l + c->f);
                    c->vAR1 = __HBMMIXGetVolume(c->fader + c->auxA + c->r + c->f);
                    c->vAS1 = __HBMMIXGetVolume(c->fader + c->auxA + c->b - 30);
                    c->vBL1 = 0;
                    c->vBR1 = 0;
                    c->vBS1 = 0;
                    c->vCL1 = 0;
                    c->vCR1 = 0;
                    c->vCS1 = 0;
                    break;

                case HBMMIX_SOUND_MODE_DPL2:
                    c->vL1 = __HBMMIXGetVolume(c->fader + c->l + c->f);
                    c->vR1 = __HBMMIXGetVolume(c->fader + c->r + c->f);
                    c->vS1 = __HBMMIXGetVolume(c->fader + c->l1 + c->b);
                    c->vCL1 = __HBMMIXGetVolume(c->fader + c->r1 + c->b);
                    c->vAL1 = __HBMMIXGetVolume(c->fader + c->auxA + c->l + c->f);
                    c->vAR1 = __HBMMIXGetVolume(c->fader + c->auxA + c->r + c->f);
                    c->vAS1 = __HBMMIXGetVolume(c->fader + c->auxA + c->l1 + c->b);
                    c->vCR1 = __HBMMIXGetVolume(c->fader + c->auxA + c->r1 + c->b);
                    c->vBL1 = 0;
                    c->vBR1 = 0;
                    c->vBS1 = 0;
                    c->vCS1 = 0;
                    mixerCtrl |= AX_MIXER_CTRL_DPL2;
                    break;
                }
                c->mode &= ~MODE_NEW_MIX;
                c->mode |= MODE_MIX_CHANGING;
                isMixNew = TRUE;
            }

            if (isInputNew) {
                axvpb->pb.ve.currentVolume = c->v;
                axvpb->pb.ve.currentDelta = (c->v1 - c->v) / AX_SAMPLES_PER_FRAME;
                axvpb->sync |= AX_SYNC_VE;
            }
            if (isMixNew) {
                u16* mix = (u16*)&axvpb->pb.mix;
                WRITE_VOLUME_AND_DELTA(L, AX_MIXER_CTRL_DELTA);
                WRITE_VOLUME_AND_DELTA(R, AX_MIXER_CTRL_DELTA);
                WRITE_VOLUME_AND_DELTA(AL, AX_MIXER_CTRL_DELTA_A);
                WRITE_VOLUME_AND_DELTA(AR, AX_MIXER_CTRL_DELTA_A);
                WRITE_VOLUME_AND_DELTA(BL, AX_MIXER_CTRL_DELTA_B);
                WRITE_VOLUME_AND_DELTA(BR, AX_MIXER_CTRL_DELTA_B);
                WRITE_VOLUME_AND_DELTA(CL, AX_MIXER_CTRL_DELTA_C);
                WRITE_VOLUME_AND_DELTA(CR, AX_MIXER_CTRL_DELTA_C);
                WRITE_VOLUME_AND_DELTA(S, AX_MIXER_CTRL_DELTA_S);
                WRITE_VOLUME_AND_DELTA(AS, AX_MIXER_CTRL_DELTA_AS);
                WRITE_VOLUME_AND_DELTA(BS, AX_MIXER_CTRL_DELTA_BS);
                WRITE_VOLUME_AND_DELTA(CS, AX_MIXER_CTRL_DELTA_CS);
                axvpb->pb.mixerCtrl = mixerCtrl;
                axvpb->sync |= AX_SYNC_MIXER_CTRL | AX_SYNC_MIX;
            }
        }
    }
}

int HBMAllocIndex(u32 key) {
    for (int i = 0; i < MAX_CHANNELS; i++) {
        if (sIndex2IdTable[i] < 0) {
            sIndex2IdTable[i] = key;
            sId2IndexTable[key] = i;
            return i;
        }
    }
    return -1;
}

int HBMGetIndex(u32 key) {
    return sId2IndexTable[key];
}

void HBMFreeIndex(int index) {
    u32 key = sIndex2IdTable[index];

    sIndex2IdTable[index] = -1;
    sId2IndexTable[key] = -1;
}

void HBMFreeIndexByKey(u32 key) {
    int index = sId2IndexTable[key];

    if (index >= 0) {
        sIndex2IdTable[index] = -1;
        sId2IndexTable[key] = -1;
    }
}
