#include "Sdk/MIX.h"
#include "Sdk/AI.h"
#include "Sdk/OS.h"

enum { kNumChannels = 64, kSilence = -904, kLoudest = 60, kSurround = 30, kFrameSamples = 160 };

/* mFlags, behind the mode that the caller gives */
#define kInputChanged 0x10000000
#define kInputRamps 0x20000000
#define kMixChanged 0x40000000
#define kMixRamps 0x80000000

/* A level goes in a ramp from the first to the second. */
typedef struct Ramp {
    u16 mNow;
    u16 mGoal;
} Ramp;

typedef struct Channel {
    AXVoice* mVoice;                /* 0x00 */
    u32 mFlags;                     /* 0x04 */
    s32 mInput;                     /* 0x08 */
    s32 mAuxA;                      /* 0x0C */
    s32 mAuxB;                      /* 0x10 */
    s32 mPan;                       /* 0x14 */
    s32 mSPan;                      /* 0x18 */
    s32 mFader;                     /* 0x1C */
    s32 mLeft, mRight;              /* 0x20  from mPan */
    s32 mFront, mBack;              /* 0x28  from mSPan */
    s32 mRearLeft, mRearRight;      /* 0x30  from mPan, for Pro Logic II only */
    Ramp mVolume;                   /* 0x38 */
    Ramp mMainLeft, mMainRight, mMainSurround;      /* 0x3C */
    Ramp mALeft, mARight, mASurround;               /* 0x48 */
    Ramp mBLeft, mBRight, mBSurround;               /* 0x54  Pro Logic II: the sides behind, and the second one's level for bus A */
} Channel;
CHECK_SIZEOF(Channel, 0x60);

