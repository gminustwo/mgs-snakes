#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/Control.h"
#include "Game/MantisOrbit.h"
#include "Game/MantisThing.h"
#include "Game/SoundPlace.h"
#include "Sdk/MTX.h"

/* One thing of Psycho Mantis's room (Game/MantisThing.h) that trembles, rises, circles around Snake turning about itself and goes back to
 * where it stood. A body in the room holds its arms up meanwhile (a guess, from the bones). */

enum { kTrembles = 0, kRises = 1, kComes = 2, kOrbits = 3, kGoesBack = 4, kIsBack = 5 };     /* MantisOrbit.mState */

enum { kThingUp = kThingKeepsLife | kThingStands | kThingFlies | 8 };

typedef struct MantisOrbit {
    ActorListEnd mActor;            /* 0x00  an actor's first fields */
    ThingInfo* mThing;              /* 0x20 */
    s32 mState;                     /* 0x24 */
    s32 mTime;                      /* 0x28  frames in the state */
    s32 mBackStep;                  /* 0x2C  1: over its place, it comes down */
    s32 mBackTime;                  /* 0x30 */
    s32 mBackCount;                 /* 0x34 */
    s32 mFrames;                    /* 0x38 */
    f32 mRadius;                    /* 0x3C */
    u8 x40_[4];
    Vec4 mPlace;                    /* 0x44  on the circle */
    s32 mShrinks;                   /* 0x54  1: the circle gets smaller */
    Vec4 mMiddle;                   /* 0x58  follows Snake */
    Angles mAngles;                 /* 0x68  y: where on the circle */
} MantisOrbit;
CHECK_OFFSETOF(MantisOrbit, mPlace, 0x44);
CHECK_OFFSETOF(MantisOrbit, mMiddle, 0x58);
CHECK_SIZEOF(MantisOrbit, 0x70);

extern Body* sMovingBody;           /* 80557950  Game/MantisThing.c */

s32 gMantisOrbit;                   /* 1: it is there; below 0: it shall end */
static s32 sStateTime;              /* 80558E2C  frames since the last state, over all turns of the circle */

static void OrbitRaiseArms(Body* body) {
    Angles left = {0, 0, 0x39C, 1};
    Angles right = {0, 0, -0x39C, 1};

    BodyTurnBone(body, &left, 7);
    BodyTurnBone(body, &right, 3);
}

static void OrbitLowerArms(Body* body) {
    Angles none = {0, 0, 0, 1};

    BodyTurnBone(body, &none, 7);
    BodyTurnBone(body, &none, 3);
}

/* It trembles where it stands. 1: long enough */
static s32 OrbitTremble(ThingInfo* thing, s32 time) {
    thing->mControl->mPosition = thing->mStart;
    if (time == 96) {
        thing->mControl->mStep = lbl_7F493220;
        return 1;
    }
    if (time == 0) {
        SoundPlaySpaced(0x840, &thing->mControl->mPosition, 1, 24);
    }
    thing->mControl->mStep.x = RandomSigned(16);
    thing->mControl->mStep.y = RandomSigned(16);
    thing->mControl->mStep.z = RandomSigned(16);
    return 0;
}

static s32 OrbitRise(ThingInfo* thing, s32 time, f32 y) {
    if (time == 0) {
        SoundPlayAt(0x841, &thing->mControl->mPosition, 1);
    }
    thing->mControl->mPosition.y = EaseFBy8(thing->mControl->mPosition.y, y);
    if (fn_7F030A40(thing->mControl->mPosition.y - y) <= 60.0) {
        return 1;
    }
    return 0;
}

/* Sixteen frames in which it swings over its place. */
static s32 OrbitSettle(MantisOrbit* self, ThingInfo* thing, s32 time) {
    s32 at = self->mBackTime % 16;
    s32 before, now;

    if (++self->mBackTime == 16) {
        thing->mControl->mStep.y = 0.0f;
        thing->mControl->mTurn = thing->mStartRotation;
        return 1;
    }
    before = AngleCos((at - 1) * 256);
    now = -AngleCos(at * 256);
    thing->mControl->mStep.y = (now + before) * 224 / 4096;
    if (thing->mControl->mTurn.x > 0) {
        thing->mControl->mTurn.x -= 0x80;
    }
    return 0;
}

