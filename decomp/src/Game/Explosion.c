#include "Game/Explosion.h"
#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/BlastSmoke.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Map.h"
#include "Game/Status.h"
#include "Game/ThrownSmoke.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* An explosion's smoke: blown away from walls and the ground, spurts of it afterwards, the shaken picture and pad. */

#define SPURTS 4
#define PI 3.1415937f

typedef struct Explosion {
    Actor mActor;                   /* 0x00 */
    s32 mIsQuiet;                   /* 0x30  not counted, and nothing shakes; always 0 */
    s32 mKind;                      /* 0x34  0: only smoke that shoots out, 1: and puffs, from 2 on spurts, 4: a big one */
    s32 mLife;                      /* 0x38 */
    s32 mWait;                      /* 0x3C  until the next spurt */
    s32 mSpurts;                    /* 0x40 */
    s32 mMotorFrames;               /* 0x44 */
    s32 mMotor2Frames;              /* 0x48 */
    s32 mNumber;                    /* 0x4C */
    Vec4 mPosition;                 /* 0x50 */
} Explosion;
CHECK_SIZEOF(Explosion, 0x60);

static s32 sCount;                  /* 8057EFE0  explosions there are */
static s32 sPause;                  /* 8057EFE4  no new ones for so many frames; nobody in this file sets it */
static s32 sPauseNumber;            /* 8057EFE8  the one that counts sPause down */

f32 fn_7F2050F8(const Vec4* at, f32 strength) {
    Vec4 way;
    f32 part;

    PSVEC4Subtract(at, &gChannels[kChannelMain].mCamera.mRow[3], &way);
    part = VecLength(&way);
    if (part > 20000.0f) {
        return 0.0f;
    }
    if (part < 3000.0f) {
        part = 1.0f;
    } else if (part > 9000.0f) {
        part = 0.3f;
    } else {
        part = 1.0f + -0.7f * (part - 3000.0f) / 6000.0f;
    }
    part *= strength;
    return part;
}

void ExplosionUpdate(Explosion* self) {
    if (sPauseNumber == self->mNumber && sPause > 0) {
        sPause--;
    }
    if (!GameStatus(0x10000000)) {
        if (self->mMotorFrames > 0) {
            self->mMotorFrames--;
            PadMotorSet(0, Random() & 1);
        }
        if (self->mMotor2Frames > 0) {
            f32 part;
            u32 strength;

            self->mMotor2Frames--;
            part = fn_7F2050F8(&self->mPosition, 1.0f);
            strength = (Random() & 0xF) + 0xF0;
            PadMotor2Set(0, strength * part);
        }
    }
    if (self->mSpurts < SPURTS && self->mKind > 1 && self->mWait-- < 0) {
        Vec4 way;
        Angles turn;

        self->mWait = Random() & 7;
        self->mSpurts++;
        way.x = 0.0f;
        way.y = 0.5f * (250.0f * Random01()) + 125.0f;
        way.z = 0.0f;
        turn.x = Random() & 0x7FF;
        turn.y = Random() & 0xFFF;
        turn.z = 0;
        TransformMake(&lbl_7F493220, &turn);
        TransformDirections(&way, &way, 1);
        if (self->mKind == 4) {
            NewSmokeSpurtSized(&self->mPosition, &way, 60, 6.0f);
        } else {
            NewSmokeSpurt(&self->mPosition, &way, 40);
        }
    }
    self->mLife--;
    if (self->mLife < -1) {
        ActorEnd(self);
    }
}

void ExplosionEnd(Explosion* self) {
    if (!self->mIsQuiet && --sCount <= 0) {
        sCount = 0;
    }
}

s32 ExplosionInit(Explosion* self, const Vec4* at, s32 kind) {
    u32 grounds;
    s32 isNear;
    f32 pitch;
    f32 yaw;
    ControlWall walls[2];
    Vec4 away;
    f32 heights[2];
    s32 flags[2];
    Angles turn;

    self->mSpurts = 0;
    self->mKind = kind;
    self->mWait = 0;
    self->mPosition = *at;
    grounds = MapsGrounds(gTextureSet);
    isNear = fn_7F1081A8(grounds, (Vec4*)at, 2000, 15, 0, 2000);
    turn.y = 0;
    turn.z = 0;
    pitch = 0.0f;
    if (isNear) {
        fn_7F108634(walls, flags);
        fn_7F108740(&away);
        yaw = Atan2F(away.x, away.z);
        turn.y = (s32)(0.5f + 2048.0f * yaw / PI) & 0xFFF;
        pitch = PI / 2.0f;
        if (fn_7F106A30(grounds, (Vec4*)at, 15, 0) & 1) {
            f32 height;

            fn_7F106FC0(heights);
            height = at->y - heights[0];
            if (height > 0.0f) {
                pitch += asinf(height / 64000.0f);
            }
        }
    }
    turn.x = (s32)(0.5f + 1024.0f * pitch / PI) & 0xFFF;
    self->mLife = 64;
    if (!self->mIsQuiet && !GameStatus(0x78000000)) {
        if (!SnakeStatus(3, 0)) {
            fn_7F1C7B2C(0, 0x200, 10, at);
        } else {
            fn_7F1C7B2C(0, 0x20, 10, at);
        }
    }
    NewBlastSmoke((Vec4*)at, &turn);
    if (self->mKind > 0) {
        if (self->mKind == 4) {
            NewThrownSmokeSized((Vec4*)at, &turn, 15);
        } else {
            NewThrownSmoke((Vec4*)at, &turn);
        }
    }
    if (!self->mIsQuiet) {
        self->mNumber = ++sCount;
        if (sCount < 3) {
            self->mMotorFrames = 15;
            self->mMotor2Frames = 30;
        } else {
            self->mMotorFrames = 4;
            self->mMotor2Frames = 4;
        }
    }
    return 0;
}

void* fn_7F205744(const Vec4* at, s32 kind) {
    Explosion* self;

    if (sPause > 0) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(Explosion), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ExplosionUpdate, (ActorFunc)ExplosionEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mIsQuiet = 0;
        if (ExplosionInit(self, at, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
