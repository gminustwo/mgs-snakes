#include "Engine/Channel.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/CameraWork.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/Items.h"
#include "Game/MantisBoss.h"
#include "Game/MantisOrbit.h"
#include "Game/MantisThing.h"
#include "Game/SoundPlace.h"
#include "Game/SpeechQueue.h"
#include "Game/Status.h"
#include "Game/TankCamera.h"
#include "Sdk/MTX.h"
#include "Sound/Voice.h"

/* What Psycho Mantis does when (Game/MantisBoss.h): his acts, the scenes with Meryl, and the phases that lead from one to the next. */

enum { kNotSeen = 0x3000 };         /* Object.mFlags: kObjectNotIn for both views */
enum { kPadsOff = kPadOffInPause | kPadOffByScript | kPadOff };
enum { kStatusScene = 0x20000000 }; /* gGameStatus (a guess) */

/* parts of a figure */
enum { kChest = 2, kHand = 6, kHead = 12 };


extern Vec4 lbl_805578DC;           /* where he goes while he talks */

void fn_7F191328(s32 on);

static s32 sIsBack;                 /* 1: he goes back from where he dodged to */

void MantisBegin(Mantis* self, s32 time);
void MantisStrike(Mantis* self, s32 time);
void MantisComeNear(Mantis* self, s32 time);
void MantisSceneTalk(Mantis* self, s32 time);
void MantisSceneOver(Mantis* self, s32 time);
void MantisSceneMeryl2(Mantis* self, s32 time);

/* A shot that can't hurt him: he slips to the side and back again. */
void MantisDodge(Mantis* self, s32 time) {
    Matrix matrix;
    Vec4 way;
#ifdef __MWERKS__
    s32 side;
#else
    s32 side = 1;                   /* for the frames after the first, see below */
#endif
    s32 motion;

    if (time == 0) {
        self->xec4_ = 0;
        SoundPlayAt(0x6D0, &self->mControl.mPosition, 1);
        if (!fn_7F045A84(self, 0x1000)) {
            if (self->mHits == 1) {
                SpeechAddVoice(self->mVoices[4]);
                SpeechAddText(self->mTexts[4]);
            } else if (self->mHits == 3) {
                SpeechAddVoice(self->mVoices[4]);
                SpeechAddText(self->mTexts[4]);
            } else if (self->mHits == 5) {
                SpeechAddVoice(self->mVoices[5]);
                SpeechAddText(self->mTexts[5]);
            }
        }
        fn_7F045A74(self, 0x1000);
        side = (gFrames & 1) ^ 1;
        self->mStep = side;
        fn_7F046114(self);
        self->mControl.mRotation = self->mControl.mTurn;
        if (self->mHitKind & 0x000800000004801CULL) {
            matrix = kIdentity;
            fn_7F0470C4(self, &matrix);
            fn_7F27727C(&matrix, 0x123, 1, 25, 5, 20000, 1000, (s16)gState->mWeapon);
        }
        self->mHitKind = 0;
        self->mFrom = self->mGoal;
        self->mFrom.w = self->mSpeed;
        way.y = way.z = 0.0f;
        way.x = side ? 700 : -700;
        motion = side ? 10 : 13;
        TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
        TransformPoints(&way, &self->mGoal, 1);
        self->mSpeed = 72.0f;
        MantisSetMotion(self, motion, 4);
        self->mBody.mObject->mFlags &= ~kNotSeen;
        fn_7F045A74(self, kMantisUnseen);
        if (self->mRefraction == 5) {
            self->mCount = 1;
        }
        fn_7F046FA8(self);
    }
    if (sIsBack == 0) {
        fn_7F0469EC(self);
    }
    if (self->mIsThere && sIsBack == 0) {
        self->mGoal = self->mFrom;
        self->mSpeed = self->mFrom.w;
        way.y = way.z = 0.0f;
        side = -side;               /* the game's mistake: it isn't set in this frame. In its register
                                     * MantisThink left the address of this function: never 0 */
        way.x = side ? 700 : -700;
        motion = side ? 10 : 13;
        TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
        TransformPoints(&way, &self->mGoal, 1);
        self->mSpeed = 144.0f;
        MantisSetMotion(self, motion, 4);
        self->mBody.mObject->mFlags &= ~kNotSeen;
        fn_7F045A74(self, kMantisUnseen);
        if (self->mRefraction == 5) {
            self->mCount = 1;
        }
        fn_7F046FA8(self);
        sIsBack = 1;
    }
    if (sIsBack == 1) {
        fn_7F0469EC(self);
        if (self->mIsThere && sIsBack == 1) {
            self->mGoal = self->mFrom;
            self->mSpeed = self->mFrom.w;
            fn_7F047D3C(self);
            fn_7F045A98(self, kMantisReacts);
            fn_7F047B98(self);
            if (self->mAct == MantisVanish) {
                fn_7F047B50(self, 180);
            } else {
                fn_7F047B50(self, 32);
            }
            fn_7F045B10(self, 0x200);
            if (self->mPhase == 0) {
                fn_7F046FF4(self);
            }
        }
    }
}

static void MantisFloat(Mantis* self) {
    self->xec4_ = 1;
    MantisSetMotion(self, 17, 4);
}

void MantisWait(Mantis* self, s32 time) {
    if (time == 0) {
        MantisFloat(self);
        fn_7F045A74(self, kMantisUnseen);
    }
    fn_7F046F04(self);
    if (!(*gAllyState & 4)) {
        fn_7F045AC0(self, MantisBegin);
    }
}

void MantisBegin(Mantis* self, s32 time) {
    if (time == 0) {
        self->xec4_ = 0;
        MantisSetMotion(self, 17, 4);
        fn_7F045A74(self, kMantisUnseen);
        if (self->mPhase == 0) {
            fn_7F046FF4(self);
        }
    }
    fn_7F046F04(self);
    if (*gAllyState & 4) {
        switch (self->mPhase) {
        case 0:
            fn_7F045AC0(self, MantisWait);
            break;
        case 4:
        case 6:
            self->mActNumber = 1;
            if (!(*gAllyState & 0x4000)) {
                fn_7F045AC0(self, MantisStrike);
            }
            break;
        default:
            fn_7F046B18(self, 80.0f);
            fn_7F045AC0(self, MantisGo);
            break;
        }
    }
}

static s32 sPatience = 360;         /* frames until he gives up a goal */

/* Flies to mGoal, faster and faster. */
void MantisGo(Mantis* self, s32 time) {
    s32 motion;
    Vec4 way;

    if (time == 0) {
        self->xec4_ = 0;
        self->xe64_ = fn_7F046C98(self);
        switch (self->xe64_) {
        case 1:
            motion = 2;
            break;
        case 3:
            motion = 5;
            break;
        case 4:
            motion = 8;
            break;
        default:
            motion = 11;
            break;
        }
        MantisSetMotion(self, motion, 4);
        self->mStep = 0;
        if (!fn_7F045A84(self, kMantisUnseen)) {
            SoundPlayAt(0x6D1, &self->mControl.mPosition, 1);
        }
    }
    if (time > 48) {
        self->mSpeed += 2.0f;
    }
    if (self->mPhase == 8) {
        self->mBody.mObject->mFlags |= kNotSeen;
    }
    switch (self->mStep) {
    case 0:
        if (MantisMotionDone(self)) {
            MantisSetMotion(self, self->mBody.mMotion->mLayers->mNumber + 2, 4);
            self->mStep = 1;
        }
        break;
    case 1:
        fn_7F046890(self);
        if (self->mIsThere) {
            MantisSetMotion(self, self->mBody.mMotion->mLayers->mNumber - 1, 4);
            self->mStep = 2;
        } else if (self->mTime >= sPatience) {
            VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
            way.y = 0.0f;
            if (VecLength(&way) <= 4000.0f && self->mIsNear) {
                sPatience += 10;
            } else {
                MantisSetMotion(self, self->mBody.mMotion->mLayers->mNumber - 1, 4);
                self->mStep = 2;
            }
        }
        if (self->x1118_ == 1 && (s8)self->mControl.mWallCount == 0) {
            break;
        }
    case 2:
        self->x1118_ = 0;
        if (MantisMotionDone(self)) {
            if (self->mIsNear) {
                VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
                way.y = 0.0f;
                if (VecLength(&way) <= 4000.0f) {
                    MantisSetMotion(self, self->mBody.mMotion->mLayers->mNumber + 2, 4);
                    self->mStep = 1;
                    if (self->mIsThere) {
                        fn_7F046B18(self, 80.0f);
                    }
                    break;
                }
            }
            fn_7F046D4C(self);
        }
        break;
    }
    if (fn_7F045A84(self, kMantisFloats)) {
        self->mControl.mStep.y += 2.0f;
    } else {
        self->mControl.mStep.y += 34.0f;
    }
    if (self->mPhase == 3) {
        lbl_805578DC = self->mControl.mPosition;
    }
    fn_7F0478D0(self);
}

