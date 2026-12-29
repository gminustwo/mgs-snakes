#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/BubbleStreams.h"
#include "Game/Control.h"
#include "Game/FoamPatches.h"
#include "Game/Ground.h"
#include "Game/HitEffects.h"
#include "Game/Map.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"
#include "Game/TrailRipples.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A thing that floats on the water, a crate by its size (a guess): it bobs up and down and rocks, turns when it is shot, with bubbles and
 * foam, and drifts away from Snake when he pushes it. Only the first one made can't be pushed; the others take four walls along. */

enum {
    kCrates = 4,
    kCrateWalls = 4,
    kCrateBubbles = 9,
    kCrateHalf = 500,               /* from the middle to its walls */
    kCrateApart = 1400              /* they don't come closer to each other */
};

#define PI 3.1415927f

typedef struct FloatingCrate {
    Actor mActor;                   /* 0x000 */
    Control mControl;               /* 0x030 */
    u8 x110_[0xB0];
    Body mBody;                     /* 0x1C0 */
    Lighting mLighting;             /* 0x1EC */
    void* mWalls[kCrateWalls];      /* 0x26C  not of the first crate */
    s32 x27c_;
    Target mTarget;                 /* 0x280  what can be shot */
    TargetDamage mDamage;           /* 0x340 */
    Target mNear;                   /* 0x360  the same box, bigger */
    Vec4 mSize;                     /* 0x420  half of it */
    Vec4 mWay;                      /* 0x430  where it is turned to; x and z */
    Vec4 mRippleOffset;             /* 0x440 */
    Vec4* mBubbles;                 /* 0x450  places */
    Vec4* mBubbleWays;              /* 0x454 */
    f32* mBubbleSpeeds;             /* 0x458 */
    s16* mBubbleFrames;             /* 0x45C  0: free */
    f32 mTiltMost;                  /* 0x460  it rocks between these */
    f32 mTiltLeast;                 /* 0x464 */
    f32 mTop;                       /* 0x468  and bobs between these */
    f32 mBottom;                    /* 0x46C */
    s32 mModel;                     /* 0x470 */
    s32 mIsTurning;                 /* 0x474  after a hit, until it is where mTurn is */
    s32 mTurnWait;                  /* 0x478  frames at the top and the bottom */
    s32 mRippleWait;                /* 0x47C  -1: the ripples are there */
    s32 mName;                      /* 0x480 */
    s32 mFoamTime;                  /* 0x484  frames since the last foam, 0: new foam may come */
    s32 mIsTouched;                 /* 0x488  pushed in this frame */
    s32 mIsDrifting;                /* 0x48C */
    s32 mDriftTime;                 /* 0x490 */
    s32 mDriftStep;                 /* 0x494  less every 16 frames */
    s32 mWasTouched;                /* 0x498  in the frame before */
    s32 mNumber;                    /* 0x49C */
    s32 mBumpTime;                  /* 0x4A0  since the sound of two crates that meet */
    s32 mPushTime;                  /* 0x4A4  since the sound of a push */
    s32 mHitKind;                   /* 0x4A8  for HitEffect */
    s32 x4ac_;
} FloatingCrate;
CHECK_OFFSETOF(FloatingCrate, mTarget, 0x280);
CHECK_OFFSETOF(FloatingCrate, mBubbles, 0x450);
CHECK_SIZEOF(FloatingCrate, 0x4B0);

static s32 sCrateCount;
static Control* sCrates[kCrates];

void FloatingCratesForget(void) {
    s32 i;

    sCrateCount = 0;
    for (i = 0; i < kCrates; i++) {
        sCrates[i] = NULL;
    }
}

static s32 CrateFreeBubble(FloatingCrate* self) {
    s16* frames = self->mBubbleFrames;
    s32 i;

    for (i = 0; i < kCrateBubbles; i++) {
        if (*frames == 0) {
            return i;
        }
        frames++;
    }
    return -1;
}

