#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Script.h"
#include "Engine/Thread.h"
#include "Runtime/String.h"
#include "Game/Codec.h"
#include "Game/CodecFace.h"
#include "Game/CodecPress.h"
#include "Game/CodecScreen.h"
#include "Game/CodecScript.h"
#include "Game/Font.h"
#include "Sdk/OS.h"

/* The commands of a conversation on the codec. The script runs in a thread of its own: most commands write down what they want (CodecOrder)
   and sleep until Game/Codec.c has done it. The names in quotes were found by their hashes. */


enum { kMaxNumbers = 10, kMaxAnswers = 10 };
enum { kSnake = 0xB7F564 };         /* the hash of the one who is always on the right side (a guess) */

static s32 sNumbers[kMaxNumbers];                           /* 80573090  up to -1 */
static char* sAnswers[kMaxAnswers];                         /* 805730B8 */
static CodecOrder* sOrder;                                  /* 805730E0 */
s32 lbl_805730E4;
s32 lbl_805730E8;
s32 lbl_805730EC;

static void CodecSay(char* text, s32 name) {
    sOrder->mWhat = kCodecSay;
    sOrder->mValues[0] = name;
    sOrder->mValues[1] = (s32)text;
    fn_8000D478();
}

static void CodecVox(s32 stream, s32 text) {
    sOrder->mWhat = kCodecVox;
    sOrder->mValues[0] = stream;
    sOrder->mValues[1] = text;
    fn_8000D478();
}

static void CodecMovie(s32 movie) {
    sOrder->mWhat = kCodecMovie;
    sOrder->mValues[0] = movie;
    fn_8000D478();
}

/* "movie": which one, what to do while it plays */
static s32 MovieCommand(char* at) {
    s32 kind;
    s32 block;

    CodecMovie(ScriptNextNumber());
    ScriptRead(ScriptMore(), &kind, &block);
    ScriptRun((char*)block, NULL);
    return 0;
}

/* "vox": the same with speech */
static s32 VoxCommand(char* at) {
    s32 kind;
    s32 block;
    s32 stream = ScriptNextNumber();
    s32 text = ScriptNextNumber();

    CodecVox(stream, text);
    ScriptRead(ScriptMore(), &kind, &block);
    ScriptRun((char*)block, NULL);
    return 0;
}

/* "talk": who, a picture, how long it fades. "m": what he says */
static s32 TalkCommand(char* at) {
    s32 side;
    s32 name = ScriptNextNumber();
    s32 texture = ScriptNextNumber();
    s32 fade = ScriptNextNumber();
    s32 waits = 0;
    void* face;

    if (fade > 0) {
        waits = 1;
    }
    side = name == kSnake;
    OSInitSemaphore(&gCodecSemaphores[side], 1);
    fn_7F19D5AC(side, name, texture, fade, waits);
    face = fn_7F1A02F4(0, 0, side, texture, name);
    fn_7F18DB48(side, face);
    if (waits) {
        fn_8000D478();
    }
    if (ScriptFind('m') != NULL) {
        while (ScriptMore() != NULL) {
            CodecSay(ScriptNextString(), name);
        }
    }
    return 0;
}

/* "block": three numbers that aren't used, a place on the disc, what to do then */
static s32 BlockCommand(char* at) {
    s32 kind;
    s32 block;
    s32 place;

    ScriptNextNumber();
    ScriptNextNumber();
    ScriptNextNumber();
    place = ScriptNextNumber();
    sOrder->mWhat = kCodecBlock;
    sOrder->mValues[0] = place;
    fn_8000D478();
    ScriptRead(ScriptMore(), &kind, &block);
    ScriptRun((char*)block, NULL);
    return 0;
}

