#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/CameraWork.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/LifeBar.h"
#include "Game/LimbSnow.h"
#include "Game/PadVibration.h"
#include "Game/Rappel.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeOrder.h"
#include "Game/SoundPlace.h"
#include "Game/SpeechQueue.h"
#include "Game/Status.h"
#include "Game/TankCamera.h"
#include "Game/Walls.h"
#include "Runtime/String.h"

/* Snake on a rope at the outside of the tower: he climbs, walks along the wall and kicks himself off it. x runs along the wall, y up,
 * z away from it. The names of what he does are guesses. */

struct Rappel;
typedef void (*RappelFunc)(struct Rappel* self, s32 frame);

/* A pendulum: the rope along the wall, or away from it. */
typedef struct Swing {
    s32 mSpeed;                     /* 0x00  always positive, */
    s32 mStart;                     /* 0x04  at this angle, where it was set */
    s32 mWay;                       /* 0x08  1, -1 */
    s32 mGravity;                   /* 0x0C */
    s32 mStep;                      /* 0x10  the last one, always positive */
    s32 mAcross;                    /* 0x14  from the rope's upper end */
    s32 mDown;                      /* 0x18 */
    s32 mAngle;                     /* 0x1C */
    s32 mAngleBefore;               /* 0x20 */
    s32 mSpeedTo;                   /* 0x24  it comes to rest: down to these */
    s32 mStartTo;                   /* 0x28 */
    s32 mFrames;                    /* 0x2C  in so many frames */
    s32 mMiddle;                    /* 0x30 */
    f32* mAt;                       /* 0x34  x or z of the place */
    s16* mTurn;                     /* 0x38  and the angle that goes with it */
} Swing;
CHECK_SIZEOF(Swing, 0x3C);

typedef struct Rope {
    Prim* mUpper;                   /* 0x000 */
    u8 x004_[0x200];
    Prim* mLower;                   /* 0x204 */
    u8 x208_[0x400];
    s32 mAngles[32];                /* 0x608  of the lower one's pieces */
    s32 x688_;
    s32 mSway;                      /* 0x68C */
} Rope;
CHECK_SIZEOF(Rope, 0x690);

/* What the script says about the wall. */
typedef struct RappelArea {
    Angles mMin;                    /* 0x00 */
    Angles mMax;                    /* 0x08 */
    Angles mRope;                   /* 0x10  its upper end */
} RappelArea;

enum { kRappelViews = 32 };

typedef struct Rappel {
    Actor mActor;                   /* 0x0000 */
    s8 mSnow;                       /* 0x0030  a guess: up to 3, more every ten seconds, falls off when he moves hard */
    s8 x31_;
    s16 mSnowTime;                  /* 0x0032 */
    u8 x34_[0xC];
    Control mControl;               /* 0x0040 */
    u8 x120_[0x14];
    u16 mZoneCount;                 /* 0x0134  as in ControlZones */
    u16 x136_;
    u32 mZones[38];                 /* 0x0138 */
    Body mBody;                     /* 0x01D0 */
    u8 x1fc_[0x1E8];
    s16 mMotion;                    /* 0x03E4 */
    u8 x3e6_[6];
    Lighting mLighting;             /* 0x03EC */
    u8 x46c_[4];
    LifeBar mLife;                  /* 0x0470 */
    u8 x4d8_[8];
    LifeBar mGrip;                  /* 0x04E0 */
    s32 mGripMost;                  /* 0x0548 */
    s32 mHitFrame;                  /* 0x054C */
    void* mActor550;                /* 0x0550  ended with him */
    u8 x554_[0xC];
    Target mTarget;                 /* 0x0560 */
    TargetDamage mDamage;           /* 0x0620 */
    Vec4 mPlaceBefore;              /* 0x0640 */
    Rope mRope;                     /* 0x0650 */
    u8 xce0_[8];
    s32 mOtherName;                 /* 0x0CE8  the script's option n */
    Control* mOther;                /* 0x0CEC  who has that name */
    Pad* mPad;                      /* 0x0CF0 */
    RappelFunc mAct;                /* 0x0CF4  what he does now */
    s32 mFrame;                     /* 0x0CF8  since it began */
    s32 mSide;                      /* 0x0CFC  1, -1, 0; falling: his speed along the wall */
    s32 xd00_;
    s16 xd04_, xd06_;               /* 0x0D04  each act's own */
    s16 xd08_;
    s16 mSettles;                   /* 0x0D0A  frames until the swing along the wall begins */
    s16 xd0c_, xd0e_;
    Swing mSwings[2];               /* 0x0D10  along the wall, away from it */
    s32 mLength;                    /* 0x0D88  of the rope */
    s16 mOut;                       /* 0x0D8C  how far the camera's picture is moved out (a guess) */
    s16 xd8e_;
    s32 xd90_, xd94_;
    Angles mLook;                   /* 0x0D98 */
    Angles mLean;                   /* 0x0DA0 */
    s32 mFloorWait;                 /* 0x0DA8  counts up to 0, then the floor counts again, */
    s32 mCeilingWait;               /* 0x0DAC */
    s32 mWallWait;                  /* 0x0DB0 */
    s32 mKickWait;                  /* 0x0DB4  below 0: the button was just pressed */
    s32 mFlags;                     /* 0x0DB8 */
    s32 mState;                     /* 0x0DBC */
    s32 mShowWait;                  /* 0x0DC0  the first view begins or ends: he disappears when it is 0 */
    s32 mSafe;                      /* 0x0DC4  frames in which nothing hits him, 0: until told */
    u8 xdc8_[4];
    RappelArea mArea;               /* 0x0DCC */
    s32 mViewCount;                 /* 0x0DE4 */
    s32 mView;                      /* 0x0DE8 */
    s32 mHeights[kRappelViews];     /* 0x0DEC  from here down the camera has the next view */
    Angles mViews[kRappelViews];    /* 0x0E6C  the camera's angles, z: its distance */
    u8 xf6c_[0x10];
    s16 mPushed;                    /* 0x0F7C  he let himself down (1) or pulled himself up (-1) while he swung */
    s16 mPushTime;                  /* 0x0F7E */
    s32 xf80_;                      /* 0x0F80  the script's option e */
    s32 mScripts[3];                /* 0x0F84 */
    s32 mVoices[4];                 /* 0x0F90 */
    Camera* mCamera;                /* 0x0FA0 */
    Angles mTurns[24];              /* 0x0FA4  of his bones; how many is a guess */
    u8 x1064_[0x9C];
} Rappel;
CHECK_SIZEOF(Rappel, 0x1100);
CHECK_OFFSETOF(Rappel, mBody, 0x1D0);
CHECK_OFFSETOF(Rappel, mTarget, 0x560);
CHECK_OFFSETOF(Rappel, mSwings, 0xD10);
CHECK_OFFSETOF(Rappel, mCamera, 0xFA0);

enum {                              /* mFlags */
    kRappelCrouches = 1,
    kRappelBegins = 2,
    kRappelStands = 0x80,           /* on something: he turns without the rope */
    kRappelIsHit = 0x100,
    kRappelFirstPerson = 0x1000,
    kRappelFalls = 0x2000,
    kRappelBlinks = 0x8000
};

enum {                              /* mState */
    kRappelOtherNear = 2,
    kRappelInArea = 0x10,           /* always set */
    kRappelInArea2 = 0x20,          /* the same */
    kRappelSwings = 0x100,          /* along the wall */
    kRappelSwingsOut = 0x200,
    kRappelSwingEnds = 0x400,
    kRappelSwingOutEnds = 0x800,
    kRappelAtCeiling = 0x1000,
    kRappelOnFloor = 0x2000,
    kRappelAtWall = 0x4000,
    kRappelStick = 0x8000,          /* a stick moves him, not the cross */
    kRappelHolds = 0x10000,         /* no pendulum */
    kRappelBehind = 0x100000,
    kRappelKicked = 0x200000,       /* the button is still held */
    kRappelCrouched = 0x400000,     /* the same */
    kRappelSettles = 0x800000,
    kRappelDropped = 0x2000000
};

enum {                              /* some of his motions */
    kMotionWalkRight = 2,
    kMotionWalkLeft = 3
};

#define ABS(x) ((x) < 0 ? -(x) : (x))

/* All that he had taken from hits is counted, and forgotten. */
#define FORGET_HIT(target)                \
    (target).mHit &= ~1;                  \
    (target).mDamage->mForce = 0;         \
    (target).mDamage->x16_ = 0;           \
    (target).mDamage->x00_ = lbl_7F493220

#define SHAKE_SNOW_OFF(count, spread)                                                                               \
    NewLimbSnow(0, 0xF6D542, 0, 0x20, count, 0x20, 0x50505037, 0x40404030, 10.0f, 10.0f, 30, 40, spread, 2)

static s32 lbl_80559698;                        /* pulls him to the wall; nobody sets it */
Rappel* lbl_8055969C;
static s32 lbl_805596A0[2];                     /* a message's words */
static s16 lbl_805596A8, lbl_805596AA;          /* the area's least and most x, */
static s16 lbl_805596AC, lbl_805596AE;          /* and y */
static s32 lbl_805596B0;                        /* kRappelOtherNear */
extern s32 lbl_80580940;                        /* as lbl_8058093C (a guess) */
extern Angles lbl_8055773C;                     /* the camera's angles */


static void RappelSetFlags(Rappel* self, s32 flags);
static void RappelClearFlags(Rappel* self, s32 flags);
static s32 RappelFlags(Rappel* self, s32 flags);
static void RappelSetState(Rappel* self, s32 state);
static s32 RappelHasState(Rappel* self, s32 state);
static void RappelClearState(Rappel* self, s32 state);
static void RappelSetAct(Rappel* self, RappelFunc act);
static void RappelSetReach(Rappel* self, s32 reach);
static void RappelShowLater(Rappel* self, s32 frames);
static void RappelPlayMotion(Rappel* self, s32 motion, s32 frames);
static s32 RappelMotionEnded(Rappel* self);
static void RappelMove(Control* control, Body* body);
static void RappelPlace(Rappel* self);
static void RappelRopeEnd(Object* object, Vec4* to);
static void RappelBeginSwing(Rappel* self);
static void RappelStopSwings(Rappel* self);
static void RappelLeaveFloor(Rappel* self);
static void RappelLandVibration(void);
static s32 RappelIsOutside(Rappel* self, Vec4* at);
static s32 RappelPullsUp(Rappel* self);
static s32 RappelLetsDown(Rappel* self);
static void RappelFindOther(Rappel* self);
static void RappelReadButtons(Rappel* self);
static void RappelLookAround(Rappel* self);
static void RappelStartSwing(Rappel* self);
static void RappelStartSwingOut(Rappel* self);
static void RappelSwing(Rappel* self, Swing* swing, s32 isOut);
static void RappelDrawUpper(Rappel* self);
static void RappelDrawLower(Rappel* self);
static void RappelStop(Rappel* self);
static void RappelFrame(Rappel* self);
static void RappelStand(Rappel* self, s32 frame);
static void RappelWalk(Rappel* self, s32 frame);
static void RappelClimb(Rappel* self, s32 frame);
static void RappelDescend(Rappel* self, s32 frame);
static void RappelCrouch(Rappel* self, s32 frame);
static void RappelCrouchDown(Rappel* self, s32 frame);
static void RappelOnFloor(Rappel* self, s32 frame);
static void RappelKick(Rappel* self, s32 frame);
static void RappelWalkFloor(Rappel* self, s32 frame);
static void RappelBegin(Rappel* self, s32 frame);
static void RappelFall(Rappel* self, s32 frame);
static void RappelHitOnFloor(Rappel* self, s32 frame);
static void RappelHit(Rappel* self, s32 frame);
static void RappelBounce(Rappel* self, s32 frame);
static void RappelLieDead(Rappel* self, s32 frame);
static void RappelGone(Rappel* self, s32 frame);