/* To the middle of the wall that the things of a kind are thrown from. */
#define GO_TO_THROW(speed)                              \
    if (self->mThrowKind == 0) {                        \
        x = -5000;                                      \
    } else if (self->mThrowKind == 1) {                 \
        x = -500;                                       \
    } else {                                            \
        x = 4000;                                       \
    }                                                   \
    fn_7F0467CC(self, x, -1250.0f, speed)

/* What all attacks do while they go on: he hovers when he has come to his place. */
#define HOVER(go)                                       \
    if (self->mStep == 0 && !self->mIsThere) {          \
        go(self);                                       \
        if (self->mIsThere) {                           \
            MantisSetMotion(self, 16, 4);                   \
            self->mStep = 1;                            \
        }                                               \
    }

void MantisCircleAct(Mantis* self, s32 time) {
    MantisAct next;
    s32 x;

    if (time == 0) {
        if (self->mAttack == NULL && !fn_7F045A84(self, kMantisAttacked)) {
            self->mHitKind = 0;
            fn_7F045C2C(self, 0x6B6);
            NewMantisCircle();
            self->mAttack = &gMantisCircle;
        }
        MantisFloat(self);
        fn_7F047894(self, 4);
        fn_7F045A74(self, kMantisUnseen);
        self->mBody.mObject->mFlags &= ~kNotSeen;
    }
    fn_7F045A74(self, kMantisUnseen);
    fn_7F046114(self);
    switch ((s64)self->mHitKind) {  /* here the steps of his way */
    case 0:
        if (gMantisCircle == 2) {
            fn_7F0467CC(self, -1000.0f, 2000.0f, 16.0f);
            self->mHitKind++;
        }
        break;
    case 1:
        fn_7F0469EC(self);
        if (self->mIsThere) {
            fn_7F0467CC(self, -1000.0f, -1400.0f, 16.0f);
            self->mHitKind++;
        }
        break;
    case 2:
        fn_7F0469EC(self);
        if (self->mIsThere) {
            fn_7F0467CC(self, -1000.0f, 2000.0f, 16.0f);
            self->mHitKind = 1;
        }
        break;
    }
    if (self->mAttack == NULL) {
        fn_7F045A74(self, kMantisAttacked);
        self->mHitKind = 0;
        self->mActNumber++;
        next = gMantisActs[self->mActNumber];
        if (next == MantisThrowAct) {
            self->mThrowKind = RandomUnsigned(64) % 3;
            GO_TO_THROW(80.0f);
            fn_7F045AC0(self, MantisGo);
        } else {
            fn_7F045AC0(self, next);
        }
    }
    if (gMantisCircle != 2) {
        self->mControl.mStep = lbl_7F493220;
    }
}

void MantisSwapAct(Mantis* self, s32 time) {
    if (time == 0) {
        if (self->mAttack == NULL && !fn_7F045A84(self, kMantisAttacked)) {
            if (gMantisSmashedA < 1 || gMantisSmashedB < 1) {
                fn_7F045C2C(self, 0x6B6);
                NewMantisSwap();
            }
            self->mAttack = &gMantisSwap;
            fn_7F0467CC(self, -1000.0f, -1400.0f, 48.0f);
        }
        fn_7F047894(self, 4);
        self->mIsThere = 0;
        MantisFloat(self);
        fn_7F045A74(self, kMantisUnseen);
    }
    self->mControl.mStep = lbl_7F493220;
    HOVER(fn_7F0469EC)
    fn_7F046114(self);
    if (self->mAttack == NULL) {
        fn_7F045A74(self, kMantisAttacked);
        self->mActNumber++;
        fn_7F045AC0(self, gMantisActs[self->mActNumber]);
        self->mAttack = NULL;
    }
}

void MantisSwarmAct(Mantis* self, s32 time) {
    if (time == 0) {
        if (self->mAttack == NULL && !fn_7F045A84(self, kMantisAttacked)) {
            if (!gMantisFell1 || !gMantisFell2) {
                NewMantisSwarm(0);
                fn_7F045C2C(self, 0x6B6);
            }
            self->mAttack = &gMantisSwarm;
            fn_7F0467CC(self, -1000.0f, -1400.0f, 48.0f);
        }
        self->mIsThere = 0;
        MantisFloat(self);
        fn_7F047894(self, 4);
        fn_7F045A74(self, kMantisUnseen);
    }
    fn_7F046114(self);
    self->mControl.mStep = lbl_7F493220;
    HOVER(fn_7F0469EC)
    if (self->mAttack == NULL) {
        fn_7F045A74(self, kMantisAttacked);
        self->mActNumber++;
        fn_7F045AC0(self, gMantisActs[self->mActNumber]);
        self->mAttack = NULL;
    }
}

void MantisOrbitAct(Mantis* self, s32 time) {
    MantisAct next;
    s32 x;

    if (time == 0) {
        if (self->mAttack == NULL && !fn_7F045A84(self, kMantisAttacked)) {
            fn_7F045C2C(self, 0x6B6);
            NewMantisOrbit();
            self->mAttack = &gMantisOrbit;
            fn_7F0467CC(self, -1000.0f, -1400.0f, 48.0f);
            lbl_805577B8++;
        }
        self->mIsThere = 0;
        MantisFloat(self);
        fn_7F047894(self, 4);
        fn_7F045A74(self, kMantisUnseen);
    }
    fn_7F046114(self);
    self->mControl.mStep = lbl_7F493220;
    HOVER(fn_7F0469EC)
    if (self->mAttack != NULL && time % 240 == 239) {
        self->x1124_ = 1;
        fn_7F046B18(self, 80.0f);
        fn_7F045AC0(self, MantisGo);
        self->x1124_ = 0;
    }
    if (self->mAttack == NULL) {
        fn_7F045A74(self, kMantisAttacked);
        self->mActNumber++;
        next = gMantisActs[self->mActNumber];
        if (next == MantisThrowAct) {
            self->mThrowKind = RandomUnsigned(64) % 3;
            GO_TO_THROW(80.0f);
            fn_7F045AC0(self, MantisGo);
        } else if (next == MantisCircleAct) {
            fn_7F0467CC(self, -1000.0f, -1400.0f, 80.0f);
            fn_7F045AC0(self, MantisGo);
        } else {
            fn_7F045AC0(self, next);
        }
        self->mAttack = NULL;
    }
}