/* 32768 * 10 ^ (x / 200) for x from -904 to 60, in tenths of a decibel */
static u16 sVolumes[965] = {
    0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
    4, 4, 4, 4, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 9, 9, 9, 9, 9, 9, 9, 9, 9, 10, 10, 10, 10, 10, 10, 10, 10, 10, 11, 11, 11, 11, 11, 11, 11, 12, 12,
    12, 12, 12, 12, 12, 13, 13, 13, 13, 13, 13, 13, 14, 14, 14, 14, 14, 14, 15, 15, 15, 15, 15, 16, 16, 16, 16, 16, 17, 17, 17, 17, 17,
    18, 18, 18, 18, 18, 19, 19, 19, 19, 19, 20, 20, 20, 20, 21, 21, 21, 21, 22, 22, 22, 22, 23, 23, 23, 24, 24, 24, 24, 25, 25, 25, 26,
    26, 26, 26, 27, 27, 27, 28, 28, 28, 29, 29, 29, 30, 30, 30, 31, 31, 32, 32, 32, 33, 33, 33, 34, 34, 35, 35, 35, 36, 36, 37, 37, 38,
    38, 38, 39, 39, 40, 40, 41, 41, 42, 42, 43, 43, 44, 44, 45, 45, 46, 46, 47, 47, 48, 49, 49, 50, 50, 51, 51, 52, 53, 53, 54, 55, 55,
    56, 56, 57, 58, 58, 59, 60, 61, 61, 62, 63, 63, 64, 65, 66, 66, 67, 68, 69, 70, 70, 71, 72, 73, 74, 75, 75, 76, 77, 78, 79, 80, 81,
    82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, 100, 101, 102, 103, 104, 106, 107, 108, 109, 111, 112, 113, 114,
    116, 117, 118, 120, 121, 123, 124, 126, 127, 128, 130, 131, 133, 135, 136, 138, 139, 141, 143, 144, 146, 148, 149, 151, 153, 155, 156,
    158, 160, 162, 164, 166, 168, 170, 171, 173, 175, 178, 180, 182, 184, 186, 188, 190, 192, 195, 197, 199, 202, 204, 206, 209, 211, 214,
    216, 219, 221, 224, 226, 229, 231, 234, 237, 240, 242, 245, 248, 251, 254, 257, 260, 263, 266, 269, 272, 275, 278, 282, 285, 288, 292,
    295, 298, 302, 305, 309, 312, 316, 320, 323, 327, 331, 335, 339, 343, 347, 351, 355, 359, 363, 367, 371, 376, 380, 384, 389, 393, 398,
    403, 407, 412, 417, 422, 427, 431, 436, 442, 447, 452, 457, 462, 468, 473, 479, 484, 490, 495, 501, 507, 513, 519, 525, 531, 537, 543,
    550, 556, 562, 569, 576, 582, 589, 596, 603, 610, 617, 624, 631, 638, 646, 653, 661, 669, 676, 684, 692, 700, 708, 716, 725, 733, 742,
    750, 759, 768, 777, 786, 795, 804, 813, 823, 832, 842, 852, 861, 871, 881, 892, 902, 912, 923, 934, 945, 955, 967, 978, 989, 1001,
    1012, 1024, 1036, 1048, 1060, 1072, 1085, 1097, 1110, 1123, 1136, 1149, 1162, 1176, 1189, 1203, 1217, 1231, 1245, 1260, 1274, 1289,
    1304, 1319, 1334, 1350, 1365, 1381, 1397, 1414, 1430, 1446, 1463, 1480, 1497, 1515, 1532, 1550, 1568, 1586, 1604, 1623, 1642, 1661,
    1680, 1700, 1719, 1739, 1759, 1780, 1800, 1821, 1842, 1864, 1885, 1907, 1929, 1951, 1974, 1997, 2020, 2043, 2067, 2091, 2115, 2140,
    2164, 2190, 2215, 2241, 2266, 2293, 2319, 2346, 2373, 2401, 2429, 2457, 2485, 2514, 2543, 2573, 2602, 2632, 2663, 2694, 2725, 2757,
    2789, 2821, 2853, 2887, 2920, 2954, 2988, 3023, 3058, 3093, 3129, 3165, 3202, 3239, 3276, 3314, 3353, 3391, 3431, 3470, 3511, 3551,
    3592, 3634, 3676, 3719, 3762, 3805, 3849, 3894, 3939, 3985, 4031, 4078, 4125, 4173, 4221, 4270, 4319, 4369, 4420, 4471, 4523, 4575,
    4628, 4682, 4736, 4791, 4846, 4902, 4959, 5017, 5075, 5133, 5193, 5253, 5314, 5375, 5438, 5501, 5564, 5629, 5694, 5760, 5827, 5894,
    5962, 6031, 6101, 6172, 6243, 6316, 6389, 6463, 6538, 6613, 6690, 6767, 6846, 6925, 7005, 7086, 7168, 7251, 7335, 7420, 7506, 7593,
    7681, 7770, 7860, 7951, 8043, 8136, 8230, 8326, 8422, 8520, 8618, 8718, 8819, 8921, 9025, 9129, 9235, 9342, 9450, 9559, 9670, 9782,
    9895, 10010, 10126, 10243, 10362, 10482, 10603, 10726, 10850, 10976, 11103, 11231, 11361, 11493, 11626, 11761, 11897, 12035, 12174,
    12315, 12458, 12602, 12748, 12895, 13045, 13196, 13349, 13503, 13659, 13818, 13978, 14140, 14303, 14469, 14636, 14806, 14977, 15151,
    15326, 15504, 15683, 15865, 16049, 16234, 16422, 16613, 16805, 17000, 17196, 17396, 17597, 17801, 18007, 18215, 18426, 18640, 18856,
    19074, 19295, 19518, 19744, 19973, 20204, 20438, 20675, 20914, 21156, 21401, 21649, 21900, 22153, 22410, 22669, 22932, 23197, 23466,
    23738, 24013, 24291, 24572, 24857, 25144, 25436, 25730, 26028, 26329, 26634, 26943, 27255, 27570, 27890, 28213, 28539, 28870, 29204,
    29542, 29884, 30230, 30580, 30934, 31293, 31655, 32022, 32392, 32767, 33147, 33531, 33919, 34312, 34709, 35111, 35518, 35929, 36345,
    36766, 37192, 37622, 38058, 38499, 38944, 39395, 39851, 40313, 40780, 41252, 41730, 42213, 42702, 43196, 43696, 44202, 44714, 45232,
    45756, 46286, 46821, 47364, 47912, 48467, 49028, 49596, 50170, 50751, 51339, 51933, 52535, 53143, 53758, 54381, 55011, 55648, 56292,
    56944, 57603, 58270, 58945, 59627, 60318, 61016, 61723, 62438, 63161, 63892, 64632, 65380,
};

