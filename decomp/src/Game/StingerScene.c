#include "Engine/Actor.h"
#include "Engine/gcn_dgd.h"
#include "Engine/GameState.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Game/Body.h"
#include "Game/Camera.h"
#include "Game/CameraWork.h"
#include "Game/Control.h"
#include "Game/HudFlags.h"
#include "Game/Items.h"
#include "Game/LooseThing.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/SpeechQueue.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Game/Target.h"
#include "Runtime/String.h"
#include "Sound/Voice.h"

/* A scene in the first view: Snake stands with the Stinger and can only look around a little, while somebody speaks. Letting go of the
   button that shoots makes him say something instead. Afterwards a function of the script is called. (A guess: Rex
   holds the ninja, and Snake can't bring himself to shoot.) */

enum { kStinger = 7 };

typedef struct StingerScene {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    s32 mMap;                       /* 0x020 */
    s32 mName;                      /* 0x024 */
    s32 mTime;                      /* 0x028  frames */
    s32 mTime2;                     /* 0x02C  the same, not used here */
    u8 x30_[8];
    s32 mVoiceTime;                 /* 0x038  counted down, not used here */
    s32 mPhase;                     /* 0x03C  1: the speech goes on */
    s32 mVoice;                     /* 0x040  what Snake says */
    u32 mButtons;                   /* 0x044 */
    s32 mStickX, mStickY;           /* 0x048  -128 to 127 */
    s32 mFacing;                    /* 0x050  the option r */
    s32 mTurn;                      /* 0x054  so far he looks to the side */
    s32 mItem;                      /* 0x058  what he had in his hands before */
    s32 mWeapon;                    /* 0x05C */
    Control mControl;               /* 0x060 */
    u8 x140_[0xB0];
    Body mBody;                     /* 0x1F0 */
    u8 x21c_[0x120];
    Lighting mLighting;             /* 0x33C */
    u8 x3bc_[4];
    Target mTarget;                 /* 0x3C0 */
    s32 mScript;                    /* 0x480  the option e: called at the end */
    s32 mSpeaks;                    /* 0x484 */
    Camera* mCamera;                /* 0x488  not used here */
    s32 mText;                      /* 0x48C  the option s: the speech's subtitle */
    s32 mWait;                      /* 0x490  frames after the script's function, -1: not yet called */
    s32 mIsOver;                    /* 0x494 */
    s32 mHasMoved;                  /* 0x498  somebody looked around: until then the view is in the middle */
} StingerScene;
CHECK_OFFSETOF(StingerScene, mControl, 0x60);
CHECK_OFFSETOF(StingerScene, mBody, 0x1F0);
CHECK_OFFSETOF(StingerScene, mTarget, 0x3C0);
CHECK_SIZEOF(StingerScene, 0x4A0);


static s32 sPitchMost = -100, sPitchLeast = -400;       /* how far he can look, up and down */
static s32 sTurnMost = 150, sTurnLeast = -150;          /* and to the sides */
static s32 sSaysWithout[4] = {0x788, 0x789, 0x78A, 0x78B};     /* what he says without ammunition, */
static s32 sSays[4] = {0x784, 0x785, 0x786, 0x787};            /* and with it */
static Vec4 sSize = {500.0f, 500.0f, 500.0f, 0.0f};

/* These two: if the player wants up and down exchanged. */
static void StingerSceneSwapButtons(u32* buttons) {
    u32 kept;

    if (!(gState->mFlags & 0x40) || (gGameStatus & 0x10000000)) {
        return;
    }
    kept = *buttons & (kPadUp | kPadDown);
    *buttons &= ~(kPadUp | kPadDown);
    if (kept & kPadUp) {
        *buttons |= kPadDown;
    }
    if (kept & kPadDown) {
        *buttons |= kPadUp;
    }
}

static void StingerSceneSwapStick(s32* y) {
    if (!(gState->mFlags & 0x40) || (gGameStatus & 0x10000000)) {
        return;
    }
    *y = -(*y - 255);
}