void MantisStompAct(Mantis* self, s32 time) {
    s32 x;

    if (time == 0) {
        if (self->mAttack == NULL && !fn_7F045A84(self, kMantisAttacked)) {
            fn_7F045C2C(self, 0x6B6);
            NewMantisStomp();
            self->mAttack = &gMantisStomp;
        }
        self->mIsThere = 0;
        fn_7F0467CC(self, 0.0f, 500.0f, 48.0f);
        MantisFloat(self);
        self->mControl.mTurn.y = 0;
        fn_7F047894(self, 4);
        fn_7F045A74(self, kMantisUnseen);
    }
    fn_7F046114(self);
    self->mControl.mStep = lbl_7F493220;
    if (self->mStep == 0 && !self->mIsThere) {
        fn_7F046890(self);
        if (self->mIsThere) {
            self->xec4_ = 1;
            MantisSetMotion(self, 16, 4);
            self->mStep = 1;
        }
    }
    if (self->mAttack == NULL) {
        fn_7F045A74(self, kMantisAttacked);
        self->mAttack = NULL;
        self->mActNumber++;
        self->mThrowKind = RandomUnsigned(64) % 3;
        GO_TO_THROW(80.0f);
        fn_7F045AC0(self, MantisGo);
        self->mAttack = NULL;
    }
}

void MantisThrowAct(Mantis* self, s32 time) {
    s32 x;

    if (time == 0) {
        if (self->mAttack == NULL && lbl_805816D0 <= 0 && !fn_7F045A84(self, kMantisAttacked)) {
            fn_7F045C2C(self, 0x6B6);
            if (!gThrow1Done) {
                self->mAttack = &gMantisThrow1;
                NewMantisThrow(1, self->mThrowKind);
            }
            if (!gThrow2Done) {
                self->mAttack = &gMantisThrow2;
                NewMantisThrow(2, self->mThrowKind);
            }
            if (!gThrow3Done) {
                self->mAttack = &gMantisThrow3;
                NewMantisThrow(3, self->mThrowKind);
            }
            NewMantisMagazines(self->mThrowKind);
            if (gThrow1Done && gThrow2Done && gThrow3Done) {
                self->mAttack = &lbl_805816D0;
            }
        }
        self->mIsThere = 0;
        GO_TO_THROW(48.0f);
        MantisFloat(self);
        self->mControl.mTurn.y = 0;
        fn_7F047894(self, 4);
        fn_7F045A74(self, kMantisUnseen);
    }
    fn_7F046114(self);
    self->mControl.mStep = lbl_7F493220;
    if (self->mStep == 0 && !self->mIsThere) {
        fn_7F0469EC(self);
        if (self->mIsThere) {
            self->xec4_ = 1;
            MantisSetMotion(self, 16, 4);
            self->mStep = 1;
        }
    }
    if (self->mAttack == NULL) {
        fn_7F045A74(self, kMantisAttacked);
        self->mThrowKind = 0;
        self->mAttack = NULL;
        if (self->mActNumber == 9) {
            if (self->mBlackouts <= 1) {
                self->mActNumber = 0;
                fn_7F045AC0(self, MantisBlackout);
            } else {
                self->mActNumber = 1;
                fn_7F045AC0(self, MantisVanish);
            }
        } else if (gMantisActs[self->mActNumber] == MantisCircleAct) {
            fn_7F0467CC(self, -1000.0f, -1400.0f, 80.0f);
            fn_7F045AC0(self, MantisGo);
        } else {
            self->mActNumber++;
            fn_7F045AC0(self, gMantisActs[self->mActNumber]);
        }
    }
}

/* Several at once, by the difficulty. */
void MantisMostAct(Mantis* self, s32 time) {
    if (time == 0) {
        if (self->mAttack == NULL && !fn_7F045A84(self, kMantisAttacked)) {
            fn_7F045C2C(self, 0x6B6);
            switch (gState->mDifficulty) {
            case 10:
            case 20:
                NewMantisOrbit();
                self->mAttack = &gMantisOrbit;
                break;
            case 30:
                if (!gMantisFell1 || !gMantisFell2) {
                    NewMantisSwarm(0);
                }
                NewMantisOrbit();
                self->mAttack = &gMantisOrbit;
                break;
            case 40:
                if (!gMantisFell1 || !gMantisFell2) {
                    NewMantisSwarm(0);
                }
                NewMantisStomp();
                NewMantisOrbit();
                self->mAttack = &gMantisOrbit;
                break;
            default:
                if (!gMantisFell1 || !gMantisFell2) {
                    NewMantisSwarm(0);
                }
                if (gMantisSmashedA < 1 || gMantisSmashedB < 1) {
                    NewMantisSwap();
                }
                NewMantisStomp();
                NewMantisOrbit();
                self->mAttack = &gMantisOrbit;
                break;
            }
        }
        fn_7F045A74(self, kMantisUnseen);
        self->mIsThere = 0;
        fn_7F0467CC(self, -500.0f, -300.0f, 48.0f);
        MantisFloat(self);
        self->mBody.mObject->mFlags &= ~kNotSeen;
    }
    fn_7F046114(self);
    self->mControl.mStep = lbl_7F493220;
    HOVER(fn_7F0469EC)
    if (self->mAttack == NULL) {
        fn_7F045A74(self, kMantisAttacked);
        self->mActNumber = 10;
        fn_7F045AC0(self, MantisAllAct);
    }
}

void MantisAllAct(Mantis* self, s32 time) {
    if (time == 0) {
        if (self->mAttack == NULL && !fn_7F045A84(self, kMantisAttacked)) {
            fn_7F045C2C(self, 0x6B6);
            NewMantisCircle();
            if (!gThrow1Done) {
                NewMantisThrow(1, 1);
            }
            if (!gThrow2Done) {
                NewMantisThrow(2, 1);
            }
            if (!gThrow3Done) {
                NewMantisThrow(3, 1);
            }
            NewMantisMagazines(1);
            self->mAttack = &gMantisCircle;
        }
        fn_7F045A74(self, kMantisUnseen);
        self->mIsThere = 0;
        fn_7F0467CC(self, -500.0f, -300.0f, 48.0f);
        MantisFloat(self);
    }
    fn_7F046114(self);
    self->mControl.mStep = lbl_7F493220;
    HOVER(fn_7F0469EC)
    if (self->mAttack == NULL) {
        fn_7F045A74(self, kMantisAttacked);
        self->mActNumber = 9;
        fn_7F045AC0(self, MantisMostAct);
    }
}

/* A blow from the hand. */
void MantisStrike(Mantis* self, s32 time) {
    if (time == 0) {
        MantisSetMotion(self, 14, 4);
        fn_7F046114(self);
        NewMantisBall(&self->mBody.mObject->mParts[kHand].mMatrix, self->mControl.mTurn.y);
        fn_7F047894(self, 3);
        fn_7F045A74(self, kMantisUnseen);
        self->mControl.mFlags |= 2;
        self->mIsNear = 1;
    }
    self->mControl.mStep.y = 0.0f;
    if (time == 46) {
        fn_7F045C2C(self, 0x6B7);
    }
    if (MantisMotionDone(self)) {
        self->mActNumber++;
        switch (self->mPhase) {
        case 2:
            if (self->mActNumber == 4) {
                fn_7F0467CC(self, -1000.0f, -1400.0f, 80.0f);
                self->mControl.mFlags &= ~2;
                self->mIsNear = 0;
                fn_7F045AC0(self, MantisGo);
            } else {
                fn_7F045AC0(self, MantisVanish);
            }
            break;
        case 4:
        case 6:
            fn_7F045AC0(self, MantisWait);
            break;
        case 8:
            fn_7F045AC0(self, MantisVanish);
            break;
        }
    }
}

