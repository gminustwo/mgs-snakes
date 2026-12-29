#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/NameHash.h"
#include "Engine/Pad.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/BoxWatch.h"
#include "Game/Bullet.h"
#include "Game/Camera.h"
#include "Game/ChannelTextures.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Items.h"
#include "Game/LooseThing.h"
#include "Game/Map.h"
#include "Game/MapBoxes.h"
#include "Game/MapDoor.h"
#include "Game/Nikita.h"
#include "Game/PadVibration.h"
#include "Game/Situation.h"
#include "Game/SmokeRings.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Game/WeaponUse.h"
#include "Sdk/MTX.h"
#include "Sound/Voice.h"

enum {                              /* Nikita.mFlags */
    kSeenFromIt = 1,                /* the player looks through its camera */
    kCameraNears = 2,               /* on the way there: the model goes when the eye is close */
    kCameraLeaves = 4,              /* and back */
    kExplodes = 8,
    kNotSteered = 0x10,
    kFuelIsLow = 0x40,              /* it staggers, then explodes */
    kIsOutside = 0x80               /* of the place where it may fly: the same */
};

enum { kStateFlies = 0, kStateExploded = 1 };

enum { kWeaponNikita = 6 };

typedef struct Nikita {
    ActorListEnd mActor;            /* 0x000  as much as an actor without an owner needs */
    Control mControl;               /* 0x020 */
    BoxWatch mWatch;                /* 0x100 */
    u8 x1a8_[8];
    Body mBody;                     /* 0x1B0 */
    Lighting mLighting;             /* 0x1DC */
    u8 x25c_[0x40];
    Vec4 mVelocity;                 /* 0x29C  seen from itself: it flies along -y */
    Vec4 mFollowed;                 /* 0x2AC  what the camera followed before */
    u8 x2bc_[4];
    Target mAttack;                 /* 0x2C0 */
    Target mAttack2;                /* 0x380 */
    LooseThing mThing;              /* 0x440 */
    Vec4* mOwnerPlace;              /* 0x454  Snake's */
    Pad* mPad;                      /* 0x458 */
    s32 mView;                      /* 0x45C */
    u8 x460_[4];
    s32 mState;                     /* 0x464  kStateFlies ... */
    s32 mFlags;                     /* 0x468 */
    s32 mStraight;                  /* 0x46C  frames since it was steered last, up to 48: then it is fast */
    s32 mTime;                      /* 0x470  frames left */
    s32 mLastTime;                  /* 0x474  the same once its fuel is low */
    s32 mStickX, mStickY;           /* 0x478  a frame ago */
    s32 mStaggers;                  /* 0x480  1: that sound was made */
    s32 mFlightHeard;               /* 0x484 */
    u32 mStaggerVoice;              /* 0x488 */
    u32 mFlightVoice;               /* 0x48C */
    Camera* mCamera;                /* 0x490 */
    Prim* mPrim;                    /* 0x494  the light of its flame */
    u8 x498_[0x18];
} Nikita;
CHECK_OFFSETOF(Nikita, mBody, 0x1B0);
CHECK_OFFSETOF(Nikita, mVelocity, 0x29C);
CHECK_OFFSETOF(Nikita, mAttack, 0x2C0);
CHECK_OFFSETOF(Nikita, mState, 0x464);
CHECK_OFFSETOF(Nikita, mPrim, 0x494);
CHECK_SIZEOF(Nikita, 0x4B0);

#define DOTS 32

static Nikita* sNikita;                         /* 8057F968 */
static Vec4 sDots[DOTS];                        /* 8057F970 */

void fn_7F28F58C(f32* f, s16* y);                                       /* turns both round if the options say so */

static void NikitaStagger(Nikita* self);

static void NikitaHits(Target* attack, Target* target, void* data) {
    Nikita* self = data;

    if (TargetsAreApart(attack, target, 0xF, 0x84, 0x84)) {
        TargetForgetKind(attack, target);
    } else {
        self->mFlags |= kExplodes;
        self->mBody.mObject->mFlags |= kObjectNotIn;
        self->mBody.mObject->mFlags |= kObjectNotIn << 1;
    }
}