/* "motion": a side, a picture, who it is, how long it fades. "a": without the noise */
static s32 MotionCommand(char* at) {
    s32 side = ScriptNextNumber();
    s32 texture = ScriptNextNumber();
    s32 person = ScriptNextNumber();
    s32 fade = ScriptNextNumber();

    if (ScriptFind('a') != NULL) {
        sOrder->mWhat = kCodecMotionAlone;
    } else {
        sOrder->mWhat = kCodecMotion;
    }
    sOrder->mValues[0] = side;
    sOrder->mValues[1] = texture;
    sOrder->mValues[2] = person;
    sOrder->mValues[3] = fade;
    OSInitSemaphore(&gCodecSemaphores[side], 1);
    if (fade <= 0x100) {
        fn_8000D478();
    }
    return 0;
}

static s32 PoseCommand(char* at) {
    s32 d = -1;
    s32 o = -1;
    s32 q = 0;
    s32 n = -1;
    s32 b = -1;
    s32 isW = 0;
    s32 side = ScriptNextNumber();

    if (ScriptFind('n') != NULL) {
        n = ScriptNextNumber();
    }
    if (ScriptFind('d') != NULL) {
        d = ScriptNextNumber();
    }
    if (ScriptFind('b') != NULL) {
        b = ScriptNextNumber();
    }
    if (ScriptFind('o') != NULL) {
        o = ScriptNextNumber();
    }
    if (ScriptFind('q') != NULL) {
        q = ScriptNextNumber();
    }
    if (ScriptFind('W') != NULL) {
        isW = 1;
    }
    sOrder->mWhat = kCodecPose;
    sOrder->mValues[0] = side;
    sOrder->mValues[1] = n;
    sOrder->mValues[2] = d;
    sOrder->mValues[3] = isW;
    lbl_805730EC = b;
    lbl_805730E8 = o;
    lbl_805730E4 = q;
    fn_8000D478();
    return 0;
}

/* "object" */
static s32 ObjectCommand(char* at) {
    s32 a = ScriptNextNumber();
    s32 b = ScriptNextNumber();
    s32 c = ScriptNextNumber();
    s32 d = ScriptNextNumber();
    s32 e = ScriptNextNumber();

    sOrder->mWhat = kCodecObject;
    sOrder->mValues[0] = a;
    sOrder->mValues[1] = b;
    sOrder->mValues[2] = 2 + c + d;
    sOrder->mValues[3] = e;
    fn_8000D478();
    return 0;
}

static s32 NothingCommand(char* at) {
    ScriptNextNumber();
    ScriptNextNumber();
    ScriptNextNumber();
    return 0;
}

static s32 LightColorCommand(char* at) {
    s32 side = ScriptNextNumber();
    s32 r = ScriptNextNumber();
    s32 g = ScriptNextNumber();
    s32 b = ScriptNextNumber();

    return fn_7F19F510(side, r, g, b) != 0 ? -1 : 0;
}

static s32 AmbientCommand(char* at) {
    s32 side = ScriptNextNumber();
    s32 r = ScriptNextNumber();
    s32 g = ScriptNextNumber();
    s32 b = ScriptNextNumber();

    return fn_7F19F588(side, r, g, b) != 0 ? -1 : 0;
}

static s32 LightPlaceCommand(char* at) {
    s32 side = ScriptNextNumber();
    s32 x = ScriptNextNumber();
    s32 y = ScriptNextNumber();
    s32 z = ScriptNextNumber();

    return fn_7F19F4A8(side, x, y, z) != 0 ? -1 : 0;
}

static s32 TargetCommand(char* at) {
    s32 side = ScriptNextNumber();
    s32 value = ScriptNextNumber();

    sOrder->mWhat = kCodecTarget;
    sOrder->mValues[0] = side;
    sOrder->mValues[1] = value;
    fn_8000D478();
    return 0;
}

/* the four sounds of a side that L2 or R2 makes */
static s32 PressSoundsCommand(char* at) {
    s32 sounds[4];
    s32 side = ScriptNextNumber();
    s32 i;

    for (i = 0; i < 4; i++) {
        sounds[i] = ScriptNextNumber();
    }
    CodecPressSetSounds(side, sounds);
    return 0;
}