/* What is taken away at each place between the two sides, the same for both ways of saying how: tenths of a decibel */
static s32 sPans[128] = {
    0, 0, -1, -1, -1, -2, -2, -2, -3, -3, -4, -4, -4, -5, -5, -5, -6, -6, -7, -7, -7, -8, -8, -9, -9, -10, -10, -10, -11, -11, -12, -12,
    -13, -13, -14, -14, -14, -15, -15, -16, -16, -17, -17, -18, -18, -19, -20, -20, -21, -21, -22, -22, -23, -23, -24, -25, -25, -26, -26,
    -27, -28, -28, -29, -30, -30, -31, -32, -33, -33, -34, -35, -36, -36, -37, -38, -39, -40, -40, -41, -42, -43, -44, -45, -46, -47, -48,
    -49, -50, -51, -52, -54, -55, -56, -57, -59, -60, -61, -63, -64, -66, -67, -69, -71, -72, -74, -76, -78, -80, -83, -85, -87, -90, -93,
    -96, -99, -102, -106, -110, -115, -120, -126, -133, -140, -150, -163, -180, -210, -904,
};

static s16 sRearPans[128] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, -1, -1, -1, -1, -2, -2, -2, -2, -3, -3, -3, -4, -4, -4, -5, -5, -6, -6, -6, -7, -7, -8, -8,
    -9, -9, -10, -11, -11, -12, -12, -13, -14, -14, -15, -16, -17, -17, -18, -19, -20, -21, -21, -22, -23, -24, -25, -26, -27, -28, -29,
    -30, -31, -32, -34, -35, -36, -37, -38, -40, -41, -42, -44, -45, -47, -48, -50, -52, -53, -55, -57, -58, -60, -62, -64, -66, -68, -70,
    -73, -75, -77, -80, -82, -85, -88, -90, -93, -96, -100, -103, -106, -110, -114, -118, -122, -126, -131, -136, -141, -146, -152, -159,
    -166, -173, -181, -190, -201, -212, -225, -241, -261, -286, -321, -381, -960,
};

/* what a side also gets of the other behind the listener */
static s16 sRearSpreads[128] = {
    -61, -61, -60, -59, -59, -58, -58, -57, -56, -56, -55, -55, -54, -53, -53, -52, -52, -51, -50, -50, -49, -49, -48, -48, -47, -47, -46,
    -46, -45, -45, -44, -44, -43, -43, -42, -42, -41, -41, -40, -40, -39, -39, -38, -38, -38, -37, -37, -36, -36, -35, -35, -35, -34, -34,
    -33, -33, -32, -32, -32, -31, -31, -31, -30, -30, -29, -29, -29, -28, -28, -28, -27, -27, -27, -26, -26, -26, -25, -25, -25, -24, -24,
    -24, -23, -23, -23, -22, -22, -22, -21, -21, -21, -20, -20, -20, -20, -19, -19, -19, -18, -18, -18, -18, -17, -17, -17, -17, -16, -16,
    -16, -16, -15, -15, -15, -15, -14, -14, -14, -14, -13, -13, -13, -13, -13, -12, -12, -12, -12, -11,
};

/* for the music streamed from the disc */
static u8 sStreamVolumes[50] = {
    0, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 4, 4, 5, 5, 6, 7, 8, 9, 10, 11, 12, 14, 16, 18, 20, 22, 25, 28, 32, 36, 40, 45, 50, 57, 64, 71,
    80, 90, 101, 113, 127, 143, 160, 180, 202, 227, 255,
};

static Channel sChannels[kNumChannels];
static s32 sStreamStep;
static s32 sStreamGoal;
static u32 sSoundMode;

static inline u16 Level(s32 volume) {
    u16* zero;
    if (volume <= kSilence) return 0;
    if (volume >= kLoudest) return 0xFF64;
    zero = &sVolumes[-kSilence];
    return zero[volume];
}