/* The screen goes black as if the television had lost its channel. Not when the player uses the other controller. */
void MantisBlackout(Mantis* self, s32 time) {
    s32 i, last;

    if (time == 0) {
        if (self->mPadsSwapped == 1) {
            goto over;
        }
        MantisSetMotion(self, 15, 4);
        fn_7F045A74(self, kMantisUnseen);
        fn_7F047B98(self);
        fn_7F047B50(self, 0);
        fn_7F045C2C(self, 0x6C0);
        HudFlagsSet(0x3F);
    }
    fn_7F046114(self);
    switch (self->mStep) {
    case 0:
        if (MantisMotionDone(self)) {
            MantisSetMotion(self, 17, 4);
            self->mIsNear = 1;
            fn_7F046B18(self, 80.0f);
            self->mControl.mPosition.x = self->mGoal.x;
            self->mControl.mPosition.z = self->mGoal.z;
            self->mIsBlack = 1;
            gState->x13e_ = 1;
            self->mStep = 1;
            for (i = 0; i < kPads; i++) {
                gPads[i].mFlags |= kPadsOff;
            }
            gGameStatus |= kStatusScene;
            HudFlagsSet(0x3F);
            fn_7F191328(1);
            SoundCommandNow(0x1FFFF01);
            fn_800516D4(0, 0xFFFF, 2, 3, 0, 3);
            fn_7F045B10(self, 0x80);
            if (self->xe2c_ != NULL) {
                ActorEndIfAlive(self->xe2c_);
            }
            self->xe2c_ = NULL;
        }
        break;
    case 1:
        fn_7F04779C();
        fn_7F0474B8(self, self->mCount);
        last = self->mBlackouts == 0 ? 346 : 218;
        if (self->mCount == 0) {
            fn_7F04779C();
        }
        if (++self->mCount == last) {
over:
            gGameStatus &= ~kStatusScene;
            HudFlagsClear(0x3F);
            HudFlagsSet(4);
            if (self->mPadsSwapped == 0) {
                fn_7F191328(0);
            }
            self->mPictureBack->mFlags |= 0x8000;
            self->mPicture1->mFlags |= 0x8000;
            self->mPicture2->mFlags |= 0x8000;
            fn_7F047B98(self);
            self->mIsBlack = 0;
            gState->x13e_ = 1;
            self->mBlackouts++;
            self->xfe8_ = 6;
            self->mActNumber = 1;
            fn_7F046FF4(self);
            fn_7F045B10(self, kMantisUnseen);
            self->mBody.mObject->mFlags |= kNotSeen;
            fn_7F045AC0(self, MantisAppear);
            for (i = 0; i < kPads; i++) {
                gPads[i].mFlags &= ~kPadsOff;
            }
            SoundCommandNow(0x1FFFF03);
            SoundCommandNow(0x1FFFF02);
            fn_7F045A74(self, 0x80);
        } else {
            fn_800516D4(0, 0xFFFF, 2, 3, 0, 3);
        }
        break;
    }
}

/* He flickers and is gone, to come back elsewhere. */
void MantisVanish(Mantis* self, s32 time) {
    s32 part;

    if (time == 0) {
        self->mIsNear = 1;
        self->x111c_ = 1;
        MantisSetMotion(self, 1, 4);
        fn_7F046FA8(self);
        fn_7F045B10(self, kMantisUnseen);
        if (!self->mIsNear) {
            fn_7F047B50(self, 0);
        }
        fn_7F047894(self, 3);
    }
    self->mControl.mPosition.y = 1761.0f;
    if (self->x1120_ == 1) {
        time += 150;
    }
    if (time >= 150) {
        part = time % 6;
        if (part == 0 && !fn_7F045A60(self, 1)) {
            self->mBody.mObject->mFlags &= ~kNotSeen;
        } else if (part == 2) {
            self->mBody.mObject->mFlags |= kNotSeen;
        }
    }
    if (lbl_8059F24C & 1) {
        self->mBody.mObject->mFlags &= ~kNotSeen;
    }
    if (time == 180) {
        SoundPlayAt(0x6D4, &self->mControl.mPosition, 1);
        fn_7F046FF4(self);
        self->mBody.mObject->mFlags |= kNotSeen;
        fn_7F046B18(self, 80.0f);
        fn_7F045AC0(self, MantisGo);
        self->x111c_ = 0;
        fn_7F045B10(self, 0x200);
        fn_7F047B50(self, 24);
        self->x1120_ = 0;
    }
}

void MantisAppear(Mantis* self, s32 time) {
    if (time == 0) {
        MantisSetMotion(self, 17, 4);
        fn_7F045B10(self, kMantisUnseen);
        if (self->mPhase == 2) {
            fn_7F045C2C(self, 0x6B5);
        }
        fn_7F047894(self, 3);
    }
    fn_7F0478D0(self);
    fn_7F046114(self);
    if (time == 0) {
        fn_7F045AC0(self, MantisComeNear);
    }
}

void MantisComeNear(Mantis* self, s32 time) {
    Vec4 way;
    s32 part;

    if (time == 0) {
        VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
        way.y = 0.0f;
        if (VecLength(&way) < 2500.0f) {
            fn_7F045AC0(self, MantisVanish);
            return;
        }
        MantisSetMotion(self, 17, 4);
        fn_7F047894(self, 3);
        fn_7F046FA8(self);
    }
    self->mControl.mStep.y = 0.0f;
    part = time % 6;
    if (part == 0 && !fn_7F045A60(self, 1)) {
        self->mBody.mObject->mFlags &= ~kNotSeen;
    } else if (part == 2) {
        self->mBody.mObject->mFlags |= kNotSeen;
    }
    if (time == 30) {
        fn_7F045A74(self, kMantisUnseen);
        if (!fn_7F045A60(self, 1)) {
            fn_7F045AA8(self, 1);
        }
        fn_7F045AC0(self, MantisStrike);
    }
    if (lbl_8059F24C & 1) {
        self->mBody.mObject->mFlags &= ~kNotSeen;
    }
}

void MantisDie(Mantis* self, s32 time) {
    s32 i;
    Vec4 way;
    Vec4 back;
    Vec4 from;
    Vec4 to;

    if (time == 0) {
        fn_7F04779C();
        SoundCommandNow(0x1FFFF06);
        fn_7F045AB0(self, kMantisInScene);
        for (i = 0; i < kPads; i++) {
            gPads[i].mFlags |= kPadsOff;
        }
        HudFlagsSet(0x3F);
        fn_7F045AE0();
        fn_7F045A74(self, 8);
        fn_7F047B50(self, 0);
        fn_7F046FA8(self);
        fn_7F045F68(0);
        fn_7F045FCC(self, 0);
        self->mBody.mObject->mFlags &= ~kNotSeen;
        MantisSetMotion(self, 20, 4);
        fn_7F045C2C(self, 0x6D7);
        from = self->mControl.mPosition;
        from.y = 1500.0f;
        to = gSnakePosition;
        to.y = 1500.0f;
        VecSubtract(&from, &to, &way);
        VecSetLength(&way, &back, VecLength(&way), 1500.0f);
        VecSubtract(&from, &back, &self->mFrom);
        self->mControl.mStep = lbl_7F493220;
        self->mCamera->mTarget = self->mControl.mPosition;
        VecSubtract(&self->mControl.mPosition, &gSnakePosition, &way);
        gSnakeControl->mTurn.y = VecYaw(&way);
        self->mCamera->mEye.x = SnakeActorPtr->mObject->mParts[kHead].mMatrix.mRow[3].x;
        self->mCamera->mEye.y = SnakeActorPtr->mObject->mParts[kHead].mMatrix.mRow[3].y;
        self->mCamera->mEye.z = SnakeActorPtr->mObject->mParts[kHead].mMatrix.mRow[3].z;
        self->mCamera->mAngles.y = gSnakeControl->mTurn.y;
        SnakeActorPtr->mObject->mFlags |= kNotSeen;
        self->mCamera->mIsOn = 1;
        self->mCount = 0;
    }
    if (self->mCount == 0) {
        self->mCamera->mTarget = self->mControl.mPosition;
    }
    if (self->mBody.mHeight < 1000.0f) {
        self->xec4_ = 1;
    }
    if (self->mBody.mHeight < 150.0f) {
        self->xec4_ = 2;
        if (self->mShake != NULL) {
            fn_7F2D2900(self->mShake, 0);
        }
    }
    if (time == 62) {
        SoundPlayAt(0x868, &self->mControl.mPosition, 1);
        self->mCount = 1;
    }
    FirstPersonFlag[0] = 1;
    if (self->mStep == 0) {
        if (MantisMotionDone(self)) {
            MantisSetMotion(self, 21, 4);
            fn_7F045B10(self, kMantisFloats);
            self->mControl.mStep.y = 0.0f;
            self->mStep++;
        }
    } else if (++self->mStep == 64) {
        fn_7F045BA8(self, -1);
        fn_7F04746C(self, -1);
    }
}