static void CrateMoveBubbles(FloatingCrate* self, s32 lift) {
    s32 i;
    Vec4* place = self->mBubbles;
    Vec4* way = self->mBubbleWays;
    f32* speed = self->mBubbleSpeeds;
    s16* frames = self->mBubbleFrames;

    for (i = 0; i < kCrateBubbles; i++) {
        if (*frames > 0) {
            Vec4 step;

            PSVEC4Scale(way, &step, *speed);
            PSVEC4Add(place, &step, place);
            way->y += lift;
            VecNormalize(way, way);
            (*frames)--;
        }
        place++;
        way++;
        speed++;
        frames++;
    }
}

static s32 RandomAround(s32 range) {
    return ((range * 2 - 1) & Random()) - range;
}

static s32 RandomBelow(s32 count) {
    return (count - 1) & Random();
}

/* The water goes around a corner: which limits count depends on where it is. */
static void CratePush(FloatingCrate* self, s32 step) {
    s32 isFree = 1;
    f32 x, z;
    f32 atX, atZ;
    s32 i;

    atX = self->mControl.mPosition.x;
    atZ = self->mControl.mPosition.z;
    x = atX + (atX >= gSnakePosition.x ? step : -step);
    z = atZ + (atZ >= gSnakePosition.z ? step : -step);
    for (i = 1; i < sCrateCount; i++) {
        if (self->mNumber != i) {
            if (__abs((s32)(x - sCrates[i]->mPosition.x)) < kCrateApart && __abs((s32)(z - sCrates[i]->mPosition.z)) < kCrateApart) {
                isFree = 0;
                break;
            }
        }
    }
    if (isFree) {
        if (atX < -2100.0f) {
            if (x < -6000.0f) {
                x = -6000.0f;
            }
            if (z <= 3400.0f) {
                z = 3400.0f;
            } else if (z > 4400.0f) {
                z = 4400.0f;
            }
        } else if (atX < -1600.0f) {
            if (atZ < 3400.0f) {
                if (x < -2100.0f) {
                    x = -2100.0f;
                }
                if (z <= -3800.0f) {
                    z = -3800.0f;
                }
            } else {
                if (z <= 3400.0f) {
                    z = 3400.0f;
                } else if (z > 4400.0f) {
                    z = 4400.0f;
                }
            }
        } else if (x <= 2200.0f) {
            if (atZ < -3800.0f) {
                if (x < -1600.0f) {
                    x = -1600.0f;
                }
                if (z <= -5800.0f) {
                    z = -5800.0f;
                }
            } else {
                if (z <= -5800.0f) {
                    z = -5800.0f;
                } else if (z > 4400.0f) {
                    z = 4400.0f;
                }
            }
        } else {
            if (atZ < 550.0f) {
                if (x > 2200.0f) {
                    x = 2200.0f;
                }
                if (z < -5800.0f) {
                    z = -5800.0f;
                }
            } else {
                if (x > 6800.0f) {
                    x = 6800.0f;
                }
                if (z <= 550.0f) {
                    z = 550.0f;
                } else if (z > 4400.0f) {
                    z = 4400.0f;
                }
            }
        }
        if (x != self->mControl.mPosition.x || z != self->mControl.mPosition.z) {
            if (self->mNumber != 0) {
                s32 ends[2][4];

                ends[0][0] = (s32)x + kCrateHalf;
                ends[0][1] = (s32)self->mControl.mPosition.y - 1000;
                ends[0][2] = (s32)z + kCrateHalf;
                ends[0][3] = 1000;
                ends[1][0] = (s32)x - kCrateHalf;
                ends[1][1] = (s32)self->mControl.mPosition.y - 1000;
                ends[1][2] = (s32)z + kCrateHalf;
                ends[1][3] = 1000;
                fn_7F10BB20(self->mWalls[0], ends[0], ends[1]);
                ends[0][2] = (s32)z - kCrateHalf;
                ends[1][2] = (s32)z - kCrateHalf;
                fn_7F10BB20(self->mWalls[1], ends[0], ends[1]);
                ends[0][0] = (s32)x - kCrateHalf;
                ends[0][2] = (s32)z + kCrateHalf;
                fn_7F10BB20(self->mWalls[2], ends[0], ends[1]);
                ends[0][0] = (s32)x + kCrateHalf;
                ends[1][0] = (s32)x + kCrateHalf;
                fn_7F10BB20(self->mWalls[3], ends[0], ends[1]);
            }
            self->mControl.mPosition.x = x;
            self->mControl.mPosition.z = z;
        }
    } else if (self->mBumpTime == 0) {
        SoundPlayAt(0x880, &self->mControl.mPosition, 1);
        self->mBumpTime++;
    }
}