/* at the height it has */
static s32 OrbitGoTo(ThingInfo* thing, Vec4* to) {
    f32 y = thing->mControl->mPosition.y;

    EaseFAllBy8(&thing->mControl->mPosition, to, 3);
    thing->mControl->mPosition.y = y;
    if (fn_7F030A40(thing->mControl->mPosition.x - to->x) <= 500.0 && fn_7F030A40(thing->mControl->mPosition.z - to->z) <= 500.0) {
        return 1;
    }
    return 0;
}

static void OrbitPlace(MantisOrbit* self) {
    Matrix before;
    Vec4 to;
    Vec4 out;
    Vec4 way;
    Vec4 middle = {-763.0f, 0.0f, 0.0f, 0.0f};              /* of the room (a guess) */

    TransformGet(&before);
    VecSubtract(&gSnakePosition, &middle, &way);
    if (VecLength(&way) <= 2000.0f) {
        to = middle;
    } else {
        VecSetLength(&way, &way, 0.0f, 2000.0f);
        to = way;
    }
    EaseFAllBy(&self->mMiddle, &to, 3, 32.0f);
    out.x = 0.0f;
    out.y = 0.0f;
    out.z = self->mRadius;
    TransformMake(&self->mMiddle, &self->mAngles);
    TransformDirections(&out, &out, 1);
    PSVEC4Add(&self->mMiddle, &out, &self->mPlace);
    TransformSet(&before);
}

static s32 OrbitCircle(MantisOrbit* self, ThingInfo* thing, s32 time) {
    Vec4 way;
    f32 distance;

    VecSubtract(&gSnakePosition, &thing->mControl->mPosition, &way);
    way.y = 0.0f;
    distance = VecLength(&way);
    if (distance > 2500.0f) {
        if (thing->mControl->mPosition.y < 2200.0f) {
            thing->mControl->mPosition.y += 30.0f;
        }
    } else {
        if (thing->mControl->mPosition.y > 1900.0f) {
            thing->mControl->mPosition.y -= 30.0f;
        }
    }
    if (lbl_805577B8 % 2 == 0) {
        self->mAngles.y += 0x20;
        if (distance > 2500.0f) {
            thing->mControl->mTurn.y -= 0x60;
        } else {
            thing->mControl->mTurn.y -= 0x80;
        }
    } else {
        self->mAngles.y -= 0x20;
        if (distance > 2500.0f) {
            thing->mControl->mTurn.y -= 0x60;
        } else {
            thing->mControl->mTurn.y -= 0x80;
        }
    }
    self->mAngles.y &= 0xFFF;
    thing->mControl->mTurn.y &= 0xFFF;
    switch (self->mShrinks) {
    case 0:
        self->mRadius += 14.0f;
        if (self->mRadius > 3000.0f) {
            self->mShrinks = 1;
        }
        break;
    case 1:
        self->mRadius -= 14.0f;
        if (self->mRadius < 1000.0f) {
            self->mShrinks = 0;
        }
        break;
    }
    OrbitPlace(self);
    thing->mControl->mPosition.x = self->mPlace.x;
    thing->mControl->mPosition.z = self->mPlace.z;
    if (time == 16) {
        SoundPlayAt(0x86A, &thing->mControl->mPosition, 1);
        SoundPlaySpaced(0x6C9, &thing->mControl->mPosition, 1, 15);
        return 1;
    }
    return 0;
}

static s32 OrbitGoBack(MantisOrbit* self, ThingInfo* thing, s32 time) {
    Vec4 way;
    s32 distance;

    VecSubtract(&thing->mStart, &thing->mControl->mPosition, &way);
    way.y = 0.0f;
    distance = VecLength(&way);
    VecSetLength(&way, &thing->mControl->mStep, distance, 64.0f);
#ifndef __MWERKS__
    thing->mControl->mStep.w = __builtin_inff();    /* it is never set: in the game a place in the code (OrbitLowerArms left it), times 64 */
#endif
    if (time == 0) {
        self->mBackStep = 0;
    }
    if (thing->mControl->mPosition.y < 2000.0f) {
        thing->mControl->mPosition.y += 30.0f;
    }
    thing->mControl->mTurn.y += 0x20;
    if (thing->mControl->mTurn.y > 0x1000) {
        thing->mControl->mTurn.y -= 0x1000;
    }
    switch (self->mBackStep) {
    case 0:
        if (time % 32 == 0 && distance >= 64) {
            SoundPlayAt(0x86A, &thing->mControl->mPosition, 1);
            SoundPlaySpaced(0x6C9, &thing->mControl->mPosition, 1, 15);
        }
        if (distance < 64) {
            thing->mControl->mStep = lbl_7F493220;
            thing->mControl->mPosition = thing->mStart;
            self->mBackStep++;
            self->mBackTime = 0;
        }
        break;
    case 1:
        if (OrbitSettle(self, thing, time)) {
            SoundPlaySpaced(0x840, &thing->mControl->mPosition, 1, 24);
            thing->mControl->mPosition = thing->mStart;
            return 1;
        }
        break;
    }
    return 0;
}