/* "rand": 0 to the number - 1 */
static s32 RandCommand(char* at) {
    s32 count = ScriptNextNumber();

    gScript.mResult = (rand() >> 16) % count;
    return 0;
}

static s32 GetFrequencyCommand(char* at) {
    gScript.mResult = fn_7F18DB28();
    return 0;
}

/* "setfreq" */
static s32 SetFrequencyCommand(char* at) {
    s32 frequency = ScriptNextNumber();

    sOrder->mWhat = kCodecSetFrequency;
    sOrder->mValues[0] = frequency;
    fn_8000D478();
    return 0;
}

/* "callcount" */
static s32 CallCountCommand(char* at) {
    gScript.mResult = fn_7F18DB38();
    return 0;
}

static s32 ShowCommand(char* at) {
    sOrder->mWhat = kCodecShow;
    sOrder->mValues[0] = 1;
    fn_8000D478();
    return 0;
}

static s32 HideCommand(char* at) {
    sOrder->mWhat = kCodecShow;
    sOrder->mValues[0] = 0;
    fn_8000D478();
    return 0;
}

static s32 EmptyCommand(char* at) {
    return 0;
}

#define PI 3.1415927f
#define FROM_THOUSANDTHS(x) ((x) / 1000.0f)
#define FROM_TURN(x) (PI * (2.0f * (x)) / 4096.0f)          /* 4096: once around */

/* "facecamera" */
static s32 FaceCameraCommand(char* at) {
    s32 values[6];
    s32 side = ScriptNextNumber();
    s32 i;
    f32 x, y;

    for (i = 0; i < 6; i++) {
        values[i] = ScriptNextNumber();
    }
    x = values[2];
    y = values[4];
    x = PI * (2.0f * x) / 4096.0f;
    y = PI * (2.0f * y) / 4096.0f;
    fn_7F19EF68(side, FROM_THOUSANDTHS(values[0]), FROM_THOUSANDTHS(values[1]), x, FROM_THOUSANDTHS(values[3]), y,
        FROM_THOUSANDTHS(values[5]));
    return 0;
}

#define FROM_HALF_TURN(x) (PI * (x) / 2048.0f)              /* 2048: half around */

/* "facelimit" */
static s32 FaceLimitCommand(char* at) {
    s32 values[5];
    s32 side = ScriptNextNumber();
    s32 i;

    for (i = 0; i < 5; i++) {
        values[i] = ScriptNextNumber();
    }
    fn_7F19EFE0(side, FROM_THOUSANDTHS(values[0]), FROM_HALF_TURN(values[1]), FROM_HALF_TURN(values[2]), FROM_HALF_TURN(values[3]),
        FROM_HALF_TURN(values[4]));
    return 0;
}

static s32 FaceValuesCommand(char* at) {
    s32 side = ScriptNextNumber();
    s32 b = ScriptNextNumber();
    s32 c = ScriptNextNumber();

    fn_7F19F00C(side, b, c);
    return 0;
}

/* writes a frequency into the list */
static s32 MemorySetCommand(char* at) {
    s32 place = ScriptNextNumber();
    s32 name = ScriptNextNumber();
    s32 frequency = ScriptNextNumber();

    CodecMemorySet(place, frequency, name);
    return 0;
}

static s32 MemoryGetCommand(char* at) {
    gScript.mResult = CodecMemoryFrequency(ScriptNextNumber());
    return 0;
}

/* "player" */
static s32 PlayerCommand(char* at) {
    s32 name = ScriptNextNumber();

    sOrder->mWhat = kCodecPlayer;
    sOrder->mValues[0] = name;
    fn_8000D478();
    return 0;
}

static s32 PressOffCommand(char* at) {
    sOrder->mWhat = kCodecPress;
    sOrder->mValues[0] = 0;
    fn_8000D478();
    return 0;
}