static void NikitaHits2(Target* attack, Target* target, void* data) {
    Nikita* self = data;

    if (TargetsAreApart(attack, target, 0xF, 0x84, 0x84)) {
        TargetForgetKind(attack, target);
    } else {
        self->mFlags |= kExplodes;
    }
}

/* The camera's pitch: hardly any while it slides along the edge of a slope. */
static s32 NikitaPitch(Nikita* self, s32 pitch) {
    f32 height = 250.0f + self->mControl.mPosition.y;
    s32 way = AngleWay(0, pitch);
    s32 touches = self->mControl.mOnGround;
    f32 top, bottom;

    if (touches & 1) {
        ControlWall* floor = self->mControl.mFloor;

        if (floor->mFlags & 2) {
            return 0;
        }
        bottom = floor->y0;
        top = bottom;
        if (top < floor->y1) {
            top = floor->y1;
        }
        if (top < floor->y2) {
            top = floor->y2;
        }
        if (top < floor->y3) {
            top = floor->y3;
        }
        if (bottom > floor->y1) {
            bottom = floor->y1;
        }
        if (bottom > floor->y2) {
            bottom = floor->y2;
        }
        if (bottom > floor->y3) {
            bottom = floor->y3;
        }
        if (top - height < 0.3f * (top - bottom) || height - bottom < 0.3f * (top - bottom)) {
            return way / 20;
        }
        return way;
    } else if (touches & 2) {
        ControlWall* ceiling = self->mControl.mCeiling;

        if (ceiling->mFlags & 2) {
            return 0;
        }
        bottom = ceiling->y0;
        top = bottom;
        if (top < ceiling->y1) {
            top = ceiling->y1;
        }
        if (top < ceiling->y2) {
            top = ceiling->y2;
        }
        if (top < ceiling->y3) {
            top = ceiling->y3;
        }
        if (bottom > ceiling->y1) {
            bottom = ceiling->y1;
        }
        if (bottom > ceiling->y2) {
            bottom = ceiling->y2;
        }
        if (bottom > ceiling->y3) {
            bottom = ceiling->y3;
        }
        if (top - height < 0.3f * (top - bottom) || height - bottom < 0.3f * (top - bottom)) {
            return way / 20;
        }
        return way;
    }
    return 0;
}

static void StickEase(s16* value) {
    if (*value < 1 && *value > -1) {
        *value = 0;
        return;
    }
    if (*value < 0) {
        *value += 1;
    } else {
        *value -= 1;
    }
}

enum { kLookAside = 0x34B };

/* The right stick looks around. */
static void NikitaLook(Nikita* self) {
    f32 roll = 0.0f;
    s16 x, y;

    if (self->mFlags & (kFuelIsLow | kIsOutside)) {
        y = x = 0;
    } else {
        x = gPads[0].mRightX - 0x80;
        StickEase(&x);
        y = gPads[0].mRightY - 0x80;
        StickEase(&y);
        fn_7F28F58C(&roll, &y);
    }
    self->mCamera->mAngles.x = self->mControl.mRotation.x + 0x400 + y * 6;
    self->mCamera->mAngles.y = self->mControl.mRotation.y - x * 6;
    if (self->mCamera->mAngles.y > self->mControl.mRotation.y + kLookAside) {
        self->mCamera->mAngles.y = self->mControl.mRotation.y + kLookAside;
    }
    if (self->mCamera->mAngles.y < self->mControl.mRotation.y - kLookAside) {
        self->mCamera->mAngles.y = self->mControl.mRotation.y - kLookAside;
    }
    if (x == 0) {
        if (self->mStickX != x) {
            self->mCamera->mAngles.y += (self->mControl.mRotation.y - self->mCamera->mAngles.y) / 20;
        } else {
            self->mCamera->mAngles.y = self->mControl.mRotation.y;
        }
    }
    if (y == 0) {
        if (self->mStickY != y) {
            self->mCamera->mAngles.x += (self->mControl.mRotation.x + 0x400 - self->mCamera->mAngles.x) / 20;
        } else {
            self->mControl.mRotation.x = self->mCamera->mAngles.x - 0x400;
        }
    }
    self->mStickX = x;
    self->mStickY = y;
}