static void SetPanLevels(Channel* channel) {
    s32 pan = channel->mPan;
    s32 span = channel->mSPan;
    s32 fromRight = 127 - pan;
    s32 fromFront = 127 - span;
    if (sSoundMode == kMixProLogic2) {
        channel->mLeft = sRearPans[pan];
        channel->mRight = sRearPans[fromRight];
        channel->mFront = sRearPans[fromFront];
        channel->mBack = sRearPans[span];
        channel->mRearLeft = sRearSpreads[fromRight];
        channel->mRearRight = sRearSpreads[pan];
    } else {
        channel->mLeft = sPans[pan];
        channel->mRight = sPans[fromRight];
        channel->mFront = sPans[fromFront];
        channel->mBack = sPans[span];
    }
}

void MIXInit(void) {
    s32 i;
    for (i = 0; i < kNumChannels; i++) {
        sChannels[i].mFlags = kInputChanged | kMixChanged;
        sChannels[i].mInput = 0;
        sChannels[i].mAuxA = -960;
        sChannels[i].mAuxB = -960;
        sChannels[i].mFader = 0;
        sChannels[i].mPan = 64;
        sChannels[i].mSPan = 127;
        sChannels[i].mBSurround.mNow = 0;
        sChannels[i].mBRight.mNow = 0;
        sChannels[i].mBLeft.mNow = 0;
        sChannels[i].mASurround.mNow = 0;
        sChannels[i].mARight.mNow = 0;
        sChannels[i].mALeft.mNow = 0;
        sChannels[i].mMainSurround.mNow = 0;
        sChannels[i].mMainRight.mNow = 0;
        sChannels[i].mMainLeft.mNow = 0;
        sChannels[i].mVolume.mNow = 0;
        SetPanLevels(&sChannels[i]);
    }
    sStreamStep = 0;
    sStreamGoal = 0;
    sSoundMode = kMixStereo;
}

void MIXSetSoundMode(u32 mode) { sSoundMode = mode; }

u32 MIXGetSoundMode(void) { return sSoundMode; }