static s32 PressOnCommand(char* at) {
    sOrder->mWhat = kCodecPress;
    sOrder->mValues[0] = 1;
    fn_8000D478();
    return 0;
}

/* "selectmenu": how many answers. "s": the one to begin with, "m": their texts. The result is which one, or -1 */
static s32 SelectCommand(char* at) {
    s32 i;

    sOrder->mWhat = kCodecSelect;
    sOrder->mValues[0] = ScriptNextNumber();
    sOrder->mValues[1] = 0;
    if (ScriptFind('s') != NULL) {
        sOrder->mValues[1] = ScriptNextNumber();
    }
    if (ScriptFind('m') != NULL) {
        for (i = 0; i < sOrder->mValues[0]; i++) {
            sAnswers[i] = ScriptNextString();
        }
        sOrder->mValues[2] = (s32)sAnswers;
        fn_8000D478();
        if (sOrder->mResult == 0) {
            gState->mCodecChoice = gScript.mResult = sOrder->mChoice;
        } else {
            gScript.mResult = gState->mCodecChoice = -1;
        }
    }
    return 0;
}

/* "savemode" */
static s32 SaveModeCommand(char* at) {
    sOrder->mWhat = kCodecSaveMode;
    fn_8000D478();
    return 0;
}

/* "wait" */
static s32 WaitCommand(char* at) {
    s32 time = ScriptNextNumber();

    sOrder->mWhat = kCodecWait;
    sOrder->mValues[0] = time;
    fn_8000D478();
    return 0;
}

/* "vibration": how strong. "t": how long */
static s32 VibrationCommand(char* at) {
    s32 strength = ScriptNextNumber();
    s32 time = 0;

    if (ScriptFind('t') != NULL) {
        time = ScriptNextNumber();
    }
    sOrder->mWhat = kCodecVibrate;
    sOrder->mValues[0] = strength;
    sOrder->mValues[1] = time;
    fn_8000D478();
    return 0;
}

static s32 ShakeCommand(char* at) {
    s32 value = ScriptNextNumber();
    s32 t = 0;
    s32 a;

    if (ScriptFind('t') != NULL) {
        t = ScriptNextNumber();
    }
    a = 0;
    if (ScriptFind('a') != NULL) {
        a = ScriptNextNumber();
    }
    sOrder->mWhat = kCodecShake;
    sOrder->mValues[0] = value;
    sOrder->mValues[1] = t;
    sOrder->mValues[2] = a;
    fn_8000D478();
    return 0;
}

/* a side, a texture. "s": two numbers, 60 and 10 without it, "f": a list */
static s32 PictureCommand(char* at) {
    s32 side = ScriptNextNumber();
    s32 texture = ScriptNextNumber();
    s32 first = 60;
    s32 second = 10;
    s32 count;
    char* next;

    if (ScriptFind('s') != NULL) {
        first = ScriptNextNumber();
        second = ScriptNextNumber();
    }
    count = 0;
    if (ScriptFind('f') != NULL) {
        for (count = 0; (next = ScriptMore()) != NULL; count++) {
            sNumbers[count] = ScriptValue(next);
        }
    }
    sNumbers[count] = -1;
    sOrder->mWhat = kCodecPicture;
    sOrder->mValues[0] = side << 24 | texture & 0xFFFFFF;
    sOrder->mValues[1] = (s32)sNumbers;
    sOrder->mValues[2] = first;
    sOrder->mValues[3] = second;
    fn_8000D478();
    return 0;
}

/* "noise": a side, on or off. "t": how long */
static s32 NoiseCommand(char* at) {
    s32 side = ScriptNextNumber();
    s32 on = ScriptNextNumber();
    s32 time = 0;

    if (ScriptFind('t') != NULL) {
        time = ScriptNextNumber();
    }
    sOrder->mWhat = kCodecNoise;
    sOrder->mValues[0] = side;
    sOrder->mValues[1] = on;
    sOrder->mValues[2] = time;
    fn_8000D478();
    return 0;
}