static void CrateHit(Target* attack, Target* target, void* data) {
    FloatingCrate* self = data;
    s32 isHit = 0;
    s32 i;

    if ((target->mHit & 1) != 0 && (attack->mFlags & 1) != 0 && (attack->mKind & 0x000800000004801CULL) != 0) {
        Matrix at;
        Vec4 places[3];
        Vec4 direction, way;
        f32 dx, dz, bx, bz;

        PSVECSubtract(&gChannels[kChannelMain].mCamera.mRow[3], &target->x80_, &direction);
        direction.y += 10000.0f;
        VecNormalize(&direction, &direction);
        PSVECSubtract(&target->x80_, &attack->mPosition, &way);
        if (PSVECSquareMag(&way) != 0.0f) {
            fn_7F22F07C(&at, &way, &target->x80_);
            HitEffect(self->mHitKind, &at, &direction);
        }
        dx = 720.0f * self->mWay.x;
        dz = 720.0f * self->mWay.z;
        bx = -390.0f * self->mWay.x;
        bz = -390.0f * self->mWay.z;
        places[0].x = dx + self->mControl.mPosition.x;
        places[0].y = self->mControl.mPosition.y - 250.0f;
        places[0].z = dz + self->mControl.mPosition.z;
        places[1].x = bx + self->mControl.mPosition.x;
        places[1].y = self->mControl.mPosition.y - 680.0f;
        places[1].z = bz + self->mControl.mPosition.z;
        places[2].x = -dx + self->mControl.mPosition.x;
        places[2].y = self->mControl.mPosition.y - 40.0f;
        places[2].z = -dz + self->mControl.mPosition.z;
        for (i = 0; i < 3; i++) {
            s32 slot = CrateFreeBubble(self);

            if (slot >= 0) {
                self->mBubbles[slot] = places[i];
                self->mBubbles[slot].w = 1.0f;
                self->mBubbleWays[slot].x = 0.002f * (self->mBubbles[slot].x - places[i].x);
                self->mBubbleWays[slot].y = 2.0f;
                self->mBubbleWays[slot].z = 0.002f * (self->mBubbles[slot].z - places[i].z);
                self->mBubbleWays[slot].w = 1.0f;
                VecNormalize(&self->mBubbleWays[slot], &self->mBubbleWays[slot]);
                self->mBubbleSpeeds[slot] = rand() % 11 + 20;
                self->mBubbleFrames[slot] = rand() % 11 + 94;
            }
        }
        isHit = 1;
    }
    if (attack->mKind == 0x4000000000ULL && self->mNumber != 0) {
        CratePush(self, 6);
        if (self->mWasTouched == 0 && self->mPushTime == 0) {
            SoundPlayAt(0x87F, &self->mControl.mPosition, 1);
            self->mPushTime++;
        }
        self->mIsTouched = 1;
        isHit = 1;
    }
    if (isHit && self->mFoamTime == 0) {
        Vec4 at = self->mControl.mPosition;

        at.y = lbl_80556DEC;
        NewFoamPatches(&at, 500.0f, 60, 3, 5, 6, 400.0f, 4000.0f);
        self->mFoamTime++;
    }
}

