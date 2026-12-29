#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Transform.h"
#include "Game/Cartridges.h"
#include "Game/DemoGun.h"
#include "Game/GunShots.h"
#include "Game/LaunchedRocket.h"
#include "Game/Scene.h"
#include "Game/SmokeStrip.h"
#include "Game/StingerMissile.h"
#include "Game/StingerSight.h"
#include "Game/TwinGunShot.h"

/* The guns of the cutscenes' figures: messages have them fire, with everything that belongs to it, and smoke afterwards. */

typedef struct DemoGun {
    Actor mActor;                   /* 0x00 */
    s32 mNumber;                    /* 0x30 */
    s32 mKind;                      /* 0x34  sFire's */
    Matrix mMatrix;                 /* 0x38  where the smoke is */
    Matrix* mPart;                  /* 0x78  what holds it */
    s32 x7c_;
    SceneListed mListed;            /* 0x80  mAt: what it shoots at */
} DemoGun;
CHECK_SIZEOF(DemoGun, 0xA0);

enum {                              /* a shot's flags */
    kGunCartridge = 1,
    kGunBullet1 = 2,                /* a bullet with the flag 1, */
    kGunBullet2 = 4,                /* and one with 2 */
    kGunLight = 8,
    kGunSparks = 0x10,
    kGunLeft = 0x20,
    kGunTold = 0x40                 /* its children are told of it; no message sets it */
};

typedef void (*GunFireFunc)(DemoGun* self, s32 kind, s32 flags);
typedef void (*GunSmokeFunc)(Matrix* matrix, s32 kind, s32 isOther, s32 frames, s32 speed, s32 width);

enum { kGuns = 26 };

/* From here a bullet starts, seen from the hand. */
static Vec4 sMuzzles[kGuns] = {
    {17.5f, -420.0f, 79.5f, 1.0f},
    {17.5f, -270.5f, 70.5f, 1.0f},
    {17.5f, -274.0f, 78.7f, 1.0f},
    {17.5f, -461.0f, 78.7f, 1.0f},
    {20.5f, -233.5f, 54.5f, 1.0f},
    {18.0f, -273.5f, 60.0f, 1.0f},
    {22.5f, -322.0f, 68.0f, 1.0f},
    {19.5f, -527.5f, 85.5f, 1.0f},
    {19.5f, -774.0f, 77.0f, 1.0f},
    {19.5f, -726.0f, 74.0f, 1.0f},
    {19.5f, -726.0f, 74.0f, 1.0f},
    {20.0f, -654.0f, 92.0f, 1.0f},
    {17.5f, -395.0f, 57.5f, 1.0f},
    {17.5f, -641.0f, 112.7f, 1.0f},
    {20.0f, -511.0f, 44.0f, 1.0f},
    {21.0f, -1080.0f, 99.0f, 1.0f},
    {20.0f, -654.0f, 92.0f, 1.0f},
    {20.0f, -557.0f, 99.0f, 1.0f},
    {5.0f, -690.0f, 79.0f, 1.0f},
    {5.0f, -670.0f, 24.0f, 1.0f},
    {20.0f, -670.0f, 82.0f, 1.0f},
    {20.0f, -653.0f, 27.0f, 1.0f},
    {20.0f, -675.0f, 80.0f, 1.0f},
    {17.5f, -954.0f, 89.7f, 1.0f},
    {17.0f, -321.0f, 60.0f, 1.0f},
    {0.0f, 0.0f, 0.0f, 1.0f},
};