/* Its model isn't seen from inside. */
static void NikitaShow(Nikita* self) {
    if (self->mFlags & (kCameraNears | kCameraLeaves)) {
        if (self->mFlags & kCameraNears) {
            if (VecDistance(&ViewGet(self->mView)->mEye, &self->mCamera->mEye) < 450.0f) {
                self->mFlags &= ~kCameraNears;
                self->mBody.mObject->mFlags |= kObjectNotIn << self->mView;
            }
        } else {
            Vec4* eye = &self->mCamera->mEye;
            Camera* now = ViewCamera(self->mView);

            if (VecDistance(eye, &now->mEye) > 450.0f) {
                self->mFlags &= ~kCameraLeaves;
                self->mBody.mObject->mFlags &= ~(kObjectNotIn << self->mView);
            }
        }
    }
}

static void NikitaTurn(Nikita* self) {
    s32 most = lbl_7F4860C0[0] * 2;
    f32 way;

    if (!(self->mFlags & (kFuelIsLow | kIsOutside))) {
        if (self->mPad->mSticks & 4) {
            way = -(self->mPad->mLeftX - 128.0f);
            way += way > 0.0f ? -1.0f : 1.0f;
        } else if (self->mPad->mButtons & kPadLeft) {
            way = 127.0f;
        } else {
            way = -127.0f;
        }
        self->mControl.mTurn.y += (s32)(most * way / 126.0f);
    }
}

static inline void NikitaViewOff(Nikita* self) {
    self->mFlags &= ~kSeenFromIt;
    self->mFlags |= kCameraLeaves;
    if (self->mCamera->mIsOn) {
        self->mCamera->mIsOn = 0;
        ViewChange(self->mView);
    }
}

static void NikitaSteer(Nikita* self) {
    NikitaShow(self);
    if (self->mFlightHeard == 0 && !fn_80051BB0(self->mFlightVoice, 0, 0)) {
        self->mFlightVoice = SoundStartAt(0x88F, &self->mControl.mPosition, 1, 0x2E, 0);
        self->mFlightHeard = 1;
    }
    if (self->mStraight < 48) {
        if (++self->mStraight == 48) {
            self->mVelocity.y = -76.0f;
            SnakeSound(0xAE, &self->mControl.mPosition, 1);
        }
    }
    if (self->mFlags & kNotSteered) {
        SituationFlagsSet(2);
        NikitaViewOff(self);
    } else if (self->mPad->mButtons & (kPadLeft | kPadRight)) {
        NikitaTurn(self);
        self->mStraight = 0;
        self->mVelocity.y = -24.0f;
    }
}

static void NikitaShutDoor(void) {
    MapDoorsRelease();
    MapDoorSetIfAny(gNikitaDoor, 0);
    MapDoorSetMaps(gNikitaDoor, 0, 0);
}

static void NikitaSilence(Nikita* self) {
    if (self->mStaggerVoice != 0 && fn_80051BB0(self->mStaggerVoice, 0, 0)) {
        fn_80050B54(self->mStaggerVoice, 3);
        self->mStaggerVoice = 0;
    }
    if (self->mFlightVoice != 0 && fn_80051BB0(self->mFlightVoice, 0, 0)) {
        fn_80050B54(self->mFlightVoice, 3);
        self->mFlightVoice = 0;
    }
}

static Vec4 sFlame = {0.0f, 280.0f, 0.0f, 0.0f};