static void CrateUpdate(FloatingCrate* self) {
    Target* target = &self->mTarget;
    Control* control = &self->mControl;

    if (self->mIsTouched) {
        self->mIsDrifting = 1;
        self->mDriftTime = 1;
        self->mDriftStep = 5;
        self->mWasTouched = 1;
    } else {
        self->mWasTouched = 0;
        if (self->mIsDrifting) {
            if (self->mDriftStep >= 1) {
                CratePush(self, self->mDriftStep);
                if ((self->mDriftTime & 0xF) == 0) {
                    self->mDriftStep--;
                }
                self->mDriftTime++;
            } else {
                self->mIsDrifting = 0;
            }
        }
    }
    if (((target->mHit & 1) != 0 || self->mIsTouched) && !self->mIsTurning) {
        s32 range = 128;

        self->mIsTurning = 1;
        if (self->mIsTouched) {
            range = 196;
        }
        control->mTurn.y += RandomAround(range);
        if (RandomBelow(2) != 0) {
            control->mTurn.z += RandomAround(64) - 16;
        } else {
            control->mTurn.z += RandomAround(range) + 32;
        }
        if (RandomBelow(2) != 0) {
            control->mTurn.x += RandomAround(range) - 48;
        } else {
            control->mTurn.x += RandomAround(164) + 72;
        }
    }
    if (self->mIsTurning) {
        if (control->mRotation.x == control->mTurn.x && control->mRotation.y == control->mTurn.y &&
            control->mRotation.z == control->mTurn.z) {
            self->mIsTurning = 0;
            if (control->mTurn.z < 0) {
                if (control->mRotation.z <= self->mTiltLeast) {
                    control->mTurn.z = self->mTiltMost;
                } else {
                    control->mTurn.z = self->mTiltLeast;
                }
            } else {
                if (control->mRotation.z >= self->mTiltMost) {
                    control->mTurn.z = self->mTiltLeast;
                } else {
                    control->mTurn.z = self->mTiltMost;
                }
            }
        }
    } else {
        if (control->mRotation.z == self->mTiltMost) {
            control->mTurn.z = self->mTiltLeast;
        } else if (control->mRotation.z == self->mTiltLeast) {
            control->mTurn.z = self->mTiltMost;
        }
    }
    if (control->mPosition.y >= self->mTop) {
        if (control->mStep.y >= 0.0f) {
            if (self->mTurnWait > 0) {
                control->mStep.y = 0.0f;
                self->mTurnWait--;
            } else {
                control->mStep.y = -1.0f;
                self->mTurnWait = 4;
            }
        }
    } else if (control->mPosition.y <= self->mBottom) {
        if (control->mStep.y <= 0.0f) {
            if (self->mTurnWait > 0) {
                control->mStep.y = 0.0f;
                self->mTurnWait--;
            } else {
                control->mStep.y = 1.0f;
                self->mTurnWait = 4;
            }
        }
    } else if (control->mPosition.y > self->mBottom + 10.0f && control->mPosition.y < self->mTop - 10.0f) {
        if (control->mStep.y == -1.0f) {
            control->mStep.y = -2.0f;
        } else if (control->mStep.y == 1.0f) {
            control->mStep.y = 2.0f;
        }
    } else {
        if (control->mStep.y == -2.0f) {
            control->mStep.y = -1.0f;
        } else if (control->mStep.y == 2.0f) {
            control->mStep.y = 1.0f;
        }
    }
    if (self->mBody.mObject != NULL) {
        LightsAt(&control->mPosition, &self->mLighting, &self->mBody.mObject->mLights);
        fn_7F023170(control);
        fn_7F0427FC(&self->mBody);
    }
    target->mHit &= ~1LL;
    TargetSetMatrix(target, &self->mBody.mObject->mMatrix, gCurrentMap);
    TargetSetMatrix(&self->mNear, &self->mBody.mObject->mMatrix, gCurrentMap);
    self->mWay.x = cosf(PI * control->mRotation.y / 2048.0f);
    self->mWay.z = sinf(PI * control->mRotation.y / 2048.0f);
    self->mRippleOffset.x = 240.0f * self->mWay.x;
    self->mRippleOffset.z = -240.0f * self->mWay.z;
    CrateMoveBubbles(self, 0);
    if (self->mRippleWait > 0) {
        self->mRippleWait--;
    } else if (self->mRippleWait == 0) {
        ActorLink(self, NewTrailRipples(self->mName, self->mName, 108, 108, 400.0f, 8000.0f, 500.0f, 500.0f, &self->mRippleOffset, 3));
        self->mRippleWait = -1;
    }
    if (self->mFoamTime > 0 && self->mFoamTime < 60) {
        self->mFoamTime++;
    } else {
        self->mFoamTime = 0;
    }
    self->mIsTouched = 0;
    if (self->mBumpTime > 0 && self->mBumpTime < 90) {
        self->mBumpTime++;
    } else {
        self->mBumpTime = 0;
    }
    if (self->mPushTime > 0 && self->mPushTime < 60) {
        self->mPushTime++;
    } else {
        self->mPushTime = 0;
    }
}