void MantisSceneOver(Mantis* self, s32 time) {
    if (time == 0) {
        MantisSetMotion(self, 1, 4);
        self->xec4_ = 0;
    }
}

void MantisSceneLeave(Mantis* self, s32 time) {
    s32 i;

    if (time == 0) {
        for (i = 0; i < kPads; i++) {
            gPads[i].mFlags |= kPadsOff;
        }
    }
    if (time == 48 && gState->mLife != 0 && gPlayStopWait == 0) {
        fn_7F045A98(self, kMantisInScene);
        fn_7F04746C(self, -1);
    }
}

/* What Snake holds must not get into the picture. */
#define HANDS_EMPTY()                                   \
    if (gItemFlags[gState->mItem] & 0x8024) {           \
        gState->mItem = 0;                              \
    }                                                   \
    if (gWeaponFlags[gState->mWeapon] & 0x40) {         \
        gState->mWeapon = 1;                            \
    }

void MantisSceneTalk(Mantis* self, s32 time) {
    Vec4 way;

    if (time == 0) {
        HANDS_EMPTY()
        self->xec4_ = 0;
        fn_7F02D178(0);
        HudFlagsSet(0xB);
        GameStatusSet(kStatusScene);
        MantisSetMotion(self, 1, 4);
        SpeechAddVoice(self->mVoices[3]);
        SpeechAddText(self->mTexts[3]);
        fn_7F046FA8(self);
        fn_7F045F68(0);
        fn_7F045FCC(self, 0);
        fn_7F045A74(self, kMantisUnseen);
        fn_7F046114(self);
        fn_7F047B50(self, 0);
        self->mIsThere = 0;
    }
    self->mBody.mObject->mFlags &= ~kNotSeen;
    if (!(gSnakeStatus & 0x400)) {
        VecSubtract(&self->mControl.mPosition, &gSnakePosition, &way);
        gSnakeControl->mTurn.y = VecYaw(&way);
    }
    switch (self->mStep) {
    case 0:
        self->mCamera->mTarget = self->mControl.mPosition;
        self->mCamera->mDistance = 5000;
        self->mCamera->mAngles.x = 0x352;
        self->mCamera->mAngles.y = 0x800;
        self->mCamera->mAngles.z = 0;
        CameraPlaceEye(self->mCamera, &self->mCamera->mTarget, &self->mCamera->mAngles, &self->mCamera->mDistance);
        VecClamp(&self->mCamera->mEye, &self->mCamera->mEyeMin, &self->mCamera->mEyeMax);
        self->mCamera->mIsOn = 1;
        if (SpeechWasSaid(self->mVoices[3])) {
            self->mStep++;
        }
        break;
    case 1:
        fn_7F046F04(self);
        self->mCamera->mTarget = self->mControl.mPosition;
        self->mCamera->mAngles.x = 0x352;
        self->mCamera->mAngles.y = 0x800;
        self->mCamera->mAngles.z = 0;
        self->mCamera->mDistance = 5000;
        CameraPlaceEye(self->mCamera, &self->mCamera->mTarget, &self->mCamera->mAngles, &self->mCamera->mDistance);
        VecClamp(&self->mCamera->mEye, &self->mCamera->mEyeMin, &self->mCamera->mEyeMax);
        self->mCamera->mIsOn = 1;
        self->x1118_ = 1;
        fn_7F045AC0(self, MantisGo);
        break;
    }
}

#define COPY_PLACE(to, object, part)                                    \
    (to).x = (object)->mParts[part].mMatrix.mRow[3].x;                  \
    (to).y = (object)->mParts[part].mMatrix.mRow[3].y;                  \
    (to).z = (object)->mParts[part].mMatrix.mRow[3].z

#define COPY_PLACE4(to, object, part)                                   \
    COPY_PLACE(to, object, part);                                       \
    (to).w = (object)->mParts[part].mMatrix.mRow[3].w

/* Meryl gets up, and he makes her... (a guess) */
void MantisSceneMeryl(Mantis* self, s32 time) {
    Vec4 from;
    Vec4 to;
    Vec4 way;

    if (time == 0) {
        fn_7F045C2C(self, 0x6B6);
        MantisSetMotion(self, 1, 4);
        fn_7F04746C(self, 7);
        from = gAllyPosition;
        from.y = 0.0f;
        to = gSnakePosition;
        to.y = 0.0f;
        VecSubtract(&from, &to, &way);
        if (VecLength(&way) < 1100.0f) {
            self->mIsHeld = 1;
        }
        fn_7F047974(self);
    }
    switch (self->mStep) {
    case 0:
        self->mCount++;
        if (self->mCount == 3) {
            SnakeActorPtr->mObject->mFlags |= kNotSeen;
        }
        if (self->mIsHeld == 1) {
            COPY_PLACE4(from, self->mBody.mObject, kChest);
        } else {
            from = gAllyPosition;
            if (fn_7F045A84(self, 0x4000)) {
                self->mBody.mObject->mFlags |= kNotSeen;
            }
        }
        COPY_PLACE(to, SnakeActorPtr->mObject, kHead);
        if (self->mCount == 1) {
            fn_7F047588(self, &from, &to, 4000.0f, &self->mControl.mTurn.y, &gSnakeControl->mTurn.y);
        }
        fn_7F046114(self);
        if (!(*gAllyState & 4)) {
            fn_7F02D178(1);
            HudFlagsClear(0xB);
            GameStatusClear(kStatusScene);
            FirstPersonFlag[0] = 0;
            self->mCount = 0;
            self->mStep++;
        }
        break;
    case 1:
        if (++self->mCount == 12) {
            SnakeActorPtr->mObject->mFlags &= ~kNotSeen;
            gGameStatus &= ~kStatusScene;
            fn_7F047B98(self);
            fn_7F045BA8(self, 4);
            fn_7F045A98(self, kMantisInScene);
            self->mCamera->mIsOn = 0;
            self->mIsHeld = 0;
        }
        break;
    }
}