/* "eyeclose" */
static s32 EyeCloseCommand(char* at) {
    s32 side = ScriptNextNumber();
    s32 name = ScriptNextNumber();

    fn_7F19EE2C(side, name);
    return 0;
}

/* "vibplay" */
static s32 VibPlayCommand(char* at) {
    s32 name = ScriptNextNumber();

    sOrder->mWhat = kCodecVibPlay;
    sOrder->mValues[0] = name;
    fn_8000D478();
    return 0;
}

static s32 EyesCommand(char* at) {
    s32 side = ScriptNextNumber();
    s32 on = ScriptNextNumber();

    sOrder->mWhat = kCodecEyes;
    sOrder->mValues[0] = side;
    sOrder->mValues[1] = on;
    fn_8000D478();
    return 0;
}

static s32 FaceFlagCommand(char* at) {
    s32 side = ScriptNextNumber();
    s32 on = ScriptNextNumber();

    fn_7F19EF30(side, on);
    return 0;
}

static const ScriptCommand sCommandList[39] = {
    {0x57C8D1, BlockCommand},
    {0x3B91EB, TalkCommand},
    {0xC89DEE, PressOffCommand},
    {0xC89DD3, PressOnCommand},
    {0x9658C, MovieCommand},
    {0x409C51, SelectCommand},
    {0x8BFA17, SaveModeCommand},
    {0xF271F8, PlayerCommand},
    {0x3490C5, MotionCommand},
    {0x359192, PoseCommand},
    {0x56A1B8, ObjectCommand},
    {0xEDE73A, NothingCommand},
    {0xBF1560, LightColorCommand},
    {0xABC569, AmbientCommand},
    {0xBF6017, LightPlaceCommand},
    {0x99515, PressSoundsCommand},
    {0x6C54BA, FaceCameraCommand},
    {0xEC568B, FaceFlagCommand},
    {0x5F6325, FaceLimitCommand},
    {0xDD5E29, FaceValuesCommand},
    {0xF576FE, MemorySetCommand},
    {0x4D912F, MemoryGetCommand},
    {0x3A9224, RandCommand},
    {0x84F1FB, GetFrequencyCommand},
    {0x74F2A2, SetFrequencyCommand},
    {0xCF8612, CallCountCommand},
    {0x1E658, VoxCommand},
    {0x84C3BC, TargetCommand},
    {0xCB4DDC, ShowCommand},
    {0xCB4DC1, HideCommand},
    {0x3D1194, WaitCommand},
    {0xC513B8, VibrationCommand},
    {0x4ADE41, ShakeCommand},
    {0xA4AA35, PictureCommand},
    {0x1932CC, NoiseCommand},
    {0x746E66, EmptyCommand},
    {0x6B11D5, EyeCloseCommand},
    {0x59DAF1, VibPlayCommand},
    {0xA48A83, EyesCommand}
};
static ScriptCommands sCommands = {NULL, 39, sCommandList};

/* The thread. The stage's own script and its font are put back at the end. */
static void CodecScriptRun(s32 r3, void* data) {
    ScriptFile before;
    CodecOrder* order = data;

    sOrder = order;
    ScriptGetFile(&before);
    ScriptLoad(order->mScript);
    ScriptAddCommands(&sCommands);
    FontSet(2, ScriptFont());
    order->mWhat = kCodecNothing;
    ScriptRunMain();
    ScriptRemoveCommands(&sCommands);
    ScriptSetFile(&before);
    FontSet(2, ScriptFont());
    order->mWhat = kCodecOver;
}

s32 CodecScriptStart(CodecOrder* order) {
    order->mWhat = -1;
    order->mThread = fn_8000D96C("CODECITP", CodecScriptRun, 31, order->mStack, order->mStackSize, order);
    return 0;
}