#define LOSE(self)                                  \
    (self)->mFlags |= kNotSteered;                  \
    (self)->mControl.mFlags |= 0x10

static void NikitaUpdate(Nikita* self) {
    Matrix matrix;
    Matrix pose;
    Vec4 flat;
    Vec4 before;
    Vec4 from;
    Vec4 to;
    Vec4 back = {0.0f, 330.0f, 140.0f, 0.0f};
    Vec4 push;
    Vec4 way;
    Vec4 middle;
    Vec4 behind;
    Vec4 smokeWay;
    Vec4 eye;
    Vec4 toWall;
    Vec4 light;
    Angles angles;
    f32 heights[2];
    PrimSprite* sprite;
    s32 isHit;
    Prim* prim;
    s32 buffer;
    Vec4* place;
    s32 found;
    s32 i;

    MapDoorSetMaps(gNikitaDoor, lbl_80580AA8, self->mControl.mMapBit);
    if (fn_80051BB0(self->mFlightVoice, 0, 0)) {
        fn_7F176740(self->mFlightVoice, 1, &self->mControl.mPosition, 3, 100);
    }
    if (GameStatus(0x78000000) || (self->mThing.mFlags & 3)) {
        ActorEnd(self);
        gNikitaState[self->mView] = kNikitaNone;
        return;
    }
    if ((self->mThing.mFlags & 4) && lbl_80580968 != NULL) {
        lbl_80580968(&self->mBody.mObject->mMatrix, 0, &self->mControl.mStep, 0x715F29, 1, 300.0f, 100.0f);
        ActorEnd(self);
        gNikitaState[self->mView] = kNikitaNone;
        return;
    }
    MapSetCurrent(gAllMaps);
    switch (self->mState) {
    case kStateFlies: {
        f32 height;

        if (fn_7F2BBBE0() || gNikitaState[self->mView] == kNikitaIsStopped || PlayHasStopped()) {
            LOSE(self);
            NikitaShutDoor();
        }
        if (GameStatus(0x10) || (self->mThing.mFlags & 0x20)) {
            LOSE(self);
            gNikitaState[self->mView] = kNikitaIsLost;
            NikitaShutDoor();
        }
        if (self->mTime <= 61) {
            self->mFlags |= kFuelIsLow;
            self->mControl.mFlags |= 0x10;
        } else if (self->mControl.mPosition.x < gNikitaMin.x || self->mControl.mPosition.x > gNikitaMax.x
                   || self->mControl.mPosition.y < gNikitaMin.y || self->mControl.mPosition.y > gNikitaMax.y
                   || self->mControl.mPosition.z < gNikitaMin.z || self->mControl.mPosition.z > gNikitaMax.z
                   || MapBoxHolds(self->mControl.mMap, &self->mControl.mPosition, 0x5AF774)) {
            self->mFlags |= kNotSteered | kIsOutside;
            self->mControl.mFlags |= 0x10;
            gNikitaState[self->mView] = kNikitaIsLost;
            NikitaShutDoor();
        }
        if ((self->mFlags & kExplodes) || (self->mThing.mFlags & 0x10) || lbl_8057F96C) {
            if (self->mThing.mFlags & 0x10) {
                fn_7F23B434(&self->mControl.mPosition, 3, 10, 20, 0, 0, 6);
                NikitaSilence(self);
            } else {
                s32 size, reach;

                if (gState->x15b0_ == 14) {
                    size = 3400;
                    reach = 2000;
                } else {
                    size = 1000;
                    reach = 2000;
                }
                fn_7F23B434(&self->mControl.mPosition, 3, size, reach, 40, 10, 6);
                NikitaSilence(self);
            }
            self->mState = kStateExploded;
            self->mTime = 60;
            self->mControl.mStep = lbl_7F493220;
            self->mControl.mFlags |= 1;
            self->mBody.mObject->mFlags |= kObjectNotIn << self->mView;
            gNikitaState[self->mView] = kNikitaExploded;
            break;
        }
        before = self->mControl.mPosition;
        height = self->mControl.mPosition.y;
        TransformSet(&self->mBody.mObject->mMatrix);
        TransformDirections(&self->mVelocity, &self->mControl.mStep, 1);
        fn_7F023170(&self->mControl);
        if ((self->mControl.mGroundKinds[0] & 0x8000) && (self->mControl.mOnGround & 1)) {
            push = lbl_7F493220;
            push.y = 300.0f;
            TransformDirections(&push, &push, 1);
            PSVEC4Add(&self->mControl.mStep, &push, &self->mControl.mStep);
            height += push.y;
        }
        flat = self->mControl.mStep;
        flat.y = 0.0f;
        if (self->mTime < gNikitaTime - 90) {
            self->mAttack.mSide = 3;
        }
        TransformGet2(&matrix);
        TargetSetMatrix(&self->mAttack, &matrix, gCurrentMap);
        TargetAdd(&self->mAttack);
        TargetSetMatrix(&self->mAttack2, &matrix, gCurrentMap);
        PSVEC4Subtract(&self->mControl.mPosition, &before, &way);
        VecToAngles(&way, &angles);
        TransformMake(&self->mControl.mPosition, &angles);
        self->mCamera->mEye = self->mControl.mPosition;
        angles.x = NikitaPitch(self, angles.x);
        self->mCamera->mAngles.x = EaseAngleBy8(self->mCamera->mAngles.x, angles.x);
        NikitaLook(self);
        PSVEC4Add(&self->mControl.mPosition, &back, &middle);
        TransformMake(&middle, &self->mControl.mRotation);
        fn_7F0427FC(&self->mBody);
        LightsAt(&middle, &self->mLighting, NULL);
        TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
        NikitaSteer(self);
        isHit = 0;
        from = before;
        from.y = 0.0f;
        to = self->mControl.mPosition;
        to.y = 0.0f;
        if (--self->mTime == 0 || (self->mControl.mMode & 0x30000000)
            || AbsF(height - self->mControl.mPosition.y) > VecLength(&flat)
            || VecDistance(&from, &to) < VecLength(&flat) - 10.0f || SnakeStance() != 6) {
            isHit = 1;
        }
        if (!isHit && fn_7F10B744(gShownGrounds, &before, &self->mControl.mPosition, 0xF, 0x84, 0x84)) {
            isHit = 1;
            self->mControl.mPosition = before;
        }
        if (!isHit && fn_7F1081A8(gShownGrounds, &self->mControl.mPosition, 128, 0xF, 0x84, 0x80)) {
            isHit = 1;
        }
        if (isHit) {
            self->mFlags |= kExplodes;
        }
        smokeWay.x = 0.0f;
        smokeWay.y = 60.0f;
        smokeWay.z = 100.0f;
        smokeWay.w = 1.0f;
        if (!(self->mFlags & kSeenFromIt)) {

            TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
            TransformGet2(&pose);
            behind = pose.mRow[1];
            PSVEC4Scale(&behind, &behind, 380.0f);
            place = &pose.mRow[3];
            PSVEC4Add(place, &behind, place);
            PSVEC4Add(place, &back, place);
            NewSmokeRings(1, &pose, &lbl_7F493220, &smokeWay, 10, 100.0f, 2.0f, 32);
        }
        if ((self->mFlags & kFuelIsLow) || (self->mFlags & kIsOutside)) {
            NikitaStagger(self);
            if (self->mLastTime <= 0) {
                gNikitaState[self->mView] = kNikitaIsLost;
                self->mFlags |= kExplodes;
            } else {
                self->mLastTime--;
            }
        }
        gNikitaTimeLeft = self->mTime;
        break;
    }
    case kStateExploded:                /* the picture stays there for a second */
        gNikitaTimeLeft = 0;
        if (fn_7F2BBBE0() || gNikitaState[self->mView] == kNikitaIsStopped) {
            LOSE(self);
            NikitaShutDoor();
            ActorEnd(self);
            gNikitaState[self->mView] = kNikitaNone;
            return;
        }
        if (--self->mTime <= 0) {
            ActorEnd(self);
            gNikitaState[self->mView] = kNikitaNone;
            break;
        }
        fn_7F023170(&self->mControl);
        if (!(self->mFlags & kNotSteered)) {
            if (VecDistance(&self->mControl.mPosition, self->mOwnerPlace) > 4000.0f && SnakeStance() == 6) {
                if (!self->mCamera->mIsOn) {
                    self->mCamera->mIsOn = 1;
                    ViewChange(self->mView);
                }
                eye.x = 0.0f;
                eye.y = 0.0f;
                eye.z = -3000.0f;
                TransformMake(&self->mControl.mPosition, &self->mCamera->mAngles);
                TransformPoints(&eye, &eye, 1);
                if (fn_7F10B744(self->mControl.mMap, &self->mControl.mPosition, &eye, 0xF, 4, 4)) {
                    f32 length;

                    fn_7F10B7A4(&toWall);
                    length = VecLength(&toWall);
                    if (length > 100.0f) {
                        VecSetLength(&toWall, &toWall, 0.0f, length - 100.0f);
                    }
                    PSVEC4Add(&self->mControl.mPosition, &toWall, &eye);
                }
                EaseFAllBy4(&self->mCamera->mEye, &eye, 3);
                if (!fn_7F1081A8(gShownGrounds, &self->mCamera->mEye, 128, 0xF, 4, 0x80)) {
                    found = fn_7F106A30(gShownGrounds, &self->mCamera->mEye, 0xF, 4);
                    if (found) {
                        fn_7F106FC0(heights);
                        if (!(found & 1)) {
                            heights[0] = -1000000.0f;
                        }
                        if (!(found & 2)) {
                            heights[1] = 1000000.0f;
                        }
                        if (heights[1] - self->mCamera->mEye.y < 128.0f || self->mCamera->mEye.y - heights[0] < 128.0f) {
                            goto tooClose;
                        }
                    }
                    for (i = 0; i < gControlCount; i++) {
                        if (VecDistance(&self->mCamera->mEye, &gControls[i]->mPosition) < 1500.0f) {
                            goto tooClose;
                        }
                    }
                    break;
                }
            }
        tooClose:
            ActorEnd(self);
            gNikitaState[self->mView] = kNikitaNone;
        } else {
            ActorEnd(self);
            gNikitaState[self->mView] = kNikitaNone;
        }
        break;
    }
    gNikitaPlace = self->mControl.mPosition;
    if (self->mCamera->mIsOn) {
        ChannelSetMaps(self->mView, self->mControl.mMapBit);
    }
    if (self->mFlags & kSeenFromIt) {
        self->mPrim->mHidden |= 3 * kPrimHidden;
    } else {
        self->mPrim->mHidden &= ~(3 * kPrimHidden);
    }
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    {
        prim = self->mPrim;
        buffer = prim->mBuffer;

        PSVEC4Add(&self->mControl.mPosition, &back, &light);
        TransformMake(&light, &self->mControl.mRotation);
        TransformMove(&sFlame);
        sprite = prim->mVertices[buffer];
        TransformPoints(sDots, prim->mPoints[buffer], DOTS);
        for (i = 0; i < DOTS; i++) {
            sprite->mWidth = sprite->mHeight = (DOTS - i) * 3 + 10;
            sprite->a = 16.0f + 96.0f * (DOTS - i) / 32.0f;
            sprite++;
        }
    }
}