/* Meryl turns her gun on herself. With the flag 0x800 the player looks out of Snake's eyes. */
void MantisSceneMeryl2(Mantis* self, s32 time) {
    Matrix saved;
    Vec4 a;
    Vec4 b;
    Vec4 way;

    if (time == 0) {
        HANDS_EMPTY()
        gGameStatus |= kStatusScene;
        fn_7F047B98(self);
        fn_7F047B50(self, 0);
        MantisSetMotion(self, 1, 4);
        self->mControl.mStep = lbl_7F493220;
        fn_7F045F68(0);
        fn_7F045FCC(self, 0);
        fn_7F02D178(0);
        HudFlagsSet(0xB);
        fn_7F047938();
        VecSubtract(&gSnakeControl->mPosition, &gAllyPosition, &way);
        way.y = 0.0f;
        if (VecLength(&way) < 750.0f) {
            self->mIsHeld = 1;
        }
        fn_7F047974(self);
        fn_7F0479F4(self);
    }
    if (time < 64) {
        return;
    }
    if (time == 64) {
        fn_7F047528(0, 2);
        fn_7F045A74(self, 0x20);
    }
    if (SpeechWasSaid(self->mVoices[0])) {
        fn_7F045BE4(self);
    }
    switch (self->mStep) {
    case 0:
        if (self->mCount == 0) {
            MantisSetMotion(self, 0, 4);
            SpeechAddVoice(self->mVoices[0]);
            SpeechAddText(self->mTexts[0]);
            self->mCount = 1;
        } else if (SpeechPlays()) {
            fn_7F045BE0(self);
            fn_7F04746C(self, 5);
            self->mStep = 1;
            self->mCount = 0;
            COPY_PLACE4(self->mFrom, self->mBody.mObject, kChest);
            COPY_PLACE4(self->mTo, SnakeActorPtr->mObject, kHead);
        }
        break;
    case 1:
        if (!fn_7F045A84(self, 0x800)) {
            fn_7F047588(self, &self->mFrom, &self->mTo, 3000.0f, &self->mControl.mTurn.y, &gSnakeControl->mTurn.y);
        } else {
            FirstPersonFlag[0] = 1;
            fn_7F047A70(self, &lbl_7F493220, &self->mControl.mPosition, 3000.0f);
            self->mCamera->mTarget.y = 1500.0f;
            self->mCamera->mEye = SnakeActorPtr->mObject->mParts[kHead].mMatrix.mRow[3];
            self->mCamera->mIsOn = 1;
        }
        if (++self->mCount == 194) {
            MantisSetMotion(self, 17, 4);
        }
        if (self->mCount > 194) {
            fn_7F04615C(self);
        }
        if (self->mCount == 245) {
            self->mStep = 2;
            self->mCount2 = 0;
        }
        if (self->mCount == 3) {
            SnakeActorPtr->mObject->mFlags |= kNotSeen;
        }
        break;
    case 2:
        if (!fn_7F045A84(self, 0x800)) {
            a = gAllyPosition;
            COPY_PLACE4(b, SnakeActorPtr->mObject, kHead);
            if (self->mCount2 == 0) {
                fn_7F047588(self, &a, &b, 2000.0f, NULL, NULL);
                self->mCount2 = 1;
            }
        } else {
            FirstPersonFlag[0] = 1;
            fn_7F047A70(self, &lbl_7F493220, &gAllyPosition, 1000.0f);
            self->mCamera->mTarget.y = 900.0f;
            self->mCamera->mEye = SnakeActorPtr->mObject->mParts[kHead].mMatrix.mRow[3];
        }
        SnakeActorPtr->mObject->mFlags |= kNotSeen;
        if (fn_7F045A84(self, 0x4000) || fn_7F045A84(self, 0x8000)) {
            self->mBody.mObject->mFlags |= kNotSeen;
        }
        if (++self->mCount == 294) {
            *gAllyState |= 0x200;
        }
        if (self->mCount == 354) {
            self->mFrom = gAllyPosition;
            VecSubtract(&gSnakeControl->mPosition, &gAllyPosition, &way);
            way.y = 0.0f;
            if (VecLength(&way) < 750.0f) {
                self->mIsHeld = 1;
            }
            self->mStep = 3;
            self->mCount2 = 0;
        }
        break;
    case 3:
    case 4:
        if (!fn_7F045A84(self, 0x800)) {
            Vec4 beside = {-900.0f, 600.0f, -2000.0f, 0.0f};

            self->mCount2++;
            self->mFrom.x = gAllyBody->mObject->mParts[kHead].mMatrix.mRow[3].x;
            self->mFrom.y = gAllyBody->mObject->mParts[kHead].mMatrix.mRow[3].y;
            self->mFrom.z = gAllyBody->mObject->mParts[kHead].mMatrix.mRow[3].z;
            self->mFrom.w = gAllyBody->mObject->mParts[kHead].mMatrix.mRow[3].w;
            COPY_PLACE(b, self->mBody.mObject, kHead);
            TransformGet(&saved);
            TransformMake(&self->mFrom, &gAllyControl->mRotation);
            TransformDirections(&beside, &beside, 1);
            PSVEC4Add(&gAllyPosition, &beside, &b);
            TransformSet(&saved);
            if (!(*gAllyState & 0x20)) {
                if (fn_7F10B744(self->mControl.mMap, &b, &self->mFrom, 0x4C, 0, 0) || fn_7F045A84(self, 0x10000)) {
                    fn_7F047588(self, &self->mFrom, &self->mBody.mObject->mParts[kHead].mMatrix.mRow[3], 2000.0f, NULL, NULL);
                    fn_7F045B10(self, 0x10000);
                } else {
                    fn_7F047588(self, &self->mFrom, &b, 2000.0f, NULL, NULL);
                }
            }
        } else {
            FirstPersonFlag[0] = 1;
            fn_7F047A70(self, &lbl_7F493220, &gAllyPosition, 750.0f);
            self->mCamera->mTarget.y = 1500.0f;
            self->mCamera->mAngles.y = VecYaw(&gAllyPosition);
        }
        if (self->mIsHeld == 1) {
            Vec4 toMeryl;
            Vec4 snake;
            Vec4 meryl;

            snake = gSnakePosition;
            snake.y = 0.0f;
            meryl = gAllyPosition;
            meryl.y = 0.0f;
            VecSubtract(&meryl, &snake, &toMeryl);
            gSnakeControl->mTurn.y = VecYaw(&toMeryl);
            SnakeActorPtr->mObject->mFlags |= kNotSeen;
        } else if (self->mCount2 == 2) {
            SnakeActorPtr->mObject->mFlags &= ~kNotSeen;
        }
        if (self->mCount2 == 2) {
            self->mBody.mObject->mFlags |= kNotSeen;
        }
        if (self->mStep == 3) {
            if (!(*gAllyState & 0x200)) {
                SpeechAddVoice(self->mVoices[1]);
                SpeechAddText(self->mTexts[1]);
                self->mStep = 4;
                self->mCount = 0;
            }
        } else if (++self->mCount == 569) {
            self->mStep = 5;
            self->mCount = 0;
            self->mCount2 = 0;
        }
        break;
    case 5:
        if (!fn_7F045A84(self, 0x800)) {
            Vec4 beside = {900.0f, 600.0f, -2000.0f, 0.0f};

            self->mCount++;
            COPY_PLACE4(a, SnakeActorPtr->mObject, kHead);
            COPY_PLACE4(b, gAllyBody->mObject, kHead);
            TransformGet(&saved);
            TransformMake(&a, &gSnakeControl->mRotation);
            TransformDirections(&beside, &beside, 1);
            PSVEC4Add(&a, &beside, &b);
            TransformSet(&saved);
            if (fn_7F10B744(self->mControl.mMap, &b, &a, 0x4C, 0, 0)) {
                if (self->mCount == 2) {
                    SnakeActorPtr->mObject->mFlags |= kNotSeen;
                }
                if (self->mCount2 == 0) {
                    fn_7F047588(self, &gAllyBody->mObject->mParts[kHead].mMatrix.mRow[3], &a, 2000.0f, NULL, NULL);
                    self->mCount2 = 1;
                }
            } else {
                if (self->mIsHeld == 1) {
                    SnakeActorPtr->mObject->mFlags |= kNotSeen;
                } else {
                    SnakeActorPtr->mObject->mFlags &= ~kNotSeen;
                }
                if (self->mCount2 == 0) {
                    fn_7F047588(self, &a, &b, 2000.0f, NULL, NULL);
                    self->mCount2 = 1;
                }
            }
            if (fn_7F045A84(self, 0x4000)) {
                self->mBody.mObject->mFlags |= kNotSeen;
            } else if (self->mCount == 2) {
                self->mBody.mObject->mFlags &= ~kNotSeen;
            }
        } else {
            FirstPersonFlag[0] = 1;
            fn_7F047A70(self, &lbl_7F493220, &gSnakePosition, 750.0f);
            self->mCamera->mTarget.y = 1500.0f;
            COPY_PLACE4(b, gAllyBody->mObject, kHead);
            self->mCamera->mEye = b;
            self->mCamera->mAngles.y = VecYaw(&gSnakePosition);
        }
        if (SpeechWasSaid(self->mVoices[1])) {
            fn_7F047B98(self);
            fn_7F045B10(self, 0x20);
            fn_7F045BA8(self, 6);
            ScriptCall(self->mScripts[4], NULL);
            *gAllyState |= 0x400;
            gGameStatus &= ~kStatusScene;
            fn_7F02D178(1);
            HudFlagsClear(0xB);
            self->mBody.mObject->mFlags &= ~kNotSeen;
            fn_7F045A98(self, kMantisInScene);
            FirstPersonFlag[0] = 0;
            self->mCamera->mIsOn = 0;
            self->mIsHeld = 0;
        }
        break;
    }
}