/* A stick's place from its middle, 0 as long as it is near that. */
#define FROM_MIDDLE(v)              \
    if (v >= 0x80) {                \
        v -= 0xC0;                  \
        if (v < 0) {                \
            v = 0;                  \
        }                           \
    } else {                        \
        v -= 0x40;                  \
        if (v > 0) {                \
            v = 0;                  \
        }                           \
    }

static void StingerSceneReadPad(StingerScene* self) {
    u32 buttons;
    s32 y;
    s32 x;

    x = 0;
    y = 0;
    buttons = gPads[0].mButtons;
    if (gPads[0].mSticks & 6) {
        x = gPads[0].mLeftX;
        y = gPads[0].mLeftY;
        FROM_MIDDLE(x);
        FROM_MIDDLE(y);
        x = x * 128 / 64;
        y = y * 128 / 64;
    }
    if (x == 0 && y == 0) {
        if (buttons & kPadLeft) {
            x = -128;
        }
        if (buttons & kPadRight) {
            x = 127;
        }
        if (buttons & kPadUp) {
            y = -128;
        }
        if (buttons & kPadDown) {
            y = 127;
        }
    }
    if (x != 0 || y != 0) {
        self->mHasMoved = 1;
    }
    if (gSnakeStatus & 1) {
        StingerSceneSwapButtons(&buttons);
        y += 128;
        StingerSceneSwapStick(&y);
        y -= 128;
    }
    self->mButtons = buttons;
    self->mStickX = x;
    self->mStickY = y;
}

static void StingerSceneUpdate(StingerScene* self) {
    s32 hasEnded;
    s32 pitch;
    s32 turn;
    s32 sound;

    HudFlagsSet(0x30003);
    self->mTime++;
    self->mTime2++;
    StingerSceneReadPad(self);

    pitch = FirstPersonPitch[0].x + 100;
    pitch += self->mStickY / 8;
    if (pitch > sPitchMost) {
        pitch = sPitchMost;
    }
    if (pitch < sPitchLeast) {
        pitch = sPitchLeast;
    }
    FirstPersonPitch[0].x = pitch - 100;
    turn = self->mTurn;
    turn -= self->mStickX / 4;
    if (turn > sTurnMost) {
        turn = sTurnMost;
    }
    if (turn < sTurnLeast) {
        turn = sTurnLeast;
    }
    self->mTurn = turn;
    gSnakeControl->mTurn.y = self->mFacing + self->mTurn;
    if (!self->mHasMoved) {
        FirstPersonPitch[0].x = (sPitchLeast + sPitchMost) / 2 - 100;
    }

    hasEnded = SpeechHasEnded();
    if (SpeechWasPlaying()) {
        if ((gPads[0].mReleased & kPadSquare) && !fn_80051BB0(self->mVoice, 0, 0)) {
            if (AmmoCount(kStinger) < 1) {
                sound = sSaysWithout[rand() & 3];
            } else {
                sound = sSays[rand() & 3];
            }
            self->mVoice = SoundStartWith(sound, 63, NULL, 0x29, 0);
            self->mVoiceTime = 60;
        }
    } else if (self->mTime < 30) {
        if (self->mTime == 20) {
            gPadMasks[0].mGame = kPadDirections | kPadStart | kPadSelect | kPadSquare;
            gPads[0].mFlags |= kPadMasked | kPadMaskedByScript;
            gSnakeStatus |= 0x20000000000LL;
        }
        if (self->mTime < 5) {
            gSnakeControl->mRotation.y = self->mFacing;
            gSnakeControl->mTurn.y = self->mFacing;
            lbl_80556E14 = 0;
            SnakeActorPtr->mObject->mFlags |= 0x3000;
        }
        if (self->mTime == 3) {
            gPadMasks[0].mGame = 0;
            self->mWeapon = gState->mWeapon;
            gState->mWeapon = kStinger;
            self->mItem = gState->mItem;
            gState->mItem = 0;
        }
    } else if (self->mPhase == 0) {
        self->mSpeaks = 1;
        gGameStatus &= ~0x10000000;
        self->mPhase = 1;
    } else if (self->mPhase == 1) {
        if (hasEnded || self->mIsOver) {
            if (self->mWait < 0) {
                ScriptCall(self->mScript, NULL);
                HudWindowFlags |= 0xF;
                self->mWait = 90;
                self->mIsOver = 1;
            } else if (self->mWait == 0) {
                if (self->mScript) {
                    gPadMasks[0].mGame = 0;
                    gSnakeStatus &= ~0x20000000000LL;
                    lbl_7F4934CC = 8;
                    gState->mItem = self->mItem;
                    gState->mWeapon = self->mWeapon;
                    gPads[0].mFlags &= ~(kPadMasked | kPadMaskedByScript);
                    gPads[0].mButtons = 0;
                    gPads[0].mPressed = 0;
                    gPads[0].mReleased = 0;
                    ActorEnd(self);
                    return;
                }
            } else {
                self->mWait--;
            }
        }
    }

    if (self->mVoiceTime) {
        self->mVoiceTime--;
    }
    fn_7F04291C(&self->mBody);
    self->mControl.mHeight = self->mBody.mHeight;
    self->mControl.mStep.y = -32.0f;
    fn_7F023170(&self->mControl);
    fn_7F0429C4(&self->mBody);
    if (self->mSpeaks) {
        SpeechUpdate();
    }
}