static void RappelInitSwings(Rappel* self) {
    RappelStopSwings(self);
    self->mSwings[0].mAcross = self->mSwings[0].mDown = 0;
    self->mSwings[1].mAcross = self->mSwings[1].mDown = 0;
    self->mSwings[0].mGravity = 0x18;
    self->mSwings[1].mGravity = 0x40;
    self->mSwings[0].mMiddle = self->mArea.mRope.x;
    self->mSwings[1].mMiddle = self->mArea.mRope.z;
    self->mSwings[0].mAt = &self->mControl.mPosition.x;
    self->mSwings[1].mAt = &self->mControl.mPosition.z;
    self->mSwings[0].mTurn = &self->mControl.mTurn.z;
    self->mSwings[1].mTurn = &self->mControl.mTurn.x;
}

static s32 RappelReadViews(Rappel* self) {
    Angles* view;
    s32* height;
    s32 heights = 0;
    s32 views = 0;
    char* at;

    if (ScriptFind('c') != NULL) {
        view = self->mViews;
        for (;;) {
            if (ScriptMore() == NULL) {
                break;
            }
            if (views == kRappelViews) {
                break;
            }
            at = ScriptMore();
            ScriptShorts(at, (s16*)view);
            views++;
            view++;
        }
    }
    if (ScriptFind('h') != NULL) {
        height = self->mHeights;
        for (;;) {
            at = ScriptMore();
            if (at == NULL) {
                break;
            }
            if (heights == kRappelViews) {
                break;
            }
            *height = ScriptValue(at);
            height++;
            heights++;
        }
    }
    self->mViewCount = views;
    self->mView = 0;
    return 0;
}

/* A TargetFunc: something hits him. */
static void RappelTakeHit(Target* attack, Target* target, void* data) {
    Rappel* self = target->mData;
    s16 force;
    u64 kind;
    Vec4 at;
    Vec4 way;
    Object* object;

    if (RappelFlags(self, kRappelBlinks)) {
        TargetForget(target);
        return;
    }
    if (self->mHitFrame != gFrames) {
        lbl_80580AF0 = 0;
        self->mHitFrame = gFrames;
    } else if (attack->mKind & 0x4000000000000000ULL) {
        TargetForget(target);
        return;
    }
    lbl_80580AF0 |= attack->mKind;
    kind = attack->mKind & ~0x1020080000000000ULL;
    if (attack->mDamage == NULL || !(kind & ~0x0000400000000800ULL)) {
        if (target->mKind == attack->mKind) {
            TargetForget(target);
        }
        target->mKind &= ~attack->mKind;
        return;
    }
    if ((target->mHit & 1) && target->mKind) {
        force = attack->mDamage->mForce;
        target->mDamage->x00_ = lbl_7F493220;
        TargetHurt(attack, target);
        gState->x16e_ += attack->mDamage->mForce;
        self->mLife.mLife -= attack->mDamage->mForce;
        gState->mLife = self->mLife.mLife;
        if (gState->x16e_ > 30000) {
            gState->x16e_ = 30000;
        }
        attack->mDamage->mForce = force;
        object = self->mBody.mObject;
        at.x = object->mParts[11].mMatrix.mRow[3].x;
        at.y = object->mParts[11].mMatrix.mRow[3].y;
        at.z = object->mParts[11].mMatrix.mRow[3].z;
        way.x = at.x - attack->mPosition.x;
        way.y = at.y - attack->mPosition.y;
        way.z = at.z - attack->mPosition.z;
        if (!(attack->mKind & 0x0000500000000000ULL) && attack->mDamage->mForce > 0) {
            if (target->mDamage->mLife + lbl_8058093C + lbl_80580940 > 0) {
                fn_7F1E50F0(&object->mParts[11].mMatrix, &at, &way, 0, 0);
            } else {
                fn_7F1E50F0(&object->mParts[11].mMatrix, &at, &way, 1, 0);
            }
        }
    } else {
        TargetForget(target);
    }
}

static f32 lbl_7F478300 = -13600.0f;            /* z of the wall he climbs */
static Vec4 lbl_7F478304 = {0.0f, 0.0f, 0.0f, 0.0f};
static Vec4 lbl_7F478314 = {300.0f, 900.0f, 300.0f, 0.0f};

static s32 RappelInitTarget(Rappel* self, s32 map) {
    Target* target = &self->mTarget;
    s16 life;

    if (target == NULL) {
        return -1;
    }
    TargetInit(target, 0x11, map, 1, &lbl_7F478314, &lbl_7F478304);
    life = gState->mMaxLife;
    TargetSetDamage(target, &self->mDamage, 1, life, 0, 0, &lbl_7F493220);
    TargetAdd(target);
    TargetSetFunc(target, RappelTakeHit, self);
    gState->mLife = life;
    return 0;
}

static void RappelReadArea(Rappel* self) {
    RappelArea* area = &self->mArea;
    char* at;

    at = ScriptFind('a');
    if (at != NULL) {
        ScriptShorts(at, (s16*)&area->mMax);
    } else {
        area->mMax.x = 6000;
        area->mMax.y = 26000;
    }
    lbl_805596AE = area->mMax.y;
    lbl_805596AA = area->mMax.x;
    at = ScriptFind('i');
    if (at != NULL) {
        ScriptShorts(at, (s16*)&area->mMin);
    } else {
        area->mMin.x = -7000;
        area->mMin.y = -12500;
        area->mMin.z = 0;
    }
    lbl_805596AC = area->mMin.y;
    lbl_805596A8 = area->mMin.x;
    at = ScriptFind('r');
    if (at != NULL) {
        ScriptShorts(at, (s16*)&area->mRope);
    } else {
        area->mRope.x = -3000;
        area->mRope.y = 30000;
        area->mRope.z = 600;
    }
}

static void RappelReadScripts(Rappel* self) {
    s32 count;
    s32* to;
    char* at;

    if (ScriptFind('w') != NULL) {
        count = 0;
        to = self->mScripts;
        for (;;) {
            at = ScriptMore();
            if (at == NULL) {
                break;
            }
            if (count == 3) {
                break;
            }
            *to = ScriptValue(at);
            to++;
            count++;
        }
    }
}

static void RappelReadVoices(Rappel* self) {
    s32 count;
    s32* to;
    char* at;

    if (ScriptFind('v') != NULL) {
        count = 0;
        to = self->mVoices;
        for (;;) {
            at = ScriptMore();
            if (at == NULL) {
                break;
            }
            if (count == 4) {
                break;
            }
            *to = ScriptValue(at);
            to++;
            count++;
        }
    }
}

static s32 RappelInitRope(Rappel* self) {
    Rope* rope = &self->mRope;
    PrimVertex* vertex;
    Vec4* point;
    s32 buffer, i, k, y;
    Prim* prim;
    Texture* texture;

    prim = PrimNew(0x520002, 16, 4, 0);
    prim->mPriority = 1500;
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x3D32A5);
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    for (buffer = 0; buffer < 2; buffer++) {
        y = 500;
        vertex = prim->mVertices[buffer];
        point = prim->mPoints[buffer];
        for (i = 0; i < 16; i++) {
            for (k = 0; k < 4; k++) {
                point->x = k & 1 ? 34 : -34;
                point->y = k & 2 ? y : y - 500;
                point->z = -1050.0f;
                point->w = 1.0f;
                point++;
                vertex->r = 0x30;
                vertex->g = 0x30;
                vertex->b = 0x30;
                vertex->a = 0x80;
                vertex->mFlags = 0;
                vertex->u = k & 1 ? 0 : 0x1000;
                vertex->v = k & 2 ? 0x1000 : 0;
                vertex++;
            }
            y += 500;
        }
        point = prim->mPoints[buffer];
        point[0].z = 0.0f;
        point[1].z = 0.0f;
        point[2].z *= 0.5f;
        point[3].z *= 0.5f;
        point[4].z *= 0.5f;
        point[5].z *= 0.5f;
    }
    rope->mUpper = prim;
    prim = PrimNew(0x520002, 32, 4, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mPriority = 1500;
    texture = TextureFind(0x3D32A5);
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    for (buffer = 0; buffer < 2; buffer++) {
        y = 0;
        vertex = prim->mVertices[buffer];
        point = prim->mPoints[buffer];
        for (i = 0; i < 32; i++) {
            for (k = 0; k < 4; k++) {
                point->x = k & 1 ? 34 : -34;
                point->y = k & 2 ? y - 500 : y;
                point->z = 1050.0f;
                point->w = 1.0f;
                point++;
                vertex->r = 0x30;
                vertex->g = 0x30;
                vertex->b = 0x30;
                vertex->a = 0x80;
                vertex->mFlags = 0;
                vertex->u = k & 1 ? 0x1000 : 0;
                vertex->v = k & 2 ? 0x1000 : 0;
                vertex++;
            }
            y -= 500;
        }
        point = prim->mPoints[buffer];
        point[0].z = 0.0f;
        point[1].z = 0.0f;
        point[2].z *= 0.5f;
        point[3].z *= 0.5f;
        point[4].z *= 0.5f;
        point[5].z *= 0.5f;
    }
    for (i = 0; i < 32; i++) {
        rope->mAngles[i] = 0;
    }
    rope->mLower = prim;
    rope->mSway = 0;
    rope->x688_ = 0;
    return 0;
}