/* Meryl is out of it; he speaks once more before the last of the fight. */
void MantisSceneAlone(Mantis* self, s32 time) {
    if (time == 0) {
        HANDS_EMPTY()
        gGameStatus |= kStatusScene;
        fn_7F047B98(self);
        fn_7F047B50(self, 0);
        MantisSetMotion(self, 1, 4);
        fn_7F045A74(self, 0x20);
        fn_7F02D178(0);
        HudFlagsSet(0xB);
        self->mControl.mStep = lbl_7F493220;
        self->mBody.mObject->mFlags &= ~kNotSeen;
        SnakeActorPtr->mObject->mFlags |= kNotSeen;
        fn_7F045F68(0);
        fn_7F045FCC(self, 0);
        SpeechAddVoice(self->mVoices[2]);
        SpeechAddText(self->mTexts[2]);
        fn_7F047938();
        self->mCamera->mIsOn = 1;
    }
    SnakeActorPtr->mObject->mFlags |= kNotSeen;
    fn_7F047588(self, &self->mControl.mPosition, &SnakeActorPtr->mObject->mParts[kHead].mMatrix.mRow[3], 3200.0f, NULL, NULL);
    if (SpeechWasSaid(self->mVoices[2])) {
        gGameStatus &= ~kStatusScene;
        SnakeActorPtr->mObject->mFlags &= ~kNotSeen;
        fn_7F047B98(self);
        fn_7F02D178(1);
        HudFlagsClear(0xB);
        fn_7F045B10(self, 0x20);
        fn_7F045A98(self, kMantisInScene);
        fn_7F045BA8(self, 8);
        self->mCamera->mIsOn = 0;
        FirstPersonFlag[0] = 0;
    }
}

/* The phases. The even ones are the fight, with Meryl or against him alone, the odd ones the scenes between them. */

static void MantisPhase0(Mantis* self, s32 time) {
    if (time == 0) {
        fn_7F045AC0(self, MantisBegin);
        fn_7F047894(self, 1);
    }
    fn_7F0461A4(self, time);
    if (*gAllyState & 0x1000 && !(*gAllyState & 8) && gPlayStopWait == 0) {
        fn_7F045AB0(self, kMantisInScene);
        fn_7F045BA8(self, 1);
        fn_7F045AC0(self, MantisSceneLeave);
    }
}

static void MantisPhase1(Mantis* self, s32 time) {
    fn_7F0461A4(self, time);
    if (self->mAct != MantisSceneLeave && time >= 1) {
        fn_7F045AC0(self, MantisSceneLeave);
    }
}

static void MantisPhase2(Mantis* self, s32 time) {
    s32 i;

    if (time == 0) {
        fn_7F045AC0(self, MantisBlackout);
    }
    GameStatusClear(0x78000000);
    fn_7F045A98(self, kMantisInScene);
    fn_7F0461A4(self, time);
    if (self->mTarget.mDamage->mLife <= 43 || self->mTarget.mDamage->x16_ <= 43) {
        for (i = 0; i < kPads; i++) {
            gPads[i].mFlags |= kPadsOff;
        }
        if (!fn_7F045A60(self, kMantisReacts)) {
            fn_7F045BA8(self, 3);
            fn_7F04779C();
            fn_7F045AB0(self, kMantisInScene);
            fn_7F045AC0(self, MantisSceneTalk);
            self->mIsNear = 0;
        }
    }
}

static void MantisPhase3(Mantis* self, s32 time) {
    if (self->mAct == MantisGo) {
        self->mCamera->mTarget = self->mControl.mPosition;
        self->mCamera->mAngles.x = 0x352;
        self->mCamera->mAngles.y = 0x800;
        self->mCamera->mAngles.z = 0;
        CameraPlaceEye(self->mCamera, &self->mCamera->mTarget, &self->mCamera->mAngles, &self->mCamera->mDistance);
        VecClamp(&self->mCamera->mEye, &self->mCamera->mEyeMin, &self->mCamera->mEyeMax);
    }
}

static void MantisPhase4(Mantis* self, s32 time) {
    s32 i;

    if (time == 0) {
        fn_7F04746C(self, 4);
        fn_7F045AC0(self, MantisBegin);
        fn_7F047894(self, 1);
        for (i = 0; i < kPads; i++) {
            gPads[i].mFlags &= ~kPadsOff;
        }
        if (self->mTarget.mDamage->mLife < 34) {
            self->mTarget.mDamage->mLife = 35;
        }
        if (self->mTarget.mDamage->x16_ < 34) {
            self->mTarget.mDamage->x16_ = 35;
        }
    }
    GameStatusClear(0x78000000);
    fn_7F045A98(self, kMantisInScene);
    fn_7F0461A4(self, time);
    if (*gAllyState & 0x8000) {
        for (i = 0; i < kPads; i++) {
            gPads[i].mFlags |= kPadsOff;
        }
    }
    if ((*gAllyState & 0x1000 || self->mTarget.mDamage->mLife <= 34 || self->mTarget.mDamage->x16_ <= 34)
        && !(*gAllyState & 0x4000)) {
        for (i = 0; i < kPads; i++) {
            gPads[i].mFlags |= kPadsOff;
        }
        if (!fn_7F045A60(self, kMantisReacts)) {
            if (!(*gAllyState & 0x800)) {
                lbl_805577BC = (*gAllyState & 0x1000) == 0;
                fn_7F04746C(self, 8);
            }
            if (self->mTarget.mDamage->mLife < 34) {
                self->mTarget.mDamage->mLife = 34;
            }
            if (self->mTarget.mDamage->x16_ < 34) {
                self->mTarget.mDamage->x16_ = 34;
            }
            fn_7F045AB0(self, kMantisInScene);
            fn_7F045BA8(self, 5);
            fn_7F045AC0(self, MantisSceneMeryl2);
            self->mIsNear = 0;
        }
    }
}

static void MantisPhase5(Mantis* self, s32 time) {
    fn_7F0461A4(self, time);
}