static void OrbitUpdate(MantisOrbit* self) {
    ThingInfo* thing;
    s32 time, state;

    if (gMantisOrbit < 0) {
        ActorEnd(self);
        return;
    }
    sStateTime++;
    time = self->mTime;
    state = self->mState;
    thing = self->mThing;
    self->mTime++;
    switch (state) {
    case kTrembles:
        if (thing->mWasHit) {
            thing->mControl->mStep = lbl_7F493220;
            self->mState = kGoesBack;
            self->mTime = 0;
            sStateTime = 0;
        } else if (OrbitTremble(thing, time)) {
            self->mState++;
            self->mTime = 0;
            sStateTime = 0;
        }
        break;
    case kRises:
        if (thing->mWasHit) {
            thing->mControl->mStep = lbl_7F493220;
            self->mState = kGoesBack;
            self->mTime = 0;
            sStateTime = 0;
        } else if (OrbitRise(thing, time, 2000.0f)) {
            self->mState++;
            self->mTime = 0;
            sStateTime = 0;
        }
        break;
    case kComes:
        OrbitRaiseArms(sMovingBody);
        if (thing->mWasHit) {
            thing->mControl->mStep = lbl_7F493220;
            self->mState = kGoesBack;
            self->mTime = 0;
            sStateTime = 0;
        } else {
            OrbitPlace(self);
            if (OrbitGoTo(thing, &self->mPlace)) {
                self->mState++;
                self->mTime = 0;
                sStateTime = 0;
            }
        }
        break;
    case kOrbits:
        OrbitRaiseArms(sMovingBody);
        if (thing->mWasHit) {
            self->mState = kGoesBack;
            self->mTime = 0;
            sStateTime = 0;
        } else if (OrbitCircle(self, thing, time)) {
            self->mState++;
            self->mTime = 0;
            if (sStateTime <= 840) {
                self->mState = kOrbits;
            } else {
                sStateTime = 0;
            }
        }
        break;
    case kGoesBack:
        OrbitLowerArms(sMovingBody);
        if (OrbitGoBack(self, thing, time)) {
            self->mState++;
            self->mTime = 0;
            self->mBackCount++;
        }
        break;
    case kIsBack:
    default:
        ActorEnd(self);
        break;
    }
    self->mFrames++;
}

static void OrbitEnd(MantisOrbit* self) {
    ThingInfo* thing;

    OrbitLowerArms(sMovingBody);
    thing = self->mThing;
    if (thing->mControl != NULL) {
        thing->mFlags &= ~kThingUp;
        thing->mControl->mStep = lbl_7F493220;
        thing->mControl->mPosition = thing->mStart;
        thing->mControl->mTurn = thing->mStartRotation;
        thing->mWasHit = 0;
        self->mFrames = 0;
    }
    gMantisOrbit = 0;
}

static s32 OrbitInit(MantisOrbit* self) {
    ThingInfo* thing = ThingFind(0x4AC258);

    if (thing == NULL) {
        return -1;
    }
    thing->mFlags &= ~kThingIsPushed;
    thing->mFlags |= kThingUp;
    self->mThing = thing;
    self->mState = kTrembles;
    self->mShrinks = 0;
    self->mTime = 0;
    self->mMiddle.x = -763.0f;
    self->mMiddle.y = 0.0f;
    self->mMiddle.z = 0.0f;
    thing->mWasHit = 0;
    SoundPlaySpaced(0x6CB, &thing->mControl->mPosition, 1, 15);
    self->mBackCount = 0;
    self->mFrames = 0;
    gMantisOrbit = 1;
    return 0;
}

void* NewMantisOrbit(void) {
    MantisOrbit* self;

    if (gMantisOrbit > 0) {
        return NULL;
    }
    self = ActorNew(8, 0x2000, sizeof(MantisOrbit), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)OrbitUpdate, (ActorFunc)OrbitEnd);
        if (OrbitInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