void MIXInitChannel(AXVoice* voice, u32 mode, s32 input, s32 auxA, s32 auxB, s32 pan, s32 span, s32 fader) {
    Channel* channel = &sChannels[voice->mIndex];
    u32 control;
    u16* mix;
    s32 enabled;
    channel->mVoice = voice;
    channel->mFlags = mode & 7;
    channel->mInput = input;
    channel->mAuxA = auxA;
    channel->mAuxB = auxB;
    channel->mPan = pan;
    channel->mSPan = span;
    channel->mFader = fader;
    SetPanLevels(channel);
    if (channel->mFlags & kMixMuted) {
        channel->mVolume.mNow = 0;
    } else {
        channel->mVolume.mNow = Level(input);
    }
    control = 0;
    switch (sSoundMode) {
    case kMixMono:
        channel->mMainLeft.mNow = Level(channel->mFader + channel->mFront);
        channel->mMainRight.mNow = Level(channel->mFader + channel->mFront);
        channel->mMainSurround.mNow = Level(channel->mFader + channel->mBack - kSurround);
        if (channel->mFlags & kMixAuxABeforeFader) {
            channel->mALeft.mNow = Level(channel->mAuxA + channel->mFront);
            channel->mARight.mNow = Level(channel->mAuxA + channel->mFront);
            channel->mASurround.mNow = Level(channel->mAuxA + channel->mBack - kSurround);
        } else {
            channel->mALeft.mNow = Level(channel->mFader + channel->mAuxA + channel->mFront);
            channel->mARight.mNow = Level(channel->mFader + channel->mAuxA + channel->mFront);
            channel->mASurround.mNow = Level(channel->mFader + channel->mAuxA + channel->mBack - kSurround);
        }
        if (channel->mFlags & kMixAuxBBeforeFader) {
            channel->mBLeft.mNow = Level(channel->mAuxB + channel->mFront);
            channel->mBRight.mNow = Level(channel->mAuxB + channel->mFront);
            channel->mBSurround.mNow = Level(channel->mAuxB + channel->mBack - kSurround);
        } else {
            channel->mBLeft.mNow = Level(channel->mFader + channel->mAuxB + channel->mFront);
            channel->mBRight.mNow = Level(channel->mFader + channel->mAuxB + channel->mFront);
            channel->mBSurround.mNow = Level(channel->mFader + channel->mAuxB + channel->mBack - kSurround);
        }
        break;
    case kMixStereo:
    case kMixSurround:
        channel->mMainLeft.mNow = Level(channel->mFader + channel->mLeft + channel->mFront);
        channel->mMainRight.mNow = Level(channel->mFader + channel->mRight + channel->mFront);
        channel->mMainSurround.mNow = Level(channel->mFader + channel->mBack - kSurround);
        if (channel->mFlags & kMixAuxABeforeFader) {
            channel->mALeft.mNow = Level(channel->mAuxA + channel->mLeft + channel->mFront);
            channel->mARight.mNow = Level(channel->mAuxA + channel->mRight + channel->mFront);
            channel->mASurround.mNow = Level(channel->mAuxA + channel->mBack - kSurround);
        } else {
            channel->mALeft.mNow = Level(channel->mFader + channel->mAuxA + channel->mLeft + channel->mFront);
            channel->mARight.mNow = Level(channel->mFader + channel->mAuxA + channel->mRight + channel->mFront);
            channel->mASurround.mNow = Level(channel->mFader + channel->mAuxA + channel->mBack - kSurround);
        }
        if (channel->mFlags & kMixAuxBBeforeFader) {
            channel->mBLeft.mNow = Level(channel->mAuxB + channel->mLeft + channel->mFront);
            channel->mBRight.mNow = Level(channel->mAuxB + channel->mRight + channel->mFront);
            channel->mBSurround.mNow = Level(channel->mAuxB + channel->mBack - kSurround);
        } else {
            channel->mBLeft.mNow = Level(channel->mFader + channel->mAuxB + channel->mLeft + channel->mFront);
            channel->mBRight.mNow = Level(channel->mFader + channel->mAuxB + channel->mRight + channel->mFront);
            channel->mBSurround.mNow = Level(channel->mFader + channel->mAuxB + channel->mBack - kSurround);
        }
        break;
    case kMixProLogic2:
        channel->mMainLeft.mNow = Level(channel->mFader + channel->mLeft + channel->mFront);
        channel->mMainRight.mNow = Level(channel->mFader + channel->mRight + channel->mFront);
        channel->mBLeft.mNow = Level(channel->mFader + channel->mRearLeft + channel->mBack);
        channel->mBRight.mNow = Level(channel->mFader + channel->mRearRight + channel->mBack);
        if (channel->mFlags & kMixAuxABeforeFader) {
            channel->mALeft.mNow = Level(channel->mAuxA + channel->mLeft + channel->mFront);
            channel->mARight.mNow = Level(channel->mAuxA + channel->mRight + channel->mFront);
            channel->mASurround.mNow = Level(channel->mAuxA + channel->mRearLeft + channel->mBack);
            channel->mBSurround.mNow = Level(channel->mAuxA + channel->mRearRight + channel->mBack);
        } else {
            channel->mALeft.mNow = Level(channel->mFader + channel->mAuxA + channel->mLeft + channel->mFront);
            channel->mARight.mNow = Level(channel->mFader + channel->mAuxA + channel->mRight + channel->mFront);
            channel->mASurround.mNow = Level(channel->mFader + channel->mAuxA + channel->mRearLeft + channel->mBack);
            channel->mBSurround.mNow = Level(channel->mFader + channel->mAuxA + channel->mRearRight + channel->mBack);
        }
        control |= 0x4000;
        break;
    }

    enabled = OSDisableInterrupts();
    voice->mParams.mVolume.mVolume = channel->mVolume.mNow;
    voice->mParams.mVolume.mStep = 0;
    mix = (u16*)&voice->mParams.mMix;
    if ((*mix++ = channel->mMainLeft.mNow) != 0) control |= 0x1;
    *mix++ = 0;
    if ((*mix++ = channel->mMainRight.mNow) != 0) control |= 0x2;
    *mix++ = 0;
    if ((*mix++ = channel->mALeft.mNow) != 0) control |= 0x10;
    *mix++ = 0;
    if ((*mix++ = channel->mARight.mNow) != 0) control |= 0x20;
    *mix++ = 0;
    if ((*mix++ = channel->mBLeft.mNow) != 0) control |= 0x200;
    *mix++ = 0;
    if ((*mix++ = channel->mBRight.mNow) != 0) control |= 0x400;
    *mix++ = 0;
    if ((*mix++ = channel->mBSurround.mNow) != 0) control |= 0x1000;
    *mix++ = 0;
    if ((*mix++ = channel->mMainSurround.mNow) != 0) control |= 0x4;
    *mix++ = 0;
    if ((*mix++ = channel->mASurround.mNow) != 0) control |= 0x80;
    *mix++ = 0;
    voice->mParams.mMixerControl = control;
    voice->mSync |= kAxSyncVolume | kAxSyncMix | kAxSyncMixerControl;
    OSRestoreInterrupts(enabled);
}