/* The other places for smoke: mostly where the cartridges come out (a guess). */
static Vec4 sSmokes[kGuns] = {
    {17.5f, -138.0f, 72.0f, 1.0f},
    {17.5f, -130.0f, 70.5f, 1.0f},
    {17.5f, -102.0f, 78.7f, 1.0f},
    {17.5f, -102.0f, 78.7f, 1.0f},
    {20.5f, -120.0f, 54.5f, 1.0f},
    {17.5f, -270.5f, 70.5f, 1.0f},
    {22.5f, -144.0f, 68.0f, 1.0f},
    {20.0f, 33.0f, 102.5f, 1.0f},
    {0.0f, -241.0f, 77.0f, 1.0f},
    {20.0f, -242.0f, 85.0f, 1.0f},
    {20.0f, -242.0f, 85.0f, 1.0f},
    {20.0f, -654.0f, 92.0f, 1.0f},
    {17.5f, -395.0f, 57.5f, 1.0f},
    {17.5f, -641.0f, 112.7f, 1.0f},
    {20.0f, -204.0f, 44.0f, 1.0f},
    {0.0f, 0.0f, 0.0f, 1.0f},
    {4.0f, -205.0f, 92.0f, 1.0f},
    {20.0f, -557.0f, 99.0f, 1.0f},
    {5.0f, -690.0f, 79.0f, 1.0f},
    {5.0f, -670.0f, 24.0f, 1.0f},
    {20.0f, -670.0f, 82.0f, 1.0f},
    {20.0f, -653.0f, 27.0f, 1.0f},
    {20.0f, -675.0f, 80.0f, 1.0f},
    {17.5f, -954.0f, 89.7f, 1.0f},
    {17.0f, -321.0f, 60.0f, 1.0f},
    {0.0f, 0.0f, 0.0f, 1.0f},
};

static void GunSmoke(Matrix* matrix, s32 kind, s32 isOther, s32 frames, s32 speed, s32 width) {
    Vec4* at = &sMuzzles[kind];

    if (isOther != 0) {
        at = &sSmokes[kind];
    }
    fn_7F21DAD0(matrix, at, frames, speed, width);
}

/* Turns a matrix so that its -y points to what is shot at. */
static void GunAim(DemoGun* self, Matrix* matrix) {
    Matrix to;

    PSMTX44Copy(&kIdentity, &to);
    to.mRow[3] = matrix->mRow[3];
    PSVEC4Subtract(&to.mRow[3], &self->mListed.mAt, &to.mRow[1]);
    VecNormalize(&to.mRow[1], &to.mRow[1]);
    PSMTX44Copy(&to, matrix);
}

/* The same with its -x. */
static void GunAimTwin(DemoGun* self, Matrix* matrix) {
    Matrix to;

    PSMTX44Copy(&kIdentity, &to);
    to.mRow[3] = matrix->mRow[3];
    PSVEC4Subtract(&to.mRow[3], &self->mListed.mAt, &to.mRow[0]);
    VecNormalize(&to.mRow[0], &to.mRow[0]);
    PSMTX44Copy(&to, matrix);
}

static s32 sBarrel;                 /* 80581630  the one that fires next */

static void GunFireTwin(DemoGun* self, s32 kind, s32 flags) {
    s32 isRight;
    Matrix at;

    if (++sBarrel < 0) {
        sBarrel = 0;
    }
    sBarrel %= 3;
    isRight = 0;
    if (flags & kGunLeft) {
        isRight = 1;
    }
    at = *self->mPart;
    GunAimTwin(self, &at);
    if (flags & kGunSparks) {
        fn_7F2D78E4(&at, isRight, sBarrel);
    } else {
        fn_7F2D7790(&at, isRight, sBarrel);
    }
}

/* The bullet of most: from the muzzle to what is shot at. */
#define BULLET(range, weapon)                                                           \
    s32 bullet = 0x20;                                                                  \
    Matrix at = *self->mPart;                                                           \
                                                                                        \
    TransformSet(self->mPart);                                                          \
    TransformPoints(&sMuzzles[kind], &at.mRow[3], 1);                                   \
    if (flags & kGunBullet1) {                                                          \
        bullet |= 1;                                                                    \
    }                                                                                   \
    if (flags & kGunBullet2) {                                                          \
        bullet |= 2;                                                                    \
    }                                                                                   \
    GunAim(self, &at);                                                                  \
    fn_7F27727C(&at, bullet, 3, 25, 0, range, 1000, weapon)