static void RappelUpdate(void* actor) {
    Rappel* self = actor;
    Matrix far;
    Matrix matrix;
    Vec4 at;

    fn_7F04291C(&self->mBody);
    if (self->mTarget.mDamage->mLife <= 0) {
        self->mControl.mFlags |= 0x10;
    }
    self->mControl.mHeight = RappelHasState(self, kRappelDropped) ? self->mBody.mHeight : 980.0f;
    RappelMove(&self->mControl, &self->mBody);
    gSnakePosition = self->mControl.mPosition;
    gSnakePosition.z = -13200.0f;
    if (self->mAct != RappelKick && self->mAct != RappelStand && self->mAct != RappelHit && self->mAct != RappelFall
        && self->mAct != RappelBounce && self->mAct != RappelLieDead) {
        self->mControl.mPosition.z = lbl_7F478300;
    } else {
        self->mControl.mPosition.z = self->mControl.mPosition.z > -13200.0f ? self->mControl.mPosition.z : -13200.0f;
    }
    self->mControl.mPosition.y = self->mControl.mPosition.y < 21000.0f ? self->mControl.mPosition.y : 21000.0f;
    if (!RappelFlags(self, kRappelFalls)) {
        TransformGet2(&matrix);
        MatrixToMtx(&matrix, (f32(*)[4])&self->mRope.mUpper->mMatrix);
        TransformGet2(&matrix);
        MatrixToMtx(&matrix, (f32(*)[4])&self->mRope.mLower->mMatrix);
    }
    RappelPlace(self);
    if ((!(self->mControl.mFlags & 1) && !(self->mControl.mFlags & 2)) || self->mOut > 0) {
        TransformGet(&far);
        self->mOut = EaseBy4(self->mOut, self->mControl.x40_);
        far.mRow[3].z += self->mOut;
        TransformSet(&far);
    }
    fn_7F0429C4(&self->mBody);
    LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    TargetSetPlace(&self->mTarget, &self->mControl.mPosition, gCurrentMap);
    if (!RappelFlags(self, kRappelFalls)) {
        RappelRopeEnd(self->mBody.mObject, &at);
        self->mRope.mUpper->mMatrix.mRow[0].w = at.x;
        self->mRope.mUpper->mMatrix.mRow[1].w = at.y;
        self->mRope.mUpper->mMatrix.mRow[2].w = at.z;
        self->mRope.mLower->mMatrix.mRow[0].w = at.x;
        self->mRope.mLower->mMatrix.mRow[1].w = at.y;
        self->mRope.mLower->mMatrix.mRow[2].w = at.z;
    }
    gCameraFollowed[0].x = self->mBody.mObject->mParts[12].mMatrix.mRow[3].x;
    gCameraFollowed[0].y = self->mBody.mObject->mParts[12].mMatrix.mRow[3].y;
    gCameraFollowed[0].z = self->mBody.mObject->mParts[12].mMatrix.mRow[3].z;
    gCameraFollowed[0].y -= self->mTarget.mSize.y;
    gCameraFollowed[0].z += 500.0f;
    FirstPersonPitch[0] = self->mControl.mRotation;
    FirstPersonPitch[0].z = 0;
    gState->mLife = self->mTarget.mDamage->mLife;
    if (gState->mLife < 0) {
        gState->mLife = 0;
    }
    RappelFrame(self);
    fn_7F296240((SnakeActor*)self);
    if (self->mSnow < 3) {
        self->mSnowTime++;
        if (self->mSnowTime >= 600) {
            self->mSnow++;
            self->mSnowTime = 0;
        }
    }
}

static void RappelEnd(void* actor) {
    Rappel* self = actor;

    fn_7F27E1C0(&self->mLife);
    fn_7F27E1C0(&self->mGrip);
    if (self->mActor550 != NULL) {
        ActorEnd(self->mActor550);
    }
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    TargetEnd(&self->mTarget);
    PrimDelete(self->mRope.mUpper);
    PrimDelete(self->mRope.mLower);
    if (gSnakeControl == &self->mControl) {
        gSnakeControl = NULL;
    }
    if (SnakeActorPtr == &self->mBody) {
        SnakeActorPtr = NULL;
    }
    SpeechClear();
    lbl_8055969C = NULL;
}

static s32 RappelInit(Rappel* self, s32 name, s32 map) {
    Control* control = &self->mControl;
    Body* body;

    self->mPad = &GvPads[0];
    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    fn_7F023E5C(control, &self->mBody);
    fn_7F0242F4(control, ScriptFind('p'), ScriptFind('d'));
    fn_7F023F7C(control, 0, 450, 450);
    self->mControl.x40_ = 450;
    fn_7F023FC0(control, 0x10, 0);
    fn_7F024060(control, 1);
    fn_7F023FEC(control);
    gSnakeControl = control;
    gSnakePosition = control->mPosition;
    body = &self->mBody;
    fn_7F04272C(body, 0xF7A622, 0x22);
    fn_7F042C1C(body, self->mTurns);
    fn_7F042C2C(body, 0, 0xF7DF88, 0x20000);
    fn_7F042B20(body, &self->mLighting);
    fn_7F042C94(body, 0, 0, 0, 0xFFFFFFFF, 0);
    if (RappelInitTarget(self, map) < 0) {
        return -1;
    }
    if (RappelInitRope(self) < 0) {
        return -1;
    }
    if (RappelReadViews(self) < 0) {
        return -1;
    }
    RappelReadArea(self);
    RappelReadScripts(self);
    RappelReadVoices(self);
    self->mOtherName = 0;
    if (ScriptFind('n') != NULL) {
        self->mOtherName = ScriptValue(ScriptMore());
    } else {
        self->mOtherName = 0;
    }
    if (ScriptFind('e') != NULL) {
        self->xf80_ = ScriptValue(ScriptMore());
    } else {
        self->xf80_ = -1;
    }
    SnakeActorPtr = body;
    self->mAct = RappelBegin;
    self->mFrame = 0;
    self->xd00_ = 0;
    self->mSide = 0;
    self->xd06_ = 0;
    self->xd04_ = 0;
    RappelInitSwings(self);
    self->mLook = gNoAngles;
    self->mPlaceBefore = self->mControl.mPosition;
    self->mLength = 10000;
    self->mControl.x40_ = 450;
    self->xd90_ = 0;
    self->xd94_ = -1;
    self->mFlags = 0;
    self->mState = 0;
    self->mShowWait = 0;
    self->mSafe = 0;
    self->mFloorWait = 0;
    self->mCeilingWait = 0;
    self->mWallWait = 0;
    fn_7F2BAAD8(&self->mLife, &self->mGrip, &self->mGripMost, 1);
    fn_7F27E638(&self->mGrip);
    self->mCamera = CameraNew(0xD1C85C, 0, 2, 0);
    CameraSetKind(self->mCamera, 4, 0x300);
    CameraSetAngles(self->mCamera, &self->mControl.mRotation);
    CameraSetDistance(self->mCamera, 1000);
    CameraSetZoom(self->mCamera, 2.0f);
    CameraSetBlend(self->mCamera, 5, 6, 0, 0);
    lbl_805596B0 = 0;
    self->mSnow = 0;
    self->x31_ = 0;
    self->mSnowTime = 0;
    return 0;
}

s32 fn_7F0B3544(void) {
    s32 is = 0;

    if (lbl_8055969C != NULL && lbl_8055969C->mCamera->mIsOn) {
        is = 1;
    }
    return is != 0;
}