static void StingerSceneEnd(StingerScene* self) {
    fn_7F042AAC(&self->mBody);
    fn_7F023E10(&self->mControl);
}

static s32 StingerSceneInit(StingerScene* self, s32 name, s32 map) {
    Control* control;
    Body* body;
    LooseThing* thing;

    if (ScriptFind('e') != NULL) {
        self->mScript = ScriptValue(ScriptMore());
    }
    if (ScriptFind('s') != NULL) {
        self->mText = ScriptValue(ScriptMore());
    }
    gPadMasks[0].mGame = 0;
    gPads[0].mReleased = 0;
    gPads[0].mPressed = 0;
    gPads[0].mButtons = 0;
    gState->x126_ = 0;
    FirstPersonFlag[0] = 2;
    self->mFacing = ScriptNumber('r', 0);

    control = &self->mControl;
    fn_7F022FB4(control, 1, map, 0);
    fn_7F023F7C(control, 0, -2, 0);
    if (ScriptFind('n') != NULL) {
        ScriptFloats3(ScriptMore(), &control->mPosition.x);
        ScriptFloats3(ScriptMore(), (f32*)&control->mTurn);     /* the game's mistake: angles are s16 */
        control->mRotation = control->mTurn;
    }
    body = &self->mBody;
    fn_7F04272C(body, 0x65729F, 0x1000122);
    fn_7F042C2C(body, 2, 0x1645A8, 0x20000);
    fn_7F042C94(body, 0, 46, 0, 0, 0);
    fn_7F042B20(body, &self->mLighting);
    fn_7F023E5C(control, body);
    fn_7F04291C(body);
    control->mPosition.y += body->mHeight;
    fn_7F023170(control);
    fn_7F0429C4(body);

    TargetInit(&self->mTarget, 0x2000091, self->mMap, 2, &sSize, &lbl_7F493220);
    TargetAdd(&self->mTarget);
    TargetSetPlace(&self->mTarget, &control->mPosition, gCurrentMap);
    self->mTarget.mFlags |= 0x200200;
    if (lbl_80580949) {
        for (thing = lbl_805809C0; thing != NULL; thing = thing->mNext) {
            thing->mFlags |= 1;
        }
    }
    lbl_80556E14 = 0;
    SpeechClear();
    SpeechAddVoice(0x1567);
    SpeechAddText(self->mText);
    self->mSpeaks = 0;
    self->mCamera = ViewGet(0);
    self->mWait = -1;
    self->mIsOver = 0;
    self->mHasMoved = 0;
    return 0;
}

void* NewStingerScene(s32 name, s32 map) {
    StingerScene* self = ActorNew(4, 0x2000, sizeof(StingerScene), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StingerSceneUpdate, (ActorFunc)StingerSceneEnd);
        if (StingerSceneInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mMap = map;
        self->mName = name;
    }
    return self;
}