static void GunFire1(DemoGun* self, s32 kind, s32 flags) {
    s8 effects = 0;

    if (flags & kGunCartridge) {
        fn_7F26E308(self->mPart, NULL, NULL);
    }
    if (flags & (kGunBullet1 | kGunBullet2)) {
        BULLET(30000, 2);
    }
    if (flags & kGunLight) {
        effects |= kShotLight;
    }
    fn_7F260494(self->mPart, 0, effects);
}

static void GunFire2(DemoGun* self, s32 kind, s32 flags) {
    s8 effects = 0;

    if (flags & kGunCartridge) {
        fn_7F26E52C(self->mPart, NULL, NULL);
    }
    if (flags & (kGunBullet1 | kGunBullet2)) {
        BULLET(30000, 3);
    }
    if (flags & kGunLight) {
        effects |= kShotLight;
    }
    fn_7F260850(self->mPart, 0, effects);
}

static void GunFire5(DemoGun* self, s32 kind, s32 flags) {
    s8 effects = 0;

    if (flags & kGunCartridge) {
        fn_7F26E0E4(self->mPart, NULL, NULL);
    }
    if (flags & (kGunBullet1 | kGunBullet2)) {
        BULLET(30000, 1);
    }
    if (flags & kGunLight) {
        effects |= kShotLight;
    }
    if (flags & kGunSparks) {
        effects |= kShotSparks;
    }
    fn_7F260178(self->mPart, 0, effects);
}

static void GunFire4(DemoGun* self, s32 kind, s32 flags) {
    s8 effects = 0;

    if (flags & kGunCartridge) {
        fn_7F26E730(self->mPart, NULL, NULL);
    }
    if (flags & (kGunBullet1 | kGunBullet2)) {
        BULLET(30000, 2);
    }
    if (flags & kGunLight) {
        effects |= kShotLight;
    }
    fn_7F260D98(self->mPart, 0, effects);
}

static void GunFire7(DemoGun* self, s32 kind, s32 flags) {
    s8 effects = 0;

    if (flags & kGunCartridge) {
        fn_7F26EB38(self->mPart, NULL, NULL);
    }
    if (flags & (kGunBullet1 | kGunBullet2)) {
        BULLET(30000, 18);
    }
    if (flags & kGunLight) {
        effects |= kShotLight;
    }
    fn_7F260C78(self->mPart, 0, effects);
}

static void GunFire9(DemoGun* self, s32 kind, s32 flags) {
    s8 effects = 0;

    if (flags & kGunCartridge) {
        fn_7F26ED88(self->mPart, NULL, NULL);
    }
    if (flags & (kGunBullet1 | kGunBullet2)) {
        BULLET(30000, 18);
    }
    if (flags & kGunLight) {
        effects |= kShotLight;
    }
    fn_7F260FEC(self->mPart, kind != 9, effects);
}

static void GunFire23(DemoGun* self, s32 kind, s32 flags) {
    s8 effects = 0;

    if (flags & kGunCartridge) {
        fn_7F270D90(self->mPart, NULL, NULL);
    }
    if (flags & (kGunBullet1 | kGunBullet2)) {
        BULLET(30000, 18);
    }
    if (flags & kGunLight) {
        effects |= kShotLight;
    }
    fn_7F265960(self->mPart, kind != 23, effects);
}

static void GunFire20(DemoGun* self, s32 kind, s32 flags) {
    s8 effects = 0;

    if (flags & kGunCartridge) {
        fn_7F26F6A8(self->mPart, NULL, NULL);
    }
    if (flags & (kGunBullet1 | kGunBullet2)) {
        BULLET(30000, 18);
    }
    if (flags & kGunLight) {
        effects |= kShotLight;
    }
    fn_7F2624EC(self->mPart, kind != 20, effects);
}