static void MantisPhase6(Mantis* self, s32 time) {
    s32 i;

    if (time == 0) {
        fn_7F045AC0(self, MantisBegin);
        fn_7F047894(self, 2);
        SnakeActorPtr->mObject->mFlags &= ~kNotSeen;
        for (i = 0; i < kPads; i++) {
            gPads[i].mFlags &= ~kPadsOff;
        }
        GameStatusClear(0x78000000);
        fn_7F045A98(self, kMantisInScene);
    }
    fn_7F0461A4(self, time);
    if (*gAllyState & 0x800 || self->mTarget.mDamage->mLife <= 24 || self->mTarget.mDamage->x16_ <= 24) {
        for (i = 0; i < kPads; i++) {
            gPads[i].mFlags |= kPadsOff;
        }
        if (!fn_7F045A60(self, kMantisReacts)) {
            if (!(*gAllyState & 0x800)) {
                lbl_805577BC = 1;
                fn_7F04746C(self, 8);
            } else {
                lbl_805577BC = 0;
            }
            if (self->mTarget.mDamage->mLife < 24) {
                self->mTarget.mDamage->mLife = 24;
            }
            if (self->mTarget.mDamage->x16_ < 24) {
                self->mTarget.mDamage->x16_ = 24;
            }
            fn_7F045AB0(self, kMantisInScene);
            fn_7F045BA8(self, 7);
            fn_7F045AC0(self, MantisSceneAlone);
            self->mIsNear = 0;
        }
    }
}

static void MantisPhase7(Mantis* self, s32 time) {
    fn_7F0461A4(self, time);
}

static void MantisPhase8(Mantis* self, s32 time) {
    s32 i;

    if (time == 0) {
        fn_7F045AC0(self, MantisVanish);
        fn_7F047B98(self);
        self->mActNumber = 1;
        fn_7F047894(self, 3);
        for (i = 0; i < kPads; i++) {
            gPads[i].mFlags &= ~kPadsOff;
        }
    }
    GameStatusClear(0x78000000);
    fn_7F045A98(self, kMantisInScene);
    fn_7F0461A4(self, time);
    if (time < 32) {
        self->mCamera->mTarget = self->mControl.mPosition;
        self->mCamera->mDistance = 3200;
    }
    if ((self->mTarget.mDamage->mLife <= 13 || self->mTarget.mDamage->x16_ <= 13) && !fn_7F045A60(self, kMantisReacts)) {
        fn_7F045BA8(self, 9);
        self->mIsNear = 0;
        fn_7F046FA8(self);
        if (!fn_7F045A60(self, 1)) {
            self->mBody.mObject->mFlags &= ~kNotSeen;
            fn_7F045AA8(self, 1);
        }
        fn_7F0467CC(self, -500.0f, -300.0f, 80.0f);
        fn_7F047B98(self);
        fn_7F045AC0(self, MantisGo);
        self->mActNumber = 10;
        fn_7F047894(self, 4);
    }
}

static void MantisPhase9(Mantis* self, s32 time) {
    fn_7F0461A4(self, time);
}

static void MantisPhase10(Mantis* self, s32 time) {
    if (time == 0) {
        fn_7F045AA8(self, 1);
        GameStatusClear(0x78000000);
        fn_7F045A98(self, kMantisInScene);
        fn_7F045AC0(self, MantisSceneOver);
        fn_7F045FCC(self, 0);
        fn_7F045F68(0);
    }
}

static s32 MantisSways(Mantis* self);

void MantisThink(Mantis* self) {
    s32 time, i;
    MantisAct act;

    fn_7F045EC4(self);
    fn_7F047524(self);
    time = self->mPhaseTime;
    if (time < 320000) {
        self->mPhaseTime = time + 1;
    }
    switch (self->mPhase) {
    case 0:
        MantisPhase0(self, time);
        break;
    case 1:
        MantisPhase1(self, time);
        break;
    case 2:
        MantisPhase2(self, time);
        break;
    case 3:
        MantisPhase3(self, time);
        break;
    case 4:
        MantisPhase4(self, time);
        break;
    case 5:
        MantisPhase5(self, time);
        break;
    case 6:
        MantisPhase6(self, time);
        break;
    case 7:
        MantisPhase7(self, time);
        break;
    case 8:
        MantisPhase8(self, time);
        break;
    case 9:
        MantisPhase9(self, time);
        break;
    case 10:
last:
        MantisPhase10(self, time);
        break;
    }
    if ((gPlayStopWait != 0 || gState->mLife == 0 || *gAllyState & 8) && self->mPhase != 10) {
        self->mPhase = 10;
        time = 0;
        self->mPhaseTime = 1;
        self->x10f0_ = 0;
        if (self->x10f8_ != NULL) {
            ActorEnd(self->x10f8_);
            self->x10f8_ = NULL;
        }
        if (self->x10fc_ != NULL) {
            self->x10fc_ = NULL;
        }
        if (fn_7F045A60(self, 1)) {
            ObjectShowInView(SnakeActorPtr->mObject, 0);
            for (i = 0; i < kPads; i++) {
                gPads[i].mFlags |= kPadsOff;
            }
            SnakeStatusClear(3, 0);
        }
        goto last;
    }
    MantisSways(self);
    fn_7F047778(self);
    fn_7F047070(self);
    if (fn_7F045A60(self, kMantisReacts)) {
        act = self->mReaction;
        time = self->mReactionTime;
        if (time < 32000) {
            self->mReactionTime = time + 1;
        }
    } else {
        act = self->mAct;
        time = self->mTime;
        if (time < 32000) {
            self->mTime = time + 1;
        }
    }
    act(self, time);
    if (act != MantisDie) {
        fn_7F0477EC(self);
    }
    fn_7F0472A0(self);
}

static s32 MantisIsFree(Mantis* self) {
    return self->mPhase != 4 && self->mPhase != 5;
}

/* 1: it is time for him to begin with it again. */
static s32 MantisSwayBegins(Mantis* self) {
    s32 begins = 0;

    if (self->mSwayTime == 0 && !MantisIsFree(self)) {
        self->mSwayWait = self->mSwayWait > 0 ? self->mSwayWait - 1 : self->mSwayWait;
        begins = self->mSwayWait == 0;
    }
    return begins;
}

/* mSway, which the stage's script asks for: to one end, back and to the middle, with pauses. */
static s32 MantisSways(Mantis* self) {
    s32 isFree;

    if (MantisSwayBegins(self)) {
        self->mSwayTime = 1;
        self->mSwayStep = 3;
        self->mSwayWait = 0;
        if (Random() & 1) {
            self->mSway = 0;
            self->mSwayTo = (Random() & 0x1F) + 110;
            self->mSwaySide = 1;
        } else {
            self->mSway = 0xFFF;
            self->mSwayTo = 0xFFF - ((Random() & 0x1F) + 110);
            self->mSwaySide = -1;
        }
    } else if (self->mSwayTime != 0) {
        isFree = MantisIsFree(self);
        if (isFree == 2 && self->mSwayStep != 1) {
            self->mSwayStep = 1;
            self->mSwayTo = self->mSwaySide == 1 ? 0 : 0x1000;
            self->mSwayTime = 1;
            self->mSwayWait = 10;
        }
        if (isFree == 1) {
            self->mSwayTime = 0;
            self->mSway = 0;
            self->mSwayStep = 0;
            self->mSwayWait = 10;
        } else if (self->mSwayStep == 3 || self->mSwayStep == 1) {
            if (self->mSway == self->mSwayTo) {
                self->mSwayStep--;
                self->mSwayTime = -1;
            } else {
                self->mSway = EaseBy32(self->mSway, self->mSwayTo);
            }
        } else if (self->mSwayStep == 2) {
            if (self->mSwayTime != -1 && --self->mSwayTime <= 0) {
                self->mSwayStep = 1;
                self->mSwayTo = self->mSwaySide == 1 ? 0 : 0x1000;
                self->mSwayTime = 1;
            }
        } else {
            self->mSwayTime = 0;
            self->mSwayWait = 10;
        }
    }
    return 1;
}