static void NikitaEnd(Nikita* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    TargetEnd(&self->mAttack2);
    LooseThingRemove(&self->mThing);
    NikitaSilence(self);
    fn_7F0259FC(self->mCamera);
    gNikitaState[self->mView] = kNikitaNone;
    gMissilesFly &= ~4;
    gNikitaTimeLeft = 0;
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
    NikitaShutDoor();
    sNikita = NULL;
}

static void NikitaMakePrim(Nikita* self, Prim* prim, Texture* texture, s32 count, s32 points) {
    PrimSprite* sprite;
    s32 buffer, i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mPriority = 0;
    for (buffer = 0; buffer < 2; buffer++) {
        sprite = prim->mVertices[buffer];
        for (i = 0; i < count; i++) {
            for (k = 0; k < points; k++) {
                sprite->u0 = 0;
                sprite->v0 = 0;
                sprite->u1 = 0x1000;
                sprite->v1 = 0x1000;
                sprite->mWidth = 0;
                sprite->mHeight = 0;
                sprite->r = 0x20;
                sprite->g = 0x18;
                sprite->b = 8;
                sprite->a = 0;
                sprite++;
            }
        }
    }
}

/* It shakes more and more. */
static void NikitaStagger(Nikita* self) {
    if (self->mFlags & kFuelIsLow) {
        s32 range = 60 - self->mLastTime;

        range = (range == 0 ? 1 : range) * 4;
        self->mCamera->mAngles.x = self->mControl.mRotation.x + 0x400 + (u32)Random() % range - range / 2;
        self->mCamera->mAngles.y = self->mControl.mRotation.y + (u32)Random() % range - range / 2;
    }
    if (self->mStaggers == 0) {
        self->mStaggerVoice = SoundStartAt(0x88C, self->mOwnerPlace, 1, 0x2E, 0);
        self->mStaggers = 1;
    }
}