static void CrateEnd(FloatingCrate* self) {
    s32 i;

    if (self->mBody.mObject != NULL) {
        fn_7F023E10(&self->mControl);
        fn_7F042AAC(&self->mBody);
    }
    if (self->mBubbles != NULL) {
        GV_FreeMemory(self->mBubbles);
    }
    if (self->mBubbleWays != NULL) {
        GV_FreeMemory(self->mBubbleWays);
    }
    if (self->mBubbleSpeeds != NULL) {
        GV_FreeMemory(self->mBubbleSpeeds);
    }
    if (self->mBubbleFrames != NULL) {
        GV_FreeMemory(self->mBubbleFrames);
    }
    if (self->mNumber != 0) {
        for (i = 0; i < kCrateWalls; i++) {
            if (self->mWalls[i] != NULL) {
                fn_7F10C3F0(self->mWalls[i]);
            }
        }
    }
}

static void CrateMakeTargets(FloatingCrate* self, s32 map) {
    Vec4 end, middle, size;

    end.x = self->mBody.mObject->mModel->mMax.x;
    end.y = self->mBody.mObject->mModel->mMax.y;
    end.z = self->mBody.mObject->mModel->mMax.z;
    end.w = 1.0f;
    self->mSize.x = self->mBody.mObject->mModel->mMin.x;
    self->mSize.y = self->mBody.mObject->mModel->mMin.y;
    self->mSize.z = self->mBody.mObject->mModel->mMin.z;
    self->mSize.w = 1.0f;
    middle.x = self->mBody.mObject->mModel->mMin.x;
    middle.y = self->mBody.mObject->mModel->mMin.y;
    middle.z = self->mBody.mObject->mModel->mMin.z;
    middle.w = 1.0f;
    PSVEC4Subtract(&end, &self->mSize, &self->mSize);
    PSVEC4Scale(&self->mSize, &self->mSize, 0.5f);
    PSVEC4Add(&middle, &end, &middle);
    PSVEC4Scale(&middle, &middle, 0.5f);
    TargetInit(&self->mTarget, 0x4011, map, 7, &self->mSize, &middle);
    TargetSetDamage(&self->mTarget, &self->mDamage, 1, gState->mLife, 0, 0, &lbl_7F493220);
    TargetAdd(&self->mTarget);
    TargetSetFunc(&self->mTarget, CrateHit, self);
    TargetSetName(&self->mTarget, 0x96EA3E);
    size.x = self->mSize.x + 375.0f;
    size.y = self->mSize.y + 375.0f;
    size.z = self->mSize.z + 375.0f;
    TargetInit(&self->mNear, 0x4014, map, 3, &size, &middle);
    TargetAdd(&self->mNear);
    TargetSetFunc(&self->mNear, CrateHit, self);
    TargetSetName(&self->mNear, 0x96EA3E);
}