void* fn_7F0B357C(s32 name, s32 map) {
    Rappel* self = ActorNew(5, 0x2000, sizeof(Rappel), 0);

    if (self != NULL) {
        ActorSetFuncs(self, RappelUpdate, RappelEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (RappelInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    lbl_8055969C = self;
    ActorLink(self, fn_7F2C742C(&self->mBody, 0x8512B3));
    return self;
}

/* An option turns the view round: up is down. */
static void RappelTurnButtons(u16* buttons) {
    s32 old;

    if (!(gState->mFlags & 0x1000) || (gGameStatus & 0x40000000)) {
        return;
    }
    old = *buttons & (kPadUp | kPadDown);
    *buttons &= ~(kPadUp | kPadDown);
    if (old & kPadUp) {
        *buttons |= kPadDown;
    }
    if (old & kPadDown) {
        *buttons |= kPadUp;
    }
}

static void RappelTurnStick(u8* y) {
    if (!(gState->mFlags & 0x1000) || (gGameStatus & 0x40000000)) {
        return;
    }
    *y = -(*y - 0xFF);
}

static void RappelSafeAfterHit(Rappel* self) {
    RappelSetFlags(self, kRappelBlinks);
    self->mSafe = 32;
    self->mTarget.mFlags &= ~0x11;
}

static void RappelSafeFor(Rappel* self, s32 frames) {
    RappelSetFlags(self, kRappelBlinks);
    self->mSafe = frames;
    self->mTarget.mFlags &= ~0x11;
}

static void RappelNotSafe(Rappel* self) {
    RappelClearFlags(self, kRappelBlinks);
    self->mTarget.mFlags |= 0x11;
}

/* 1: the player wants him to kick himself off; notes which way. */
static s32 RappelKicksOff(Rappel* self) {
    RappelClearState(self, 0x1020000);
    if (!RappelHasState(self, kRappelInArea)) {
        return 0;
    }
    if (RappelHasState(self, kRappelKicked)) {
        return 0;
    }
    if (self->mKickWait >= 0) {
        return 0;
    }
    RappelSetState(self, kRappelKicked);
    self->mSide = 0;
    if (self->mPad->mButtons & kPadRight) {
        self->mSide = 1;
    } else if (self->mPad->mButtons & kPadLeft) {
        self->mSide = -1;
    }
    if (self->mPad->mButtons & kPadDown) {
        RappelSetState(self, 0x20000);
    } else if (self->mPad->mButtons & kPadUp) {
        RappelSetState(self, 0x1000000);
    }
    if (self->mSafe == 0) {
        RappelSafeFor(self, 0);
    }
    return 1;
}

static s32 RappelCrouches(Rappel* self) {
    if (!RappelHasState(self, kRappelAtWall)) {
        return 0;
    }
    if (RappelHasState(self, kRappelAtCeiling)) {
        return 0;
    }
    if (RappelHasState(self, kRappelCrouched)) {
        return 0;
    }
    if (self->mPad->mButtons & kPadCircle) {
        RappelSetState(self, kRappelCrouched);
        return 1;
    }
    return 0;
}

static s32 RappelWalks(Rappel* self) {
    s32 buttons;

    if (RappelHasState(self, kRappelOnFloor)) {
        return 0;
    }
    buttons = self->mPad->mButtons;
    if (!(buttons & (kPadLeft | kPadRight))) {
        return 0;
    }
    if (buttons & kPadRight) {
        self->mSide = 1;
    } else {
        self->mSide = -1;
    }
    return 1;
}

static s32 RappelWalksOnFloor(Rappel* self) {
    s32 buttons = self->mPad->mButtons;

    if (!(buttons & (kPadLeft | kPadRight))) {
        return 0;
    }
    if (buttons & kPadRight) {
        self->mSide = 1;
    } else {
        self->mSide = -1;
    }
    return 1;
}

static s32 RappelStopsWalking(Rappel* self) {
    s32 buttons = self->mPad->mButtons;

    if (!(buttons & kPadRight) && self->mSide == 1) {
        return 1;
    }
    if (!(buttons & kPadLeft) && self->mSide == -1) {
        return 1;
    }
    return 0;
}

static void RappelNoteOther(Rappel* self) {
    RappelClearState(self, kRappelOtherNear);
    if (!RappelFlags(self, kRappelFalls) && self->mOther != NULL && self->mOther->mPosition.z > self->mArea.mMin.z) {
        RappelSetState(self, kRappelOtherNear);
    }
}

/* The camera's angles and distance go by an eighth of a degree or so to those of the height he is at. */
static void RappelMoveCamera(Rappel* self) {
    Angles now;
    Angles way;
    s32 view, next, y;

    if (self->mAct == RappelBegin) {
        return;
    }
    if (RappelFlags(self, kRappelFirstPerson)) {
        return;
    }
    next = -1;
    view = self->mView;
    if (view != self->mViewCount - 1) {
        next = view + 1;
    }
    y = self->mControl.mPosition.y;
    if (y > self->mHeights[view]) {
        if (view > 0) {
            view--;
        }
    } else if (next != -1 && y < self->mHeights[view + 1]) {
        view++;
    }
    self->mView = view;
    now = lbl_8055773C;
    now.z = lbl_80557734;
    ShortsSubtract((s16*)&self->mViews[view], (s16*)&now, (s16*)&way);
    if (ABS(way.z) > 0x40) {
        way.z = way.z > 0 ? 0x40 : -0x40;
    }
    lbl_80557734 += way.z;
    CameraSetDistance(self->mCamera, lbl_80557734);
    way.z = 0;
    if (ABS(way.x) > 8) {
        way.x = way.x > 0 ? 8 : -8;
    }
    if (ABS(way.y) > 8) {
        way.y = way.y > 0 ? 8 : -8;
    }
    ShortsAdd((s16*)&lbl_8055773C, (s16*)&way, (s16*)&lbl_8055773C);
    CameraSetAngles(self->mCamera, &lbl_8055773C);
}

static void RappelTurnCamera(Rappel* self) {
    lbl_8055773C.y = self->mSwings[0].mAcross / 48 + 0x800;
    CameraSetAngles(self->mCamera, &lbl_8055773C);
}

static void RappelNoteStick(Rappel* self) {
    u8* axis;
    s32 i;

    RappelClearState(self, kRappelStick);
    if (self->mPad->mSticks != 0 && (self->mPad->mButtons & kPadDirections)) {
        axis = &self->mPad->mRightX;
        for (i = 0; i < 4; i++, axis++) {
            if (*axis < 0x7F || *axis > 0x81) {
                RappelSetState(self, kRappelStick);
                break;
            }
        }
    }
}

/* He isn't drawn while the camera is in his head. */
static void RappelShowBody(Rappel* self) {
    if (self->mShowWait == 0) {
        return;
    }
    if (self->mShowWait > 0) {
        if (FirstPersonFlag[0]) {
            return;
        }
        if (--self->mShowWait == 0) {
            self->mBody.mObject->mFlags &= ~0x3000;
        }
    } else {
        if (!FirstPersonFlag[0]) {
            return;
        }
        if (++self->mShowWait == 0) {
            self->mBody.mObject->mFlags |= 0x3000;
        }
    }
}

/* Nothing hurts him in the zone "ca_Vert": he gets back what he has just lost. */
static void RappelCheckZone(Rappel* self) {
    s32 i;
    u32* zone;
    u32 name = NameHash("ca_Vert");

    zone = self->mZones;
    for (i = 0; i < self->mZoneCount; i++, zone++) {
        if (*zone == name) {
            RappelSafeFor(self, 0);
            self->mTarget.mDamage->mLife += self->mTarget.mDamage->mForce;
            FORGET_HIT(self->mTarget);
            break;
        }
    }
}

static const u8 sWeakHit1[] = {3, 4, 0, 0};
static const u8 sWeakHit2[] = {6, 1, 7, 2, 0, 0};
static const u8 sHit1[] = {3, 6, 0, 0};
static const u8 sHit2[] = {6, 1, 7, 4, 6, 2, 1, 8, 0, 0};
static const u8 sFall1[] = {3, 1, 0, 0};
static const u8 sFall2[] = {5, 4, 1, 3, 1, 3, 1, 12, 0, 0};
static const u8 sBounce1[] = {3, 6, 0, 0};
static const u8 sBounce2[] = {7, 6, 0, 2, 4, 6, 2, 8, 3, 2, 0, 0};
static const u8 sKick1[] = {0, 1, 3, 1, 0, 0};
static const u8 sKick2[] = {4, 2, 2, 4, 2, 3, 1, 2, 0, 0};
static const u8 sTurn2[] = {4, 3, 0, 0};
static const u8 sLand1[] = {3, 1, 0, 0};
static const u8 sLand2[] = {6, 2, 0, 0};

/* 1: he was hit, and not by the weakest (a guess). */
static s32 RappelCheckHit(Rappel* self) {
    s32 result = 0;
    s32 hit;

    if (RappelFlags(self, kRappelFalls | kRappelIsHit)) {
        return 0;
    }
    hit = self->mTarget.mHit;
    if (RappelFlags(self, kRappelBlinks) && self->mSafe > 0) {
        if (--self->mSafe > 0) {
            if (RappelFlags(self, kRappelFirstPerson)) {
                gCameraFollowed[0].y += self->mSafe * RandomUnsigned(16);
            }
            return 0;
        }
        if (!RappelFlags(self, kRappelFirstPerson)) {
            self->mBody.mObject->mFlags &= ~0x3000;
        }
        RappelNotSafe(self);
    }
    if (!(hit & 1)) {
        return 0;
    }
    if (self->mTarget.mKind == 0x203E0) {
        NewPadVibration(sWeakHit1, 1);
        NewPadVibration(sWeakHit2, 2);
    } else {
        NewPadVibration(sHit1, 1);
        NewPadVibration(sHit2, 2);
        result = 1;
    }
    RappelSetReach(self, 450);
    FORGET_HIT(self->mTarget);
    if (self->mTarget.mDamage->mLife <= 0) {
        RappelSetAct(self, RappelFall);
        gGameStatus |= 0x20000000;
        return result;
    }
    if (RappelFlags(self, kRappelFirstPerson)) {
        RappelSafeAfterHit(self);
        return result;
    }
    if (RappelHasState(self, kRappelOnFloor)) {
        RappelSetAct(self, RappelHitOnFloor);
    } else {
        RappelSetAct(self, RappelHit);
    }
    self->mTarget.mSize.y = 900.0f;
    return result;
}

/* What he touches, and how the rope hangs. */
static void RappelNoteState(Rappel* self) {
    s32 angle, across, down, out, shortAcross, shortDown, shortOut;

    RappelClearState(self, 0x107000);
    if (self->mFloorWait < 0) {
        self->mFloorWait++;
    }
    if ((self->mControl.mOnGround & 1) && self->mFloorWait == 0) {
        RappelSetState(self, kRappelOnFloor);
    }
    if (self->mCeilingWait < 0) {
        self->mCeilingWait++;
    }
    if ((self->mControl.mOnGround & 2) && self->mCeilingWait == 0) {
        RappelSetState(self, kRappelAtCeiling);
    }
    if (self->mWallWait < 0) {
        self->mWallWait++;
    }
    if ((s8)self->mControl.mWallCount != 0 && self->mWallWait == 0) {
        RappelSetState(self, kRappelAtWall);
        if (self->mControl.mPosition.z >= self->mControl.mWalls->z0 && self->mArea.mMin.z < self->mControl.mWalls->z0) {
            RappelSetState(self, kRappelBehind);
        }
    }
    RappelSetState(self, kRappelInArea2);
    RappelSetState(self, kRappelInArea);
    across = *self->mSwings[0].mAt - self->mSwings[0].mMiddle;
    down = self->mArea.mRope.y - self->mControl.mPosition.y;
    angle = YawOf(across, down);
    if (!RappelHasState(self, kRappelAtWall)) {
        RappelClearState(self, kRappelInArea2);
    }
    self->mSwings[0].mAngle = angle;
    self->mSwings[0].mAcross = across;
    self->mSwings[0].mDown = down;
    *self->mSwings[0].mTurn = -angle;
    out = *self->mSwings[1].mAt - self->mSwings[1].mMiddle;
    angle = YawOf(out, down);
    if (!RappelHasState(self, kRappelAtWall)) {
        RappelClearState(self, kRappelInArea);
    }
    self->mSwings[1].mAngle = angle;
    self->mSwings[1].mAcross = out;
    self->mSwings[1].mDown = down;
    *self->mSwings[1].mTurn = angle;
    shortAcross = across >> 2;
    shortDown = down >> 2;
    shortOut = out >> 2;
    self->mLength = (s32)SqrtAbs(shortAcross * shortAcross + shortDown * shortDown + shortOut * shortOut) << 2;
}

static void RappelChangeView(Rappel* self) {
    if (RappelFlags(self, 0x6033)) {
        return;
    }
    if (self->mPad->mButtons & kPadR1) {
        if (FirstPersonFlag[0]) {
            return;
        }
        RappelSetFlags(self, kRappelFirstPerson);
        RappelShowLater(self, -6);
        FirstPersonFlag[0] = 1;
        self->mLook = FirstPersonPitch[0];
        self->mCamera->mIsOn = 1;
        ViewChange(0);
    } else {
        if (!FirstPersonFlag[0]) {
            return;
        }
        RappelClearFlags(self, kRappelFirstPerson);
        RappelShowLater(self, 2);
        FirstPersonFlag[0] = 0;
        self->mCamera->mIsOn = 0;
        ViewChange(0);
    }
}

/* The rope below him ends at y = -13000. */
static void RappelCutRope(Rappel* self) {
    s32 up = 3000.0f - self->mControl.mPosition.y;

    if (up < 0) {
        self->mRope.mLower->mPieceCount = 32;
    } else {
        self->mRope.mLower->mPieceCount = 32 - up / 500;
    }
}

static void RappelSwingFrame(Rappel* self) {
    s32 buttons;

    if (RappelHasState(self, kRappelHolds)) {
        RappelClearState(self, kRappelSettles);
        self->mSettles = 0;
    }
    if (RappelHasState(self, kRappelSettles)) {
        if (--self->mSettles == 0) {
            RappelClearState(self, kRappelSettles);
            RappelSetState(self, kRappelSwings);
            if (self->mSwings[0].mWay != 0) {
                self->mControl.mTurn.y = self->mSwings[0].mWay * -0x600;
            }
        }
    }
    if (RappelHasState(self, kRappelHolds | kRappelSettles)) {
        if (RappelHasState(self, kRappelHolds)) {
            RappelClearState(self, 0xF00);
            self->mSwings[0].mSpeed = 0;
            self->mSwings[0].mWay = 0;
        } else {
            RappelClearState(self, kRappelSwings | kRappelSwingEnds);
            self->mSwings[1].mSpeed = 0;
            self->mSwings[1].mWay = 0;
        }
    } else {
        if (!RappelHasState(self, kRappelSwings)) {
            RappelStartSwing(self);
        }
        if (!RappelHasState(self, kRappelSwingsOut)) {
            RappelStartSwingOut(self);
        }
    }
    if (RappelHasState(self, kRappelSwings | kRappelSwingsOut) && self->mMotion != 5 && self->mMotion != 7 && self->mMotion != 9
        && self->mMotion != 15) {
        RappelPlayMotion(self, 1, 4);
        buttons = self->mPad->mButtons;
        if (buttons & (kPadLeft | kPadRight)) {
            if (buttons & kPadLeft) {
                self->mControl.mTurn.y = 0x600;
            } else {
                self->mControl.mTurn.y = -0x600;
            }
        }
    }
    if (RappelHasState(self, kRappelSwings)) {
        RappelSwing(self, &self->mSwings[0], 0);
    }
    if (RappelHasState(self, kRappelSwingsOut)) {
        RappelSwing(self, &self->mSwings[1], 1);
    }
    if (RappelHasState(self, kRappelSwingEnds)) {
        self->mSwings[0].mWay = 0;
        self->mSwings[0].mSpeed = 0;
        RappelClearState(self, kRappelSwingEnds);
    }
    if (RappelHasState(self, kRappelSwingOutEnds)) {
        self->mSwings[1].mWay = 0;
        self->mSwings[1].mSpeed = 0;
        RappelClearState(self, kRappelSwingOutEnds);
    }
}

static void RappelNothing(void) {
}

/* His grip gets weaker as long as he hangs, and stronger where he stands. Hanging long enough makes it better for good. */
static void RappelHoldOn(Rappel* self) {
    if (self->mAct == RappelOnFloor || self->mAct == RappelWalkFloor || self->mAct == RappelBegin) {
        self->mGrip.mLife++;
    } else {
        self->mGrip.mLife--;
        if (gFrames % 20 == 0) {
            gState->mGripCount++;
            if (gState->mGripCount > 30000) {
                gState->mGripCount = 30000;
            } else if (gState->mGripCount == 200) {
                self->mGripMost = gState->mGripMost[2];
                self->xd06_ = self->xd06_ * gState->mGripMost[2] / gState->mGripMost[1];
                self->mGrip.mFullLife = self->mGripMost;
                strcpy(self->mGrip.mName, "GRIP Lv3");
                fn_7F27E404(&self->mGrip, 0, 0, 0, 90, 90, 92, 150, 150, 152, 255, 0, 0);
            } else if (gState->mGripCount == 100) {
                self->mGripMost = gState->mGripMost[1];
                self->xd06_ = self->xd06_ * gState->mGripMost[1] / gState->mGripMost[0];
                self->mGrip.mFullLife = self->mGripMost;
                strcpy(self->mGrip.mName, "GRIP Lv2");
                fn_7F27E404(&self->mGrip, 0, 0, 0, 191, 102, 0, 220, 227, 100, 255, 0, 0);
            }
        }
    }
    if (self->mGrip.mLife > self->mGrip.mFullLife) {
        self->mGrip.mLife = self->mGrip.mFullLife;
    }
    if (self->mGrip.mLife <= 0) {
        self->mGrip.mLife = 0;
        fn_7F27E648(&self->mGrip);
        if (self->mAct != RappelFall && self->mAct != RappelGone && self->mAct != RappelBounce && self->mAct != RappelLieDead) {
            RappelSetAct(self, RappelFall);
        }
        self->mControl.mFlags &= ~2;
    }
}

static s32 RappelIsOutside(Rappel* self, Vec4* at) {
    if (at->x < self->mArea.mMin.x || at->x > self->mArea.mMax.x) {
        return 1;
    }
    return 0;
}

static s32 RappelPullsUp(Rappel* self) {
    if (RappelHasState(self, kRappelAtCeiling)) {
        return 0;
    }
    return (self->mPad->mButtons & kPadUp) != 0;
}

static s32 RappelLetsDown(Rappel* self) {
    if (RappelHasState(self, kRappelOnFloor)) {
        return 0;
    }
    return (self->mPad->mButtons & kPadDown) != 0;
}

static void RappelSetFlags(Rappel* self, s32 flags) {
    self->mFlags |= flags;
}

static void RappelClearFlags(Rappel* self, s32 flags) {
    self->mFlags &= ~flags;
}

static void RappelSetState(Rappel* self, s32 state) {
    self->mState |= state;
}

static s32 RappelHasState(Rappel* self, s32 state) {
    return (self->mState & state) != 0;
}

static void RappelClearState(Rappel* self, s32 state) {
    self->mState &= ~state;
}

static s32 RappelFlags(Rappel* self, s32 flags) {
    return self->mFlags & flags;
}

static void RappelSetAct(Rappel* self, RappelFunc act) {
    self->mAct = act;
    self->mFrame = 0;
    self->xd06_ = 0;
    self->xd04_ = 0;
}

/* Empty now: how far he stays from the wall (a guess). */
static void RappelSetReach(Rappel* self, s32 reach) {
}

static void RappelShowLater(Rappel* self, s32 frames) {
    self->mShowWait = frames;
}

/* frames: to get there, in fifths */
static void RappelPlayMotion(Rappel* self, s32 motion, s32 frames) {
    if (self->mMotion == motion) {
        return;
    }
    if (self->mMotion == 1 && motion == 15) {
        return;
    }
    if (self->mMotion == 15 && motion == 1) {
        return;
    }
    fn_7F042C94(&self->mBody, 0, motion, 0, -1LL, frames * 5);
    if (frames == 0) {
        self->mBody.mMotion->x24_ = 0;
    }
    self->mMotion = motion;
    self->mBody.mMotion->mFlags &= ~0x200;
    if (self->mBody.mMotion->x5c_ != 0) {
        self->mControl.mTurn.y += self->mBody.mMotion->x5c_;
        self->mControl.mRotation.y = self->mControl.mTurn.y;
    }
    fn_7F110BF4(self->mBody.mMotion, 5.0f);
}

static s32 RappelMotionEnded(Rappel* self) {
    return (self->mBody.mMotion->mLayers->mFlags & 4) != 0;
}

static void RappelMove(Control* control, Body* body) {
    Angles angles;

    control->mStep.x *= 0.5f;
    control->mStep.z *= 0.5f;
    fn_7F023170(control);
    angles = control->mRotation;
    angles.y = 0x800;
    TransformMake(&control->mPosition, &angles);
}

static void RappelPlace(Rappel* self) {
    Angles to;

    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    if (RappelFlags(self, kRappelStands)) {
        to.x = to.z = 0;
        to.y = self->mControl.mTurn.y;
        EaseAnglesBy4(&self->mLean, &to, 3);
        TransformMake(&self->mControl.mPosition, &self->mLean);
    }
}

/* Where the rope is fastened to him: the middle of a part. */
static void RappelRopeEnd(Object* object, Vec4* to) {
    to->x = (object->mParts[6].mModel->mMax.x + object->mParts[6].mModel->mMin.x) / 2.0f;
    to->y = (object->mParts[6].mModel->mMax.y + object->mParts[6].mModel->mMin.y) / 2.0f;
    to->z = (object->mParts[6].mModel->mMax.z + object->mParts[6].mModel->mMin.z) / 2.0f;
    to->w = 1.0f;
    MatrixApply(&object->mParts[6].mMatrix, to, to);
}

static void RappelBeginSwing(Rappel* self) {
    s32 speed;
    s32 side = self->mSide;

    if (side != 0) {
        if (self->mSwings[0].mWay == 0) {
            self->mSwings[0].mWay = side;
        }
        speed = self->mSwings[0].mSpeed + (self->mSwings[0].mWay * side >= 0 ? 0x80 : -0x80);
        if (speed < 0) {
            speed = -speed;
            self->mSwings[0].mWay *= -1;
        }
        if (speed < 0x10) {
            speed = 0x10;
        }
        if (speed > 180) {
            speed = 180;
        }
        RappelSetState(self, kRappelSwings);
        self->mSwings[0].mSpeed = speed;
        self->mSwings[0].mStart = self->mSwings[0].mAngle;
        self->mControl.mTurn.y = side * -0x600;
        self->xd08_ = 0;
    } else if (self->mSwings[0].mAngle != 0) {
        self->mControl.mTurn.y = 0x800;
    }
    RappelSetState(self, kRappelSwingsOut);
    self->mSwings[1].mSpeed = 0x80;
    self->mSwings[1].mWay = 1;
    self->mSwings[1].mStart = self->mSwings[1].mAngle;
    self->mFloorWait = -8;
    if (RappelHasState(self, kRappelAtWall)) {
        self->mWallWait = -8;
    }
    if (RappelHasState(self, kRappelAtCeiling)) {
        self->mCeilingWait = -8;
    }
}

static void RappelStopSwings(Rappel* self) {
    self->mSwings[0].mStart = self->mSwings[1].mStart = 0;
    self->mSwings[0].mSpeed = self->mSwings[0].mWay = self->mSwings[0].mStep = self->mSwings[0].mAngleBefore = 0;
    self->mSwings[1].mSpeed = self->mSwings[1].mWay = self->mSwings[1].mStep = self->mSwings[1].mAngleBefore = 0;
    self->mSwings[0].mSpeedTo = self->mSwings[0].mStartTo = self->mSwings[0].mFrames = 0;
    self->mSwings[1].mSpeedTo = self->mSwings[1].mStartTo = self->mSwings[1].mFrames = 0;
}

static void RappelLeaveFloor(Rappel* self) {
    RappelClearFlags(self, kRappelStands);
    self->mControl.mRotation.z = 0;
    self->mControl.mRotation.x = 0;
    self->mControl.mTurn.y = 0x800;
}

static void RappelLandVibration(void) {
    NewPadVibration(sLand1, 1);
    NewPadVibration(sLand2, 2);
}

static void RappelFindOther(Rappel* self) {
    u16 name;
    s32 i;
    Control** control;
    Control* other;

    if (self->mOther != NULL) {
        return;
    }
    if (self->mOtherName == 0) {
        return;
    }
    name = self->mOtherName;
    control = gControls;
    for (i = gControlCount; i > 0; i--) {
        other = *control++;
        if (other->mName == name) {
            self->mOther = other;
            return;
        }
    }
}

static void RappelReadButtons(Rappel* self) {
    if (self->mPad->mPressed & kPadSquare) {
        self->mKickWait = -8;
    }
    if (self->mKickWait < 0) {
        self->mKickWait++;
    }
    if (!(self->mPad->mButtons & kPadSquare)) {
        RappelClearState(self, kRappelKicked);
    }
    if (!(self->mPad->mButtons & kPadCircle)) {
        RappelClearState(self, kRappelCrouched);
    }
}

static s32 lbl_7F4782FC = -100;                 /* the eye is so far in front of his head's middle */

/* The first view: the directions turn his head and nothing else. */
static void RappelLookAround(Rappel* self) {
    Vec4 at;
    s16 to;
    u16 buttons;
    u8 y;
    s16 pressed;
    Angles* look;
    u8 much;
    s16 released;

    if (!RappelFlags(self, kRappelFirstPerson)) {
        return;
    }
    look = &self->mLook;
    buttons = self->mPad->mButtons;
    y = self->mPad->mLeftY;
    RappelTurnButtons(&buttons);
    RappelTurnStick(&y);
    pressed = self->mPad->mPressed;
    to = 0;
    if (buttons & kPadUp) {
        much = RappelHasState(self, kRappelStick) ? 0x7F - y : 1;
        to -= much * 0x300 / (u8)(RappelHasState(self, kRappelStick) ? 0x7F : 1);
    } else if (buttons & kPadDown) {
        much = RappelHasState(self, kRappelStick) ? y - 0x81 : 1;
        to += much * 0x300 / (u8)(RappelHasState(self, kRappelStick) ? 0x7E : 1);
    }
    EaseAllBy8(look, &to, 1);
    if (buttons & (kPadLeft | kPadRight)) {
        to = look->y;
        if (buttons & kPadLeft) {
            much = RappelHasState(self, kRappelStick) ? 0x7F - self->mPad->mLeftX : 1;
            to += much * 0x30 / (u8)(RappelHasState(self, kRappelStick) ? 0x7F : 1);
        } else {
            much = RappelHasState(self, kRappelStick) ? self->mPad->mLeftX - 0x81 : 1;
            to -= much * 0x30 / (u8)(RappelHasState(self, kRappelStick) ? 0x7E : 1);
        }
        look->y = to & 0xFFF;
    }
    FirstPersonPitch[0] = *look;
    released = self->mPad->mReleased;
    buttons &= 0xFFFF0F1F;
    pressed &= 0xFFFF0F1F;
    released &= 0xFFFF0F1F;
    self->mPad->mPressed = pressed;
    self->mPad->mButtons = buttons;
    self->mPad->mReleased = released;
    at = lbl_7F493220;
    at.z += lbl_7F4782FC;
    MatrixApply(&self->mBody.mObject->mParts[12].mMatrix, &at, &self->mCamera->mEye);
}

static void RappelStartSwing(Rappel* self) {
    if (ABS(self->mSwings[0].mAngle) > 0x20) {
        self->mSwings[0].mWay = self->mSwings[0].mAcross > 0 ? -1 : 1;
        self->mSwings[0].mSpeed = 0x18;
        self->mSwings[0].mStart = self->mSwings[0].mAngle;
        RappelSetState(self, kRappelSwings);
        self->mFloorWait = -8;
        if (RappelHasState(self, kRappelAtCeiling)) {
            self->mCeilingWait = -8;
        }
    }
}

static void RappelStartSwingOut(Rappel* self) {
    if (!RappelHasState(self, kRappelAtWall)) {
        self->mSwings[1].mWay = RappelHasState(self, kRappelInArea) ? 1 : -1;
        self->mSwings[1].mSpeed = 0x30;
        RappelSetState(self, kRappelSwingsOut);
        self->mSwings[1].mStart = self->mSwings[1].mAngle;
        self->mFloorWait = -8;
        self->mWallWait = -8;
        if (RappelHasState(self, kRappelAtCeiling)) {
            self->mCeilingWait = -8;
        }
    }
}

/* One step of a pendulum, as far as nothing is in its way. */
static void RappelSwing(Rappel* self, Swing* swing, s32 isOut) {
    s32 step, before, angle, start, speed, across, up, turn, gravity, length, cosine, square;
    Vec4 at;

    angle = swing->mAngle;
    speed = swing->mSpeed;
    gravity = swing->mGravity;
    length = self->mLength;
    start = swing->mStart;
    cosine = AngleCos(angle);
    square = speed * speed + length * (gravity * 2) * (cosine - AngleCos(start)) / 4096;
    if (square < 0) {
        square = 0;
    }
    step = SqrtAbs(square);
    if (isOut == 0) {
        if (angle * swing->mAngleBefore <= 0 && swing->mAngleBefore != 0) {
            speed = speed * 700 / 1000;
            swing->mSpeedTo = speed;
            swing->mStartTo = start * 850 / 1000;
            swing->mFrames = 8;
        }
        if (swing->mFrames != 0) {
            swing->mSpeed = EaseIn(swing->mSpeed, swing->mSpeedTo, swing->mFrames);
            swing->mStart = EaseIn(swing->mStart, swing->mStartTo, swing->mFrames);
            if (swing->mSpeed < 0x10 && ABS(swing->mStart) < 0x20) {
                RappelSetState(self, kRappelSwingEnds);
                RappelClearState(self, kRappelSwings);
                swing->mFrames = 0;
                return;
            }
            swing->mFrames--;
        }
    } else if (swing->mWay == -1 && RappelHasState(self, kRappelAtWall)) {
        self->mControl.mTurn.y = 0x800;
        RappelSetState(self, kRappelSettles | kRappelSwingOutEnds);
        RappelClearState(self, kRappelSwingsOut);
        self->mSettles = 2;
    }
    step *= swing->mWay;
    across = step * AngleCos(angle) / 4096;
    up = step * AngleSin(angle) / 4096;
    turn = 0;
    if (ABS(across) + ABS(up) < 0x10) {
        turn = 1;
    } else if (isOut == 0 && RappelHasState(self, kRappelAtCeiling)) {
        turn = 2;
    } else {
        at = self->mControl.mPosition;
        at.x += swing->mWay * 450 / 2;
        if (isOut == 0 && RappelIsOutside(self, &at)) {
            turn = 2;
        }
    }
    before = swing->mAngleBefore;
    if (turn != 0) {
        step = ABS(swing->mStep);
        if (turn == 1) {
            if (isOut == 0) {
                swing->mWay = swing->mAcross > 0 ? -1 : 1;
            } else {
                swing->mWay = -1;
            }
        } else if (turn == 2) {
            swing->mWay *= -1;
            swing->mSpeed = speed * 750 / 1000;
            swing->mStart = start * 850 / 1000;
            swing->mAngleBefore = before;
            swing->mStep = -step;
            if (ABS(step) > 0x40) {
                NewPadVibration(sTurn2, 2);
            }
        }
        step *= swing->mWay;
        across = step * AngleCos(before) / 4096;
        up = step * AngleSin(before) / 4096;
    } else {
        swing->mAngleBefore = angle;
        swing->mStep = step;
    }
    if (isOut == 0) {
        self->mControl.mStep.x += across;
    } else {
        self->mControl.mStep.z += across;
    }
    self->mControl.mStep.y += up;
}

static void RappelDrawUpper(Rappel* self) {
    Vec4* point;
    s32 i, k;
    f32 z;

    self->mRope.mUpper->mBuffer ^= 1;
    z = 12500.0f + self->mRope.mUpper->mMatrix.mRow[2].w;
    point = self->mRope.mUpper->mPoints[self->mRope.mUpper->mBuffer];
    for (i = 0; i < 16; i++) {
        for (k = 0; k < 4; k++) {
            point->z = z;
            if (point->z > 0.0f) {
                point->z = 0.0f;
            }
            point++;
        }
    }
    if (RappelHasState(self, kRappelCrouched)) {
        point = self->mRope.mUpper->mPoints[self->mRope.mUpper->mBuffer];
        point[0].z = 0.0f;
        point[1].z = 0.0f;
        point[2].z = 0.0f;
        point[3].z = 0.0f;
        point[4].z = 0.0f;
        point[5].z = 0.0f;
        point[6].z /= 1.5f;
        point[7].z /= 1.5f;
        point[8].z /= 1.5f;
        point[9].z /= 1.5f;
    } else if (!RappelFlags(self, kRappelFirstPerson)) {
        point = self->mRope.mUpper->mPoints[self->mRope.mUpper->mBuffer];
        point[0].z = 0.0f;
        point[1].z = 0.0f;
        point[2].z /= 1.5f;
        point[3].z /= 1.5f;
        point[4].z /= 1.5f;
        point[5].z /= 1.5f;
    }
}

static Mtx sIdentity = {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}};

/* The end below him sways when he moves along the wall, each piece a bit less and later than the one above. */
static void RappelDrawLower(Rappel* self) {
    s32 i, part, dx, k;
    s32* angle = self->mRope.mAngles;
    s32 right, down;
    Vec4* point;
    s32 dy;
    Prim* prim;
    s32 way, sway, z;
    f32 x, y, height;

    self->mRope.mLower->mBuffer ^= 1;
    sway = self->mRope.mSway;
    prim = self->mRope.mLower;
    x = self->mRope.mLower->mMatrix.mRow[0].w;
    y = self->mRope.mLower->mMatrix.mRow[1].w;
    height = self->mRope.mLower->mMatrix.mRow[2].w;
    point = self->mRope.mLower->mPoints[self->mRope.mLower->mBuffer];
    z = -(12500.0f + height);
    if (z < 0) {
        z = 0;
    }
    PSMTXCopy(sIdentity, (f32(*)[4])&prim->mMatrix);
    prim->mMatrix.mRow[0].w = x;
    prim->mMatrix.mRow[1].w = y;
    prim->mMatrix.mRow[2].w = height;
    prim->mMatrix.mRow[3].w = 1.0f;
    way = self->mControl.mPosition.x - self->mPlaceBefore.x;
    if (ABS(way) <= ABS(sway)) {
        way = sway * 80 / 100;
    }
    if (way != 0) {
        self->mRope.mSway = way;
    } else {
        s32 step, most;

        way = self->mRope.mSway;
        if (ABS(way) > 4) {
            most = way > 0 ? 4 : -4;
            step = most;
        } else {
            step = way;
        }
        self->mRope.mSway -= step;
        way = self->mRope.mSway;
    }
    self->mPlaceBefore = self->mControl.mPosition;
    angle[0] = -way;
    part = 96;
    for (i = 31; i > 0; i--) {
        if (i < 8) {
            part = 108;
        }
        angle[i] = part * angle[i - 1] / 100;
    }
    down = -500;
    right = 0;
    point += 2;
    for (k = 0; k < 31; k++) {
        dx = AngleSin(*angle) * 500 / 4096;
        dy = AngleCos(*angle) * 500;
        dy /= 4096;
        point[0].x = point[2].x = dx + right - 34;
        point[0].y = point[2].y = down - dy;
        point[0].z = z;
        point[1].x = point[3].x = dx + right + 34;
        point[1].y = point[3].y = down - dy;
        point[1].z = z;
        point[2].z = z;
        point[3].z = z;
        down -= dy;
        right += dx;
        angle++;
        point += 4;
    }
    dx = AngleSin(*angle) * 500 / 4096;
    dy = AngleCos(*angle) * 500 / 4096;
    point[0].x = dx + right - 34;
    point[0].y = down - dy;
    point[0].z = z;
    point[1].x = dx + right + 34;
    point[1].y = down - dy;
    point[1].z = z;
    if (RappelFlags(self, kRappelFirstPerson)) {
        point = self->mRope.mLower->mPoints[self->mRope.mUpper->mBuffer];
        point[0].z = z;
        point[1].z = z;
        point[2].z = z;
        point[3].z = z;
        point[4].z = z;
        point[5].z = z;
    } else {
        point = self->mRope.mLower->mPoints[self->mRope.mUpper->mBuffer];
        point[0].z = 0.0f;
        point[1].z = 0.0f;
        point[5].z = point[4].z = point[3].z = point[2].z = 2.0f * (z / 3.0f);
    }
}

static void RappelStop(Rappel* self) {
    self->mControl.mStep = lbl_7F493220;
}

/* A foot on the ledge: back to standing on it. */
#define LAND(self)                                          \
    SoundPlayAt(0x7EC, &(self)->mControl.mPosition, 1);     \
    RappelLandVibration();                                  \
    RappelSetAct(self, RappelOnFloor)

static void RappelStand(Rappel* self, s32 frame) {
    s32 buttons;

    if (frame == 0) {
        self->mSide = 0;
        RappelClearState(self, kRappelHolds);
        RappelClearFlags(self, 0xFF);
        RappelPlayMotion(self, 1, 4);
        RappelSetReach(self, 450);
        self->mControl.x40_ = 0;
    }
    if (!RappelHasState(self, kRappelSwings | kRappelSwingsOut)) {
        RappelPlayMotion(self, 1, 4);
        buttons = self->mPad->mButtons;
        if (buttons & kPadLeft) {
            self->mControl.mTurn.y = 0x600;
        } else if (buttons & kPadRight) {
            self->mControl.mTurn.y = -0x600;
        }
    }
    if (RappelHasState(self, kRappelOnFloor)) {
        LAND(self);
        self->mControl.x40_ = 450;
    } else if (RappelCrouches(self)) {
        RappelSetAct(self, RappelCrouchDown);
        self->mControl.x40_ = 450;
    } else if (RappelKicksOff(self)) {
        RappelSetAct(self, RappelKick);
        self->mControl.x40_ = 450;
    }
}

static void RappelWalk(Rappel* self, s32 frame) {
    s32 side = self->mSide;
    Vec4 at;

    if (frame == 0) {
        RappelSetState(self, kRappelHolds);
        RappelClearFlags(self, 0xFF);
        RappelSetFlags(self, 0x10);
        RappelPlayMotion(self, side == 1 ? kMotionWalkRight : kMotionWalkLeft, 4);
        RappelSetReach(self, 450);
    }
    if (RappelKicksOff(self)) {
        RappelSetAct(self, RappelKick);
        return;
    }
    if (!RappelWalks(self)) {
        if (RappelHasState(self, kRappelOnFloor)) {
            LAND(self);
        } else {
            RappelSetAct(self, RappelCrouch);
        }
        return;
    }
    side = self->mSide;
    RappelPlayMotion(self, side == 1 ? kMotionWalkRight : kMotionWalkLeft, 4);
    if (!(self->mPad->mButtons & kPadCircle)) {
        RappelSetAct(self, RappelStand);
        return;
    }
    if (RappelHasState(self, kRappelAtCeiling)) {
        return;
    }
    side *= 64;
    at.x = self->mControl.mPosition.x + side;
    if (!RappelIsOutside(self, &at)) {
        self->mControl.mStep.x += side;
        self->mControl.mStep.z -= lbl_80559698;
        if (self->mPad->mButtons & kPadUp) {
            self->mControl.mStep.y += 12.0f;
        } else if (self->mPad->mButtons & kPadDown) {
            self->mControl.mStep.y -= 12.0f;
        }
    }
}

static void RappelClimb(Rappel* self, s32 frame) {
    s32 way, angle;

    if (frame == 0) {
        RappelSetState(self, kRappelHolds);
        RappelClearFlags(self, 0xFF);
        RappelSetFlags(self, 0x20);
        RappelPlayMotion(self, 16, 4);
        RappelSetReach(self, 450);
    }
    if (RappelKicksOff(self)) {
        RappelSetAct(self, RappelKick);
        return;
    }
    if (RappelWalks(self)) {
        RappelSetAct(self, RappelWalk);
        return;
    }
    if (!RappelPullsUp(self)) {
        RappelSetAct(self, RappelCrouch);
        return;
    }
    if (!(self->mPad->mButtons & kPadCircle)) {
        if (RappelHasState(self, kRappelOnFloor)) {
            LAND(self);
        } else {
            RappelSetAct(self, RappelStand);
        }
        return;
    }
    way = self->mSwings[0].mWay;
    angle = self->mSwings[0].mAngle;
    if (self->mLength > 10000) {
        self->mControl.mStep.x += way * 12 * AngleSin(angle) / 4096;
        self->mControl.mStep.y += AngleCos(angle) * 12 / 4096;
    }
    self->mControl.mStep.z -= lbl_80559698;
}

static void RappelDescend(Rappel* self, s32 frame) {
    s32 way, angle;

    if (frame == 0) {
        RappelSetState(self, kRappelHolds);
        RappelClearFlags(self, 0xFF);
        RappelSetFlags(self, 0x20);
        RappelPlayMotion(self, 17, 4);
        RappelSetReach(self, 450);
    }
    if (RappelKicksOff(self)) {
        RappelSetAct(self, RappelKick);
        return;
    }
    if (RappelWalks(self)) {
        RappelSetAct(self, RappelWalk);
        return;
    }
    if (!RappelLetsDown(self)) {
        if (RappelHasState(self, kRappelOnFloor)) {
            LAND(self);
        } else {
            RappelSetAct(self, RappelCrouch);
        }
        return;
    }
    if (!(self->mPad->mButtons & kPadCircle)) {
        if (RappelKicksOff(self)) {
            self->mTarget.mSize.y = 900.0f;
            RappelSetAct(self, RappelKick);
        } else {
            RappelSetAct(self, RappelStand);
        }
        return;
    }
    way = self->mSwings[0].mWay;
    angle = self->mSwings[0].mAngle / 2;
    self->mControl.mStep.x += way * 12 * AngleSin(angle) / 4096;
    self->mControl.mStep.y -= AngleCos(angle) * 12 / 4096;
    self->mControl.mStep.z -= lbl_80559698;
}

/* Close to the wall, a smaller target, as long as the button is held. */
static void RappelCrouch(Rappel* self, s32 frame) {
    if (frame == 0) {
        RappelPlayMotion(self, 8, 4);
        RappelSetState(self, kRappelHolds);
        self->xd00_ = 0;
        self->mSide = 0;
        self->mTarget.mSize.y = 200.0f;
        self->mControl.mTurn.y = 0x800;
        self->xd04_ = 4;
        RappelSetReach(self, 450);
    }
    if (RappelKicksOff(self)) {
        self->mTarget.mSize.y = 900.0f;
        RappelClearState(self, kRappelCrouched);
        RappelSetAct(self, RappelKick);
        return;
    }
    if (RappelPullsUp(self)) {
        self->mTarget.mSize.y = 900.0f;
        RappelSetAct(self, RappelClimb);
        return;
    }
    if (RappelLetsDown(self)) {
        self->mTarget.mSize.y = 900.0f;
        RappelSetAct(self, RappelDescend);
        return;
    }
    if (RappelWalks(self)) {
        self->mTarget.mSize.y = 900.0f;
        RappelSetAct(self, RappelWalk);
        return;
    }
    if (!(self->mPad->mButtons & kPadCircle)) {
        self->mWallWait = -4;
        self->xd06_ = 1;
    }
    if (self->xd06_ == 1) {
        if (--self->xd04_ == 0) {
            self->mTarget.mSize.y = 900.0f;
            if (RappelHasState(self, kRappelOnFloor)) {
                LAND(self);
            } else {
                RappelSetAct(self, RappelStand);
            }
        }
    }
    self->mControl.mStep.z -= lbl_80559698;
}

static void RappelCrouchDown(Rappel* self, s32 frame) {
    if (frame == 0) {
        RappelSetState(self, kRappelHolds);
        RappelClearFlags(self, 0xFF);
        RappelSetFlags(self, kRappelCrouches);
        RappelPlayMotion(self, 7, 4);
        self->xd00_ = 0;
        self->mSide = 0;
        self->mTarget.mSize.y = 200.0f;
        self->mControl.mTurn.y = 0x800;
        RappelSetReach(self, 450);
    }
    if (frame < 4) {
        self->xd04_++;
        self->mControl.mStep.y += 80.0f;
    }
    if (self->mBody.mMotion->mLayers->mFlags & 4) {
        RappelSetAct(self, RappelCrouch);
        return;
    }
    if (!(self->mPad->mButtons & kPadCircle)) {
        self->mWallWait = -4;
        if (self->xd04_ > 4) {
            self->xd04_ = 4;
        }
        self->xd06_ = 1;
    }
    if (self->xd06_ == 1) {
        self->mControl.mStep.y -= 80.0f;
        if (--self->xd04_ == 0) {
            self->mTarget.mSize.y = 900.0f;
            if (RappelHasState(self, kRappelOnFloor)) {
                LAND(self);
            } else {
                RappelSetAct(self, RappelStand);
            }
        }
    }
    self->mControl.mStep.z -= lbl_80559698;
}

static void RappelOnFloor(Rappel* self, s32 frame) {
    if (frame == 0) {
        RappelSetState(self, kRappelHolds);
        self->mLean = self->mControl.mRotation;
        RappelClearFlags(self, 0xFF);
        RappelSetFlags(self, kRappelStands);
        RappelClearState(self, 0xF00);
        RappelStopSwings(self);
        RappelPlayMotion(self, 11, 4);
        RappelSetReach(self, 0);
    }
    if (RappelCrouches(self)) {
        RappelLeaveFloor(self);
        SoundPlayAt(0x897, &self->mControl.mPosition, 1);
        RappelSetAct(self, RappelCrouchDown);
        return;
    }
    if (RappelKicksOff(self)) {
        RappelLeaveFloor(self);
        RappelSetAct(self, RappelKick);
        return;
    }
    if (RappelWalksOnFloor(self)) {
        RappelSetAct(self, RappelWalkFloor);
        return;
    }
    self->mControl.mStep.y -= 128.0f;
}

static void RappelKick(Rappel* self, s32 frame) {
    s32 by, way, angle;
    s32 time, pushed;

    if (frame == 0) {
        RappelClearState(self, kRappelHolds);
        RappelClearFlags(self, 0xFF);
        RappelPlayMotion(self, 5, 4);
        self->mFloorWait = -8;
        self->mWallWait = -8;
        self->mCeilingWait = -8;
        self->xd0c_ = 0;
        RappelSetReach(self, 450);
        self->mPushTime = 0;
        self->mPushed = 0;
        NewPadVibration(sKick1, 1);
        NewPadVibration(sKick2, 2);
        if (self->mSnow > 0) {
            SHAKE_SNOW_OFF(4, 20);
            self->mSnow--;
        }
        self->mSnowTime = 0;
    }
    if (frame == 1) {
        RappelBeginSwing(self);
        SoundPlayAt(0x833, &self->mControl.mPosition, 1);
        SoundPlayAt(0x7EC, &self->mControl.mPosition, 1);
    }
    if (frame == 16 && self->mSafe == 0) {
        RappelNotSafe(self);
    }
    if (RappelMotionEnded(self) && self->mMotion == 5) {
        RappelPlayMotion(self, 1, 4);
    }
    if (frame != 0 && RappelHasState(self, kRappelOnFloor)) {
        SoundPlayAt(0x7EC, &self->mControl.mPosition, 1);
        SoundPlay(0, 0x3F, 0x80);
        RappelLandVibration();
        RappelSetAct(self, RappelOnFloor);
        return;
    }
    if (RappelCrouches(self)) {
        RappelSetAct(self, RappelCrouchDown);
        return;
    }
    if (frame < 4) {
        return;
    }
    time = self->mPushTime;
    pushed = self->mPushed;
    if (self->mPushTime > 0) {
        self->mPushTime++;
    }
    if (time < 32) {
        if ((self->mPad->mButtons & kPadDown) && pushed >= 0) {
            if (time == 0) {
                SoundPlayAt(0x7F1, &self->mControl.mPosition, 1);
                self->mPushTime = 1;
                self->mPushed = 1;
            }
            self->xd04_ += 4;
            if (self->xd04_ > 42) {
                self->xd04_ = 42;
            }
        } else {
            self->xd04_ -= 4;
            if (self->xd04_ < 0) {
                self->xd04_ = 0;
            }
        }
        if ((self->mPad->mButtons & kPadUp) && pushed <= 0) {
            if (time == 0) {
                SoundPlayAt(0x7F1, &self->mControl.mPosition, 1);
                self->mPushTime = 1;
                self->mPushed = -1;
            }
            self->xd06_ += 4;
            if (self->xd06_ > 24) {
                self->xd06_ = 24;
            }
        } else {
            self->xd06_ -= 4;
            if (self->xd06_ < 0) {
                self->xd06_ = 0;
            }
        }
    } else {
        self->xd04_ -= 4;
        if (self->xd04_ < 0) {
            self->xd04_ = 0;
        }
        self->xd06_ -= 4;
        if (self->xd06_ < 0) {
            self->xd06_ = 0;
        }
    }
    way = self->mSwings[0].mWay;
    by = self->xd04_ - self->xd06_;
    angle = self->mSwings[0].mAngle / 2;
    self->mControl.mStep.x += way * by * AngleSin(angle) / 4096;
    self->mControl.mStep.y -= by * AngleCos(angle) / 4096;
    if (frame > 56) {
        self->mPushTime = 0;
        self->mPushed = 0;
        RappelSetAct(self, RappelStand);
    }
}

static void RappelWalkFloor(Rappel* self, s32 frame) {
    Vec4 at;

    if (frame % 150 == 0) {
        if (self->mSnow > 0) {
            SHAKE_SNOW_OFF(4, 40);
            self->mSnow--;
        }
        self->mSnowTime = 0;
    }
    if (frame == 0) {
        RappelSetState(self, kRappelHolds);
        RappelClearFlags(self, 0xFF);
        RappelSetFlags(self, kRappelStands);
        RappelPlayMotion(self, 12, 4);
        if (self->mSide == 1) {
            self->mControl.mTurn.y = 0x400;
        } else {
            self->mControl.mTurn.y = -0x400;
        }
        RappelSetReach(self, 0);
    }
    if (RappelKicksOff(self)) {
        RappelLeaveFloor(self);
        RappelSetAct(self, RappelKick);
        return;
    }
    if (RappelStopsWalking(self)) {
        RappelSetAct(self, RappelOnFloor);
        return;
    }
    if (RappelCrouches(self)) {
        RappelLeaveFloor(self);
        SoundPlayAt(0x897, &self->mControl.mPosition, 1);
        RappelSetAct(self, RappelCrouchDown);
        return;
    }
    self->mControl.mStep.y -= 128.0f;
    at.x = self->mControl.mPosition.x + self->mSide * 80;
    if (!RappelIsOutside(self, &at)) {
        self->mControl.mStep.x += self->mSide * 80;
    }
}

/* The scene he comes in with: he lets himself down to the first ledge, the camera moves away. */
static void RappelBegin(Rappel* self, s32 frame) {
    Angles angles;

    if (frame == 0) {
        RappelSetState(self, kRappelHolds);
        PadOff(0);
        fn_7F02D178(0);
        angles.x = -680;
        angles.y = 0x800;
        angles.z = 0;
        CameraSetAngles(self->mCamera, &angles);
        CameraSetDistance(self->mCamera, 2300);
        RappelSetFlags(self, kRappelBegins);
        RappelPlayMotion(self, 17, 4);
        self->xd06_ = 2300;
        RappelSafeFor(self, 0);
        SpeechClear();
        SpeechAddLater(self->mVoices[1], 4);
        self->mRope.mUpper->mPriority = 500;
        self->mRope.mLower->mPriority = 500;
    }
    SpeechUpdate();
    switch (self->xd04_) {
    case 0:
        if (self->xd06_ < 16000) {
            self->xd06_ += 96;
            CameraSetDistance(self->mCamera, self->xd06_);
        }
        if (RappelHasState(self, kRappelOnFloor)) {
            self->mRope.mUpper->mPriority = 1500;
            self->mRope.mLower->mPriority = 1500;
            RappelLandVibration();
            SoundPlayAt(0x7EC, &self->mControl.mPosition, 1);
            RappelPlayMotion(self, 11, 4);
            self->xd04_++;
            self->xd06_ = 0;
            RappelSetReach(self, 0);
        }
        self->mControl.mStep.y -= 12.0f;
        break;
    case 1:
        if (++self->xd06_ == 120) {
            ScriptCall(self->mScripts[0], NULL);
            self->xd04_++;
        }
        break;
    case 2:
        if (++self->xd06_ == 380) {
            ScriptCall(self->mScripts[1], NULL);
        }
        if (self->xd06_ == 200) {
            SpeechAddVoice(self->mVoices[3]);
        }
        if (self->xd06_ >= 560) {
            ScriptCall(self->mScripts[2], NULL);
            PadOn(0);
            RappelSetAct(self, RappelOnFloor);
            fn_7F02D178(1);
            RappelNotSafe(self);
        }
        break;
    }
}

static void RappelFall(Rappel* self, s32 frame) {
    Message message;
    s16 snow;

    if (frame == 0) {
        lbl_805596AC = -30000;
        RappelSetState(self, kRappelHolds);
        self->mControl.mFlags |= 0x10;
        self->mControl.mFlags |= 1;
        RappelClearFlags(self, 0xFF);
        if (!RappelFlags(self, kRappelFalls)) {
            NewPadVibration(sFall1, 1);
            NewPadVibration(sFall2, 2);
        }
        RappelSetFlags(self, kRappelFalls);
        self->mTarget.mFlags = 0;
        RappelPlayMotion(self, 10, 4);
        if (FirstPersonFlag[0]) {
            RappelClearFlags(self, kRappelFirstPerson);
            RappelShowLater(self, 4);
            FirstPersonFlag[0] = 0;
            self->mCamera->mIsOn = 0;
            ViewChange(0);
        }
        if (self->mOtherName != 0) {
            message.mTo = self->mOtherName;
            message.mWords = lbl_805596A0;
            message.mWords[0] = 0x983F;
            message.mWords[1] = 0;
            message.mWordCount = 2;
            MessageSend(&message);
        }
        snow = self->mSnow * 4;
        if (snow > 0) {
            SHAKE_SNOW_OFF(snow, 70);
            self->mSnow = 0;
        }
        self->mSnowTime = 0;
        RappelSetReach(self, 450);
    }
    if (!RappelIsOutside(self, &self->mControl.mPosition)) {
        self->mSide = EaseBy8(self->mSide, 0);
        self->mControl.mStep.x = self->mSide;
    }
    if (self->mControl.mOnGround & 1) {
        self->mControl.mStep.y = 0.0f;
        RappelSetAct(self, RappelBounce);
        return;
    }
    if (self->mControl.mPosition.y <= lbl_805596AC) {
        RappelSetAct(self, RappelGone);
        return;
    }
    if (self->mControl.mPosition.y > lbl_805596AC) {
        self->mControl.mTurn.x += 0x40;
        self->mControl.mTurn.y += 0x40;
        self->mControl.mTurn.z += 0x40;
        self->mControl.mStep.y -= frame * 6 + 0x80;
        if (self->mControl.mStep.y < -972.0f) {
            self->mControl.mStep.y = -972.0f;
        }
    }
    self->mControl.mStep.y *= 0.5f;
}

static void RappelHitOnFloor(Rappel* self, s32 frame) {
    if (frame == 0) {
        RappelClearState(self, kRappelKicked | kRappelCrouched);
        RappelSetState(self, kRappelHolds);
        SoundPlayAt(0x19, &self->mControl.mPosition, 1);
        RappelSetFlags(self, kRappelIsHit);
        RappelPlayMotion(self, 9, 4);
        self->mControl.mTurn.y = 0x800;
        RappelSafeFor(self, 0);
        if (self->mSnow > 0) {
            SHAKE_SNOW_OFF(4, 30);
            self->mSnow--;
        }
        self->mSnowTime = 0;
        RappelSetReach(self, 0);
    }
    if (self->mBody.mMotion->mLayers->mFlags & 4) {
        RappelSafeAfterHit(self);
        RappelClearFlags(self, kRappelIsHit);
        RappelSetAct(self, RappelOnFloor);
    }
    self->mControl.mStep.y -= 128.0f;
}

static void RappelHit(Rappel* self, s32 frame) {
    if (frame == 0) {
        RappelClearState(self, kRappelKicked | kRappelCrouched);
        RappelClearState(self, kRappelHolds);
        SoundPlayAt(0x19, &self->mControl.mPosition, 1);
        RappelSetFlags(self, kRappelIsHit);
        RappelPlayMotion(self, 9, 4);
        self->mControl.mTurn.y = 0x800;
        RappelSafeFor(self, 0);
        if (self->mSnow > 0) {
            SHAKE_SNOW_OFF(4, 30);
            self->mSnow--;
        }
        self->mSnowTime = 0;
        RappelSetReach(self, 450);
        self->mControl.x40_ = 0;
    }
    if (RappelHasState(self, kRappelOnFloor) && self->xd04_ == 0) {
        self->xd04_ = 1;
    }
    if (self->xd04_ == 1) {
        RappelSetState(self, kRappelHolds);
        self->mControl.mStep.y -= 128.0f;
        self->xd04_ = 2;
    }
    if (RappelHasState(self, kRappelOnFloor)) {
        RappelSafeAfterHit(self);
        RappelClearFlags(self, kRappelIsHit);
        LAND(self);
        self->mControl.x40_ = 450;
    } else if (RappelCrouches(self)) {
        RappelSafeAfterHit(self);
        RappelClearFlags(self, kRappelIsHit);
        SoundPlayAt(0x897, &self->mControl.mPosition, 1);
        RappelSetAct(self, RappelCrouchDown);
        self->mControl.x40_ = 450;
    } else if (RappelKicksOff(self)) {
        RappelSafeAfterHit(self);
        RappelClearFlags(self, kRappelIsHit);
        RappelSetAct(self, RappelKick);
        self->mControl.x40_ = 450;
    } else if (self->mBody.mMotion->mLayers->mFlags & 4) {
        RappelSafeAfterHit(self);
        RappelClearFlags(self, kRappelIsHit);
        RappelSetAct(self, RappelStand);
        self->mControl.x40_ = 450;
    }
}

/* Dead, he falls onto a ledge and off it, or onto the ground. */
static void RappelBounce(Rappel* self, s32 frame) {
    if (frame == 0) {
        RappelPlayMotion(self, 13, 4);
        RappelSetReach(self, 450);
        if (self->mControl.mPosition.y < -6000.0f) {
            SoundPlayAt(0x7ED, &self->mControl.mPosition, 1);
        } else {
            SoundPlayAt(0x7EB, &self->mControl.mPosition, 1);
        }
        NewPadVibration(sBounce1, 1);
        NewPadVibration(sBounce2, 2);
        RappelSetState(self, kRappelDropped);
    }
    if (self->mControl.mPosition.y > -14000.0f) {
        self->mControl.mStep.z = 48.0f;
    } else {
        self->mControl.mStep.z = 0.0f;
    }
    if (frame < 10) {
        self->mControl.mStep.y = -32.0f;
    } else {
        self->mControl.mStep.y = -128.0f;
    }
    if (!(self->mControl.mOnGround & 1)) {
        self->mControl.mTurn.x = -0x400;
    }
    if (self->mBody.mHeight < -self->mControl.mStep.y) {
        self->mControl.mStep.y = -(self->mBody.mHeight - 8.0f);
    }
    if (self->mControl.mPosition.y < -6000.0f) {
        RappelSetAct(self, RappelLieDead);
    } else if (frame > 16) {
        RappelClearState(self, kRappelDropped);
        RappelSetAct(self, RappelFall);
    }
    self->mControl.mStep.y *= 0.5f;
}

static void RappelLieDead(Rappel* self, s32 frame) {
    if (frame == 0) {
        RappelSetState(self, kRappelDropped);
        self->mControl.mTurn.z = 0;
        self->mControl.mTurn.x = 0;
        gState->mLife = 0;
        RappelPlayMotion(self, 14, 4);
        RappelSetReach(self, 450);
    }
    if (frame > 96) {
        PlayEnd(self);
    } else if (frame > 8) {
        gSnakePosition = self->mControl.mPosition;
    }
}

static void RappelGone(Rappel* self, s32 frame) {
    if (frame == 0) {
        self->mBody.mObject->mFlags |= 0x3000;
        PlayEnd(self);
        RappelSetReach(self, 450);
    }
}

static void RappelFrame(Rappel* self) {
    RappelFunc act;

    RappelStop(self);
    RappelFindOther(self);
    RappelNoteOther(self);
    RappelMoveCamera(self);
    RappelTurnCamera(self);
    RappelNoteStick(self);
    RappelShowBody(self);
    RappelCheckZone(self);
    RappelCheckHit(self);
    RappelNoteState(self);
    RappelChangeView(self);
    RappelCutRope(self);
    RappelReadButtons(self);
    RappelLookAround(self);
    act = self->mAct;
    act(self, self->mFrame++);
    RappelDrawUpper(self);
    RappelDrawLower(self);
    RappelSwingFrame(self);
    lbl_805596B0 = RappelFlags(self, kRappelOtherNear) != 0;
    RappelNothing();
    RappelHoldOn(self);
}