static void NikitaInitTargets(Nikita* self) {
    Target* attack;
    Vec4 size;

    attack = &self->mAttack;
    size.x = 50.0f;
    size.y = 50.0f;
    size.z = 250.0f;
    TargetInit(attack, 0x1005001, 0, 2, &size, &lbl_7F493220);
    TargetSetKind(attack, 0x80000000000LL);
    TargetSetName(attack, kWeaponNikita);
    TargetSetFunc(attack, NikitaHits, self);
    attack = &self->mAttack2;
    size.x = 50.0f;
    size.y = 50.0f;
    size.z = 250.0f;
    TargetInit(attack, 0x2104001, 0, 3, &size, &lbl_7F493220);
    TargetSetName(attack, kWeaponNikita);
    TargetSetFunc(attack, NikitaHits2, self);
    TargetAdd(attack);
}

static s32 NikitaInitControl(Nikita* self, Matrix* from, Control* owner) {
    Control* control;
    Angles angles;

    fn_7F1C7B2C(0, 0x200, 10, &self->mControl.mPosition);
    control = &self->mControl;
    if (fn_7F022FB4(control, kWeaponNikita, owner->mMapBit, 0) < 0) {
        return -1;
    }
    angles.x = owner->mTurn.x - 0x400;
    angles.y = owner->mTurn.y;
    angles.z = owner->mTurn.z;
    MatrixGetPlace(from, &control->mPosition);
    ControlPlace(control, &control->mPosition, &angles);
    fn_7F023FCC(control);
    fn_7F023FEC(control);
    ((BoxWatch*)(control + 1))->mName = NameHash("Nikita");
    ((BoxWatch*)(control + 1))->mFlags |= 0x200C;
    fn_7F023F7C(control, 150, 500, 500);
    control->x9c_ = 0x84;
    control->xb4_ = 0x84;
    control->mFlags |= 0x100;
    return 0;
}