static void GunFire22(DemoGun* self, s32 kind, s32 flags) {
    s8 effects = 0;

    if (flags & kGunCartridge) {
        fn_7F26F8BC(self->mPart, NULL, NULL);
    }
    if (flags & (kGunBullet1 | kGunBullet2)) {
        BULLET(30000, 18);
    }
    if (flags & kGunLight) {
        effects |= kShotLight;
    }
    fn_7F26299C(self->mPart, kind != 22, effects);
}

static void GunFire12(DemoGun* self, s32 kind, s32 flags) {
    s8 effects = 0;

    if (flags & kGunCartridge) {
        fn_7F26F128(self->mPart, NULL, NULL);
    }
    if (flags & (kGunBullet1 | kGunBullet2)) {
        BULLET(30000, 18);
    }
    if (flags & kGunLight) {
        effects |= kShotLight;
    }
    fn_7F261608(self->mPart, kind != 12, effects);
}

static void GunFire24(DemoGun* self, s32 kind, s32 flags) {
    s8 effects = 0;

    if (flags & kGunCartridge) {
        fn_7F26F280(self->mPart, NULL, NULL);
    }
    if (flags & (kGunBullet1 | kGunBullet2)) {
        BULLET(20000, 18);
    }
    if (flags & kGunLight) {
        effects |= kShotLight;
    }
    fn_7F261950(self->mPart, kind != 12, effects);
}

/* The Stinger. Its sight waits for messages to a name, but gets the gun's address (an oversight, it seems). */
static void GunFire13(DemoGun* self, s32 kind, s32 flags) {
    if (flags & kGunCartridge) {
        ActorLink(self, fn_7F250D68((s32)self));
    }
    if (flags & (kGunBullet1 | kGunBullet2)) {
        Matrix at = *self->mPart;

        TransformSet(self->mPart);
        TransformPoints(&sMuzzles[kind], &at.mRow[3], 1);
        NewStingerMissile(&at, NULL, 3, 0);
    }
    if (flags & kGunTold) {
        ActorSendToChildren(self, 2, kind);
    }
}

static void GunFire15(DemoGun* self, s32 kind, s32 flags) {
}

static void GunFire14(DemoGun* self, s32 kind, s32 flags) {
    s8 effects = 0;

    if (flags & kGunCartridge) {
        fn_7F26FED8(self->mPart, NULL, NULL);
    }
    if (flags & (kGunBullet1 | kGunBullet2)) {
        Matrix at = *self->mPart;

        TransformSet(self->mPart);
        TransformPoints(&sMuzzles[kind], &at.mRow[3], 1);
        GunAim(self, &at);
        NewLaunchedRocket(&at, 3);
    }
    if (flags & kGunLight) {
        effects |= kShotLight;
    }
    fn_7F2649A0(self->mPart, kind != 14, effects);
}

static void GunFire19(DemoGun* self, s32 kind, s32 flags) {
    s8 effects = 0;

    if (flags & kGunCartridge) {
        fn_7F26FED8(self->mPart, NULL, NULL);
    }
    if (flags & (kGunBullet1 | kGunBullet2)) {
        Matrix at = *self->mPart;

        TransformSet(self->mPart);
        TransformPoints(&sMuzzles[kind], &at.mRow[3], 1);
        GunAim(self, &at);
        NewLaunchedRocket(&at, 3);
    }
    if (flags & kGunLight) {
        effects |= kShotLight;
    }
    fn_7F264F40(self->mPart, kind != 14, effects);
}

static void GunFire11(DemoGun* self, s32 kind, s32 flags) {
    s8 effects = 0;

    if (flags & kGunCartridge) {
        fn_7F2700EC(self->mPart, NULL, NULL);
    }
    if (flags & (kGunBullet1 | kGunBullet2)) {
        BULLET(30000, 18);
    }
    if (flags & kGunLight) {
        effects |= kShotLight;
    }
    fn_7F263B24(self->mPart, 0, effects);
}