void MIXReleaseChannel(AXVoice* voice) { sChannels[voice->mIndex].mVoice = NULL; }

void MIXSetInput(AXVoice* voice, s32 volume) {
    Channel* channel = &sChannels[voice->mIndex];
    channel->mInput = volume;
    channel->mFlags |= kInputChanged;
}

void MIXSetAuxA(AXVoice* voice, s32 volume) {
    Channel* channel = &sChannels[voice->mIndex];
    channel->mAuxA = volume;
    channel->mFlags |= kMixChanged;
}

void MIXSetAuxB(AXVoice* voice, s32 volume) {
    Channel* channel;
    if (sSoundMode == kMixProLogic2) return;
    channel = &sChannels[voice->mIndex];
    channel->mAuxB = volume;
    channel->mFlags |= kMixChanged;
}

void MIXSetPan(AXVoice* voice, s32 pan) {
    Channel* channel = &sChannels[voice->mIndex];
    if (pan < 0) {
        pan = 0;
    } else if (pan > 127) {
        pan = 127;
    }
    channel->mPan = pan;
    SetPanLevels(channel);
    channel->mFlags |= kMixChanged;
}

void MIXSetSPan(AXVoice* voice, s32 span) {
    Channel* channel = &sChannels[voice->mIndex];
    if (span < 0) {
        span = 0;
    } else if (span > 127) {
        span = 127;
    }
    channel->mSPan = span;
    SetPanLevels(channel);
    channel->mFlags |= kMixChanged;
}

void MIXSetFader(AXVoice* voice, s32 volume) {
    Channel* channel = &sChannels[voice->mIndex];
    channel->mFader = volume;
    channel->mFlags |= kMixChanged;
}