static s32 NikitaInitBody(Nikita* self, Matrix* from) {
    Body* body = &self->mBody;

    fn_7F04272C(body, 0x715F29, 0x12);
    if (body->mObject == NULL) {
        return -1;
    }
    body->mTextureSet = gTextureSet;
    ObjectUseTextures(body->mObject, gTextureSet);
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TransformToObject(body->mObject);
    fn_7F042B20(body, &self->mLighting);
    body->mObject->mFlags |= kObjectNotIn;
    return 0;
}

static inline void NikitaViewOn(Nikita* self) {
    self->mFlags |= kSeenFromIt | kCameraNears;
    if (!self->mCamera->mIsOn) {
        self->mCamera->mIsOn = 1;
        ViewChange(self->mView);
    }
}

static s32 NikitaInitCamera(Nikita* self) {
    Camera* camera = CameraNew(0x167507, lbl_80580AA4, 2, 0);

    self->mCamera = camera;
    if (camera == NULL) {
        return -1;
    }
    CameraSetKind(camera, 4, 0x200);
    CameraSetAngles(camera, &self->mControl.mRotation);
    CameraSetDistance(camera, 500);
    CameraSetZoom(camera, 1.5f);
    CameraSetBlend(camera, 1, 0, 0, 0);
    camera->mEye = self->mControl.mPosition;
    NikitaViewOn(self);
    return 0;
}