static s32 CrateInit(FloatingCrate* self, s32 name, s32 map) {
    s32 ends[2][4];
    s32 values[4];
    Control* control;
    Body* body;

    self->mName = name;
    self->mNumber = sCrateCount;
    sCrates[sCrateCount] = &self->mControl;
    sCrateCount++;
    control = &self->mControl;
    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    fn_7F023F7C(control, -1, -2, -1);
    control->mFlags &= ~3;
    control->x30_ = -1;
    values[3] = 1;
    if (ScriptFind('p') != NULL) {
        ScriptNextVector(values);
        IntsToVec4(values, &control->mPosition);
    }
    self->mTop = control->mPosition.y + 40.0f;
    self->mBottom = control->mPosition.y - 40.0f;
    self->mTurnWait = 4;
    control->mRotation.y = ScriptNumber('r', 0) + 256.0f * Random01();
    control->mTurn = control->mRotation;
    control->mStep.y = 2.0f;
    self->mTiltMost = 325.0f;
    self->mTiltLeast = 275.0f;
    control->mRotation.z = 300;
    control->mTurn.z = self->mTiltMost;
    if (ScriptFind('m') == NULL) {
        return -1;
    }
    self->mModel = ScriptNextNumber();
    self->mHitKind = ScriptNumber('N', 0);
    body = &self->mBody;
    fn_7F04272C(body, self->mModel, 2);
    fn_7F042B20(body, &self->mLighting);
    CrateMakeTargets(self, map);
    self->mIsTurning = 0;
    self->mRippleOffset.x = 240.0f * cosf(PI * control->mRotation.y / 2048.0f);
    self->mRippleOffset.y = 0.0f;
    self->mRippleOffset.z = -240.0f * sinf(PI * control->mRotation.y / 2048.0f);
    self->mRippleOffset.w = 0.0f;
    ActorLink(self, NewTrailRipples(name, name, 108, 108, 400.0f, 8000.0f, 500.0f, 500.0f, &self->mRippleOffset, 3));
    self->mRippleWait = 20;
    if ((self->mBubbles = GV_AllocMemory(kCrateBubbles * sizeof(Vec4))) == NULL) {
        return -1;
    }
    MemClear(self->mBubbles, kCrateBubbles * sizeof(Vec4));
    if ((self->mBubbleWays = GV_AllocMemory(kCrateBubbles * sizeof(Vec4))) == NULL) {
        return -1;
    }
    MemClear(self->mBubbleWays, kCrateBubbles * sizeof(Vec4));
    if ((self->mBubbleSpeeds = GV_AllocMemory(kCrateBubbles * sizeof(f32))) == NULL) {
        return -1;
    }
    MemClear(self->mBubbleSpeeds, kCrateBubbles * sizeof(f32));
    if ((self->mBubbleFrames = GV_AllocMemory(kCrateBubbles * sizeof(s16))) == NULL) {
        return -1;
    }
    MemClear(self->mBubbleFrames, kCrateBubbles * sizeof(s16));
    ActorLink(self, NewBubbleStreams(name, self->mBubbles, self->mBubbleFrames, kCrateBubbles, 0, 3, 4));
    if (self->mNumber != 0) {
        s32 bit = MapBit(MapNumber(MapsGrounds(map)));

        ends[0][0] = (s32)self->mControl.mPosition.x + kCrateHalf;
        ends[0][1] = (s32)self->mControl.mPosition.y - 1000;
        ends[0][2] = (s32)self->mControl.mPosition.z + kCrateHalf;
        ends[0][3] = 1000;
        ends[1][0] = (s32)self->mControl.mPosition.x - kCrateHalf;
        ends[1][1] = (s32)self->mControl.mPosition.y - 1000;
        ends[1][2] = (s32)self->mControl.mPosition.z + kCrateHalf;
        ends[1][3] = 1000;
        self->mWalls[0] = fn_7F10C1C8(bit, ends[0], ends[1], 0x27C40);
        ends[0][2] = (s32)self->mControl.mPosition.z - kCrateHalf;
        ends[1][2] = (s32)self->mControl.mPosition.z - kCrateHalf;
        self->mWalls[1] = fn_7F10C1C8(bit, ends[0], ends[1], 0x27C40);
        ends[0][0] = (s32)self->mControl.mPosition.x - kCrateHalf;
        ends[0][2] = (s32)self->mControl.mPosition.z + kCrateHalf;
        self->mWalls[2] = fn_7F10C1C8(bit, ends[0], ends[1], 0x27C40);
        ends[0][0] = (s32)self->mControl.mPosition.x + kCrateHalf;
        ends[1][0] = (s32)self->mControl.mPosition.x + kCrateHalf;
        self->mWalls[3] = fn_7F10C1C8(bit, ends[0], ends[1], 0x27C40);
    }
    return 0;
}

void* NewFloatingCrate(s32 name, s32 map) {
    FloatingCrate* self = ActorNew(6, 0x2000, sizeof(FloatingCrate), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CrateUpdate, (ActorFunc)CrateEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (CrateInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