static void GunFire17(DemoGun* self, s32 kind, s32 flags) {
    s8 effects = 0;

    if (flags & kGunCartridge) {
        fn_7F270300(self->mPart, NULL, NULL);
    }
    if (flags & (kGunBullet1 | kGunBullet2)) {
        BULLET(30000, 18);
    }
    if (flags & kGunLight) {
        effects |= kShotLight;
    }
    fn_7F263FF8(self->mPart, 0, effects);
}

static void GunFire18(DemoGun* self, s32 kind, s32 flags) {
    s8 effects = 0;

    if (flags & kGunCartridge) {
        fn_7F270514(self->mPart, NULL, NULL);
    }
    if (flags & (kGunBullet1 | kGunBullet2)) {
        BULLET(30000, 18);
    }
    if (flags & kGunLight) {
        effects |= kShotLight;
    }
    fn_7F2644CC(self->mPart, 0, effects);
}

/* The one that is held in either hand. */
static void GunFire6(DemoGun* self, s32 kind, s32 flags) {
    s8 effects;
    s8 hand = 0;

    effects = 0;

    if (flags & kGunCartridge) {
        if (flags & kGunLeft) {
            fn_7F270B84(self->mPart, NULL, NULL);
        } else {
            fn_7F270A70(self->mPart, NULL, NULL);
        }
    }
    if (flags & (kGunBullet1 | kGunBullet2)) {
        BULLET(30000, 15);
    }
    if (flags & kGunLight) {
        effects |= kShotLight;
    }
    if (flags & kGunSparks) {
        effects |= kShotSparks;
    }
    if (flags & kGunLeft) {
        hand |= kShotLeft;
    }
    fn_7F263114(self->mPart, hand, effects);
}

static void GunFireNothing(DemoGun* self, s32 kind, s32 flags) {
}

static GunFireFunc sFire[kGuns] = {
    GunFireNothing, GunFire1, GunFire2, GunFire1, GunFire4, GunFire5,
    GunFire6, GunFire7, GunFire7, GunFire9, GunFire9, GunFire11,
    GunFire12, GunFire13, GunFire14, GunFire15, GunFire11, GunFire17,
    GunFire18, GunFire19, GunFire20, NULL, GunFire22, GunFire23,
    GunFire24, GunFireTwin,
};

static GunSmokeFunc sSmokeFuncs[1] = {GunSmoke};

static s32 GunMessage(void* actor, s32 message, s32 value) {
    DemoGun* self = actor;
    s32* words = (s32*)value;
    s32 flags = 0;

    switch (message) {
    case 0:
        if (words[1] != 0) {
            flags |= kGunCartridge;
        }
        if (words[2] != 0) {
            flags |= kGunBullet1;
        }
        if (words[3] != 0) {
            flags |= kGunBullet2;
        }
        if (words[4] != 0) {
            flags |= kGunLight;
        }
        if (words[5] != 0) {
            flags |= kGunSparks;
        }
        if (words[6] != 0) {
            flags |= kGunLeft;
        }
        sFire[self->mKind](self, self->mKind, flags);
        break;
    case 1:
        sSmokeFuncs[words[1]](&self->mMatrix, self->mKind, words[2], words[3], words[4], words[5]);
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)words;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static void GunUpdate(DemoGun* self) {
}

static void GunEnd(DemoGun* self) {
    fn_7F199914(&self->mListed);
}

void* NewDemoGun(s32 number, s32 kind, Matrix* part, s32 listed) {
    DemoGun* self = ActorNew(9, 0x2000, sizeof(DemoGun), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GunUpdate, (ActorFunc)GunEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mNumber = number;
        self->mKind = kind;
        self->mPart = part;
        self->mMatrix = *part;
        fn_7F1998EC(listed, &self->mListed);
        if (kind >= kGuns) {
            return NULL;
        }
        ActorSetMessage(self, GunMessage);
    }
    return self;
}