static s32 NikitaInit(Nikita* self, Matrix* from, Control* owner, s32 r5, s32 view) {
    Vec4 at;                        /* set, but not used, as in Game/LaunchedRocket.c */
    Vec4 place;
    Texture* texture;
    Prim* prim;
    s32 i;

    MatrixGetPlace(from, &place);
    at = owner->mPosition;
    ((f32*)&at)[1] = place.y;
    if (NikitaInitControl(self, from, owner) < 0) {
        return -1;
    }
    if (NikitaInitBody(self, from) < 0) {
        return -1;
    }
    NikitaInitTargets(self);
    if (NikitaInitCamera(self) < 0) {
        return -1;
    }
    self->mOwnerPlace = &owner->mPosition;
    self->mTime = gNikitaTime;
    self->mLastTime = 60;
    self->mPad = &gPads[view];
    self->mView = view;
    self->mVelocity.x = self->mVelocity.z = 0.0f;
    self->mVelocity.y = -24.0f;
    self->mStaggers = 0;
    self->mFlightHeard = 0;
    self->mFlightVoice = 0;
    self->mFollowed = gCameraFollowed[view];
    gNikitaState[view] = kNikitaFlies;
    gMissilesFly |= 4;
    gNikitaPlace = self->mControl.mPosition;
    LooseThingInit(&self->mThing, kWeaponNikita, &self->mControl.mPosition, &self->mControl.mStep);
    LooseThingAdd(&self->mThing);
    texture = TextureFind(NameHash("light05_msk"));
    prim = self->mPrim = PrimNew(0xA0004, 1, DOTS, 0);
    if (prim == NULL) {
        return -1;
    }
    NikitaMakePrim(self, prim, texture, 1, DOTS);
    for (i = 0; i < DOTS; i++) {
        sDots[i].x = 0.0f;
        sDots[i].y = 9.375f * (i + 1);
        sDots[i].z = 0.0f;
    }
    self->mStickY = self->mStickX = 0;
    return 0;
}

void* NewNikita(Matrix* from, Control* owner, s32 r5, s32 view) {
    Nikita* self = ActorNew(6, 0x2000, sizeof(Nikita), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)NikitaUpdate, (ActorFunc)NikitaEnd);
        if (NikitaInit(self, from, owner, r5, view) < 0) {
            ActorEnd(self);
            return NULL;
        }
        if (++gState->x168_ > 30000) {
            gState->x168_ = 30000;
        }
        AmmoUse(kWeaponNikita, 1);
        NewPadVibrationTimed(NameHash("rai_rgb_fire"), 0);
        fn_7F2568E4(kWeaponNikita);
    }
    sNikita = self;
    MapDoorsHold();
    MapDoorSetMaps(gNikitaDoor, lbl_80580AA8, lbl_80580AA8);
    MapDoorSetIfAny(gNikitaDoor, 1);
    return self;
}

s32 NikitaExplode(void) {
    if (gNikitaTimeLeft <= 0 || sNikita == NULL) {
        return 0;
    }
    sNikita->mFlags |= kExplodes;
    return 1;
}