void MIXUpdateSettings(void) {
    s32 i;
    for (i = 0; i < kNumChannels; i++) {
        Channel* channel = &sChannels[i];
        AXVoice* voice = channel->mVoice;
        s32 newMix, newVolume;
        u16 control;
        newVolume = 0;
        newMix = 0;
        if (voice == NULL) continue;
        control = 0;
        if (channel->mFlags & kInputRamps) {
            channel->mVolume.mNow = channel->mVolume.mGoal;
            channel->mFlags &= ~kInputRamps;
            newVolume = 1;
        }
        if (channel->mFlags & kInputChanged) {
            if (channel->mFlags & kMixMuted) {
                channel->mVolume.mGoal = 0;
            } else {
                channel->mVolume.mGoal = Level(channel->mInput);
            }
            channel->mFlags &= ~kInputChanged;
            channel->mFlags |= kInputRamps;
            newVolume = 1;
        }
        if (channel->mFlags & kMixRamps) {
            channel->mMainLeft.mNow = channel->mMainLeft.mGoal;
            channel->mMainRight.mNow = channel->mMainRight.mGoal;
            channel->mMainSurround.mNow = channel->mMainSurround.mGoal;
            channel->mALeft.mNow = channel->mALeft.mGoal;
            channel->mARight.mNow = channel->mARight.mGoal;
            channel->mASurround.mNow = channel->mASurround.mGoal;
            channel->mBLeft.mNow = channel->mBLeft.mGoal;
            channel->mBRight.mNow = channel->mBRight.mGoal;
            channel->mBSurround.mNow = channel->mBSurround.mGoal;
            channel->mFlags &= ~kMixRamps;
            newMix = 1;
        }
        if (channel->mFlags & kMixChanged) {
            switch (sSoundMode) {
            case kMixMono:
                channel->mMainLeft.mGoal = Level(channel->mFader + channel->mFront);
                channel->mMainRight.mGoal = Level(channel->mFader + channel->mFront);
                channel->mMainSurround.mGoal = Level(channel->mFader + channel->mBack - kSurround);
                if (channel->mFlags & kMixAuxABeforeFader) {
                    channel->mALeft.mGoal = Level(channel->mAuxA + channel->mFront);
                    channel->mARight.mGoal = Level(channel->mAuxA + channel->mFront);
                    channel->mASurround.mGoal = Level(channel->mAuxA + channel->mBack - kSurround);
                } else {
                    channel->mALeft.mGoal = Level(channel->mFader + channel->mAuxA + channel->mFront);
                    channel->mARight.mGoal = Level(channel->mFader + channel->mAuxA + channel->mFront);
                    channel->mASurround.mGoal = Level(channel->mFader + channel->mAuxA + channel->mBack - kSurround);
                }
                if (channel->mFlags & kMixAuxBBeforeFader) {
                    channel->mBLeft.mGoal = Level(channel->mAuxB + channel->mFront);
                    channel->mBRight.mGoal = Level(channel->mAuxB + channel->mFront);
                    channel->mBSurround.mGoal = Level(channel->mAuxB + channel->mBack - kSurround);
                } else {
                    channel->mBLeft.mGoal = Level(channel->mFader + channel->mAuxB + channel->mFront);
                    channel->mBRight.mGoal = Level(channel->mFader + channel->mAuxB + channel->mFront);
                    channel->mBSurround.mGoal = Level(channel->mFader + channel->mAuxB + channel->mBack - kSurround);
                }
                break;
            case kMixStereo:
            case kMixSurround:
                channel->mMainLeft.mGoal = Level(channel->mFader + channel->mLeft + channel->mFront);
                channel->mMainRight.mGoal = Level(channel->mFader + channel->mRight + channel->mFront);
                channel->mMainSurround.mGoal = Level(channel->mFader + channel->mBack - kSurround);
                if (channel->mFlags & kMixAuxABeforeFader) {
                    channel->mALeft.mGoal = Level(channel->mAuxA + channel->mLeft + channel->mFront);
                    channel->mARight.mGoal = Level(channel->mAuxA + channel->mRight + channel->mFront);
                    channel->mASurround.mGoal = Level(channel->mAuxA + channel->mBack - kSurround);
                } else {
                    channel->mALeft.mGoal = Level(channel->mFader + channel->mAuxA + channel->mLeft + channel->mFront);
                    channel->mARight.mGoal = Level(channel->mFader + channel->mAuxA + channel->mRight + channel->mFront);
                    channel->mASurround.mGoal = Level(channel->mFader + channel->mAuxA + channel->mBack - kSurround);
                }
                if (channel->mFlags & kMixAuxBBeforeFader) {
                    channel->mBLeft.mGoal = Level(channel->mAuxB + channel->mLeft + channel->mFront);
                    channel->mBRight.mGoal = Level(channel->mAuxB + channel->mRight + channel->mFront);
                    channel->mBSurround.mGoal = Level(channel->mAuxB + channel->mBack - kSurround);
                } else {
                    channel->mBLeft.mGoal = Level(channel->mFader + channel->mAuxB + channel->mLeft + channel->mFront);
                    channel->mBRight.mGoal = Level(channel->mFader + channel->mAuxB + channel->mRight + channel->mFront);
                    channel->mBSurround.mGoal = Level(channel->mFader + channel->mAuxB + channel->mBack - kSurround);
                }
                break;
            case kMixProLogic2:
                channel->mMainLeft.mGoal = Level(channel->mFader + channel->mLeft + channel->mFront);
                channel->mMainRight.mGoal = Level(channel->mFader + channel->mRight + channel->mFront);
                channel->mBLeft.mGoal = Level(channel->mFader + channel->mRearLeft + channel->mBack);
                channel->mBRight.mGoal = Level(channel->mFader + channel->mRearRight + channel->mBack);
                if (channel->mFlags & kMixAuxABeforeFader) {
                    channel->mALeft.mGoal = Level(channel->mAuxA + channel->mLeft + channel->mFront);
                    channel->mARight.mGoal = Level(channel->mAuxA + channel->mRight + channel->mFront);
                    channel->mASurround.mGoal = Level(channel->mAuxA + channel->mRearLeft + channel->mBack);
                    channel->mBSurround.mGoal = Level(channel->mAuxA + channel->mRearRight + channel->mBack);
                } else {
                    channel->mALeft.mGoal = Level(channel->mFader + channel->mAuxA + channel->mLeft + channel->mFront);
                    channel->mARight.mGoal = Level(channel->mFader + channel->mAuxA + channel->mRight + channel->mFront);
                    channel->mASurround.mGoal = Level(channel->mFader + channel->mAuxA + channel->mRearLeft + channel->mBack);
                    channel->mBSurround.mGoal = Level(channel->mFader + channel->mAuxA + channel->mRearRight + channel->mBack);
                }
                control |= 0x4000;
                break;
            }
            channel->mFlags &= ~kMixChanged;
            channel->mFlags |= kMixRamps;
            newMix = 1;
        }
        if (newVolume) {
            voice->mParams.mVolume.mVolume = channel->mVolume.mNow;
            voice->mParams.mVolume.mStep = (channel->mVolume.mGoal - channel->mVolume.mNow) / kFrameSamples;
            voice->mSync |= kAxSyncVolume;
        }
        if (newMix) {
            u16* mix = (u16*)&voice->mParams.mMix;
            if ((*mix++ = channel->mMainLeft.mNow) != 0) control |= 0x1;
            if ((*mix++ = (channel->mMainLeft.mGoal - channel->mMainLeft.mNow) / kFrameSamples) != 0) control |= 0x8;
            if ((*mix++ = channel->mMainRight.mNow) != 0) control |= 0x2;
            if ((*mix++ = (channel->mMainRight.mGoal - channel->mMainRight.mNow) / kFrameSamples) != 0) control |= 0x8;
            if ((*mix++ = channel->mALeft.mNow) != 0) control |= 0x10;
            if ((*mix++ = (channel->mALeft.mGoal - channel->mALeft.mNow) / kFrameSamples) != 0) control |= 0x40;
            if ((*mix++ = channel->mARight.mNow) != 0) control |= 0x20;
            if ((*mix++ = (channel->mARight.mGoal - channel->mARight.mNow) / kFrameSamples) != 0) control |= 0x40;
            if ((*mix++ = channel->mBLeft.mNow) != 0) control |= 0x200;
            if ((*mix++ = (channel->mBLeft.mGoal - channel->mBLeft.mNow) / kFrameSamples) != 0) control |= 0x800;
            if ((*mix++ = channel->mBRight.mNow) != 0) control |= 0x400;
            if ((*mix++ = (channel->mBRight.mGoal - channel->mBRight.mNow) / kFrameSamples) != 0) control |= 0x800;
            if ((*mix++ = channel->mBSurround.mNow) != 0) control |= 0x1000;
            if ((*mix++ = (channel->mBSurround.mGoal - channel->mBSurround.mNow) / kFrameSamples) != 0) control |= 0x2000;
            if ((*mix++ = channel->mMainSurround.mNow) != 0) control |= 0x4;
            if ((*mix++ = (channel->mMainSurround.mGoal - channel->mMainSurround.mNow) / kFrameSamples) != 0) control |= 0x8;
            if ((*mix++ = channel->mASurround.mNow) != 0) control |= 0x80;
            if ((*mix++ = (channel->mASurround.mGoal - channel->mASurround.mNow) / kFrameSamples) != 0) control |= 0x100;
            voice->mParams.mMixerControl = control;
            voice->mSync |= kAxSyncMix | kAxSyncMixerControl;
        }
    }

    if (sStreamGoal > sStreamStep) {
        sStreamStep++;
        AISetStreamVolLeft(sStreamVolumes[sStreamStep]);
        AISetStreamVolRight(sStreamVolumes[sStreamStep]);
    } else if (sStreamGoal < sStreamStep) {
        sStreamStep--;
        AISetStreamVolLeft(sStreamVolumes[sStreamStep]);
        AISetStreamVolRight(sStreamVolumes[sStreamStep]);
    }
}
