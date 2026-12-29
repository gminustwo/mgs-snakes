#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Object.h"
#include "Engine/ObjectDraw.h"
#include "Engine/ObjectFlags.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Glint.h"
#include "Game/Items.h"
#include "Game/Map.h"
#include "Game/MenuFont.h"
#include "Game/Pickup.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Game/WhiteFlash.h"
#include "Sdk/MTX.h"

/* What lies around to be taken: a box that turns over the ground, with an item or a weapon's ammunition. Some are thrown out of something,
 * bounce, and are gone after a while. */

#define ABS(x) ((x) > 0.0f ? (x) : -(x))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

enum { kNotShown = 0x3000, kSparkles = 32 };        /* an object's or a prim's flags: not in the first two channels */

enum {                              /* mState */
    kPickupFalls,
    kPickupRises,                   /* to where it turns */
    kPickupTurns,
    kPickupThins,                   /* it is about to go */
    kPickupGrows,
    kPickupTurnsFast = 6            /* nothing here sets it */
};

enum {                              /* what the text says; these, + 10 and + 20 */
    kTextComes = 1,
    kTextStays,
    kTextGoes,
    kTextTaken = 0,
    kTextFull = 10,
    kTextFirst = 20
};

typedef struct Pickup {
    Actor mActor;                   /* 0x000 */
    s32 mKind;                      /* 0x030  0: an item, 1: ammunition, 2: a weapon; see AnyTake */
    s32 mWhich;                     /* 0x034 */
    s32 mCount;                     /* 0x038 */
    u8 x3c_[4];
    s32 mName;                      /* 0x040 */
    s32 mMap;                       /* 0x044 */
    s32 mText;                      /* 0x048  a string of the script's in place of its name, -1: none */
    s32 mNumber;                    /* 0x04C  for the script, -1: none */
    s32 mIsTouched;                 /* 0x050 */
    s32 mTextState;                 /* 0x054 */
    s32 mTextTime;                  /* 0x058 */
    s32 mIsTaken;                   /* 0x05C */
    s32 mWasRefused;                /* 0x060  he has to go away first */
    s32 mRefusedTime;               /* 0x064  it shakes */
    s32 mIsMade;                    /* 0x068  by fn_7F1C62E0, not by a script */
    s32 x6c_;                       /* 0x06C  by messages, not used here */
    s32 mNoShadow;                  /* 0x070 */
    s32 mSparkles;                  /* 0x074 */
    s32 mState;                     /* 0x078 */
    s32 mCode;                      /* 0x07C  the script's, for when it is taken, */
    s32 mFunction;                  /* 0x080  or this function */
    s32 mLostFunction;              /* 0x084  and for when it is gone */
    s32 mBounces;                   /* 0x088 */
    s32 mAge;                       /* 0x08C  in frames */
    s32 mTime;                      /* 0x090 */
    void* mGroups;                  /* 0x094 */
    s32 mMode;                      /* 0x098  0: it stays, 1: thrown up, 2: thrown and bounces */
    s32 mSpinBefore;                /* 0x09C */
    s32 mTextIsPlaced;              /* 0x0A0 */
    s32 mTextX, mTextY;             /* 0x0A4 */
    s32 mIsThrown;                  /* 0x0AC  by a message */
    s32 mCanBeLost;                 /* 0x0B0 */
    s32 mGrounds;                   /* 0x0B4 */
    s32 mLife;                      /* 0x0B8 */
    f32 mHeight;                    /* 0x0BC  over its place, now, */
    f32 mHeightTo;                  /* 0x0C0  and where it goes */
    f32 xc4_;                       /* 0x0C4 */
    f32 mScale;                     /* 0x0C8 */
    f32 mShadowHeight;              /* 0x0CC */
    f32 mRadius;                    /* 0x0D0 */
    Lighting mLight;                /* 0x0D4 */
    Matrix mShadowMatrix;           /* 0x154 */
    Vec4 mPlaceFrom;                /* 0x194 */
    Vec mGroundNormal;              /* 0x1A4 */
    u8 x1b0_[4];
    Vec4 mPlace;                    /* 0x1B4 */
    Vec4 x1c4_;                     /* 0x1C4  option a */
    Vec4 mWay;                      /* 0x1D4  it is thrown that way; w 0: anywhere */
    Vec4 mCenter;                   /* 0x1E4  its model's, negative */
    Vec4 mTextPlace;                /* 0x1F4 */
    Vec4 mPlaceShown;               /* 0x204 */
    Angles mSpin;                   /* 0x214  each frame */
    Object* mObject;                /* 0x21C */
    Object* mSecond;                /* 0x220  goes with it, or NULL */
    Object* mShadow;                /* 0x224 */
    Prim* mPrim;                    /* 0x228  the sparkles */
    char* mTitle;                   /* 0x22C  "": the item's or the weapon's */
    Control mControl;               /* 0x230 */
} Pickup;
CHECK_OFFSETOF(Pickup, mLight, 0xD4);
CHECK_OFFSETOF(Pickup, mPlace, 0x1B4);
CHECK_OFFSETOF(Pickup, mControl, 0x230);
CHECK_SIZEOF(Pickup, 0x310);


static Lighting sShadowLight = { 0 };
static Vec sUp = { 0.1f, 1.0f, 0.1f };
static char sNoTitle[32] = "";
Vec4 gPickupReach = { 300.0f, 1500.0f, 300.0f, 1.0f };    /* a script may change it */

void fn_7F1C34D8(Pickup* self, Vec4* to) {
    *to = self->mPlace;
}

void fn_7F1C34FC(Pickup* self, s32 xb0) {
    self->mCanBeLost = xb0;
}

void fn_7F1C3504(Pickup* self, s32 state) {
    self->mState = state;
}

/* The way out of the walls that are near. */
static void PushFromWalls(Vec4* way, Vec4* at, f32 radius, u32 grounds) {
    if (fn_7F1081A8(grounds, at, radius, 0x10, 0, radius)) {
        fn_7F108740(way);
        VecNormalize(way, way);
    } else {
        *way = lbl_7F493220;
    }
}

/* It is put on the ground, and hangs as high over it as before. */
static void PickupToGround(Pickup* self) {
    Vec4 at = self->mControl.mPosition;
    f32 heights[2];

    at.y += self->mHeightTo;
    if (fn_7F106A30(self->mGrounds, &at, 3, 0x2000010) & 1) {
        fn_7F106FC0(heights);
        self->mControl.mPosition.y = 1.0f + heights[0];
        self->mHeightTo = at.y - heights[0];
    }
}

static void PickupCallTaken(Pickup* self) {
    s32 values[5];
    ScriptArgs args;

    values[0] = self->mKind;
    values[1] = self->mWhich;
    values[2] = self->mCount;
    values[3] = self->mName;
    values[4] = self->mNumber;
    args.mValues = values;
    args.mCount = 5;
    if (self->mCode) {
        GameScriptRunInPlay((char*)self->mCode, &args);
    } else if (self->mFunction > 0) {
        GameScriptCallInPlay(self->mFunction, &args);
    }
}

static void PickupCallLost(Pickup* self) {
    s32 values[5];
    ScriptArgs args;

    if (self->mLostFunction > 0) {
        values[0] = self->mKind;
        values[1] = self->mWhich;
        values[2] = self->mCount;
        values[3] = self->mName;
        values[4] = self->mNumber;
        args.mValues = values;
        args.mCount = 5;
        GameScriptCallInPlay(self->mLostFunction, &args);
    }
}

/* The faster it falls, the faster it turns. */
static void PickupSpinAnyhow(Pickup* self) {
    f32 speed = self->mControl.mStep.y;
    f32 part;

    if (speed < 0.0f) {
        speed = -speed;
    }
    if (speed < 20.0f) {
        speed = 0.0f;
    }
    if (speed < 80.0f) {
        part = speed / 80.0f;
    } else {
        part = 1.0f;
    }
    self->mSpin.x = part * (32.0f * RandomBothWays());
    self->mSpin.y = part * (64.0f * RandomBothWays());
    self->mSpin.z = 0;
}

static void PickupSparkle(Pickup* self) {
    Vec4 seen, at;
    s32 which, isSeen, i;
    s32 distance = 0;               /* and then how much is seen of them */

    if (lbl_80575D60) {
        self->mPrim->mFlags |= kNotShown;
        return;
    }
    self->mPrim->mFlags &= ~kNotShown;
    at = self->mControl.mPosition;
    at.y += self->mHeight;
    which = 1 - self->mPrim->mBuffer;
    TransformSet(&gChannels[0].mWorldToScreen);
    self->mPrim->mBuffer ^= 1;
    TransformPoints(&at, &seen, 1);
    isSeen = 1;
    if (seen.z > seen.w) {
        isSeen = 0;
    } else {
        f32 none = 0.0f;
        f32 depth;

        if (seen.w > 0.0f) {
            depth = seen.w;
        } else {
            depth = 0.0f;
            seen.w = -seen.w;
        }
        seen.w *= 2.0f;
        distance = depth < none ? (s32)depth : (s32)none;       /* so it is always 0 */
        if (distance > 10000) {
            isSeen = 0;
        } else if (seen.x < -seen.w) {
            isSeen = 0;
        } else if (seen.x > seen.w) {
            isSeen = 0;
        } else if (seen.y < -seen.w) {
            isSeen = 0;
        } else if (seen.y > seen.w) {
            isSeen = 0;
        }
    }
    if (isSeen) {
        Vec4* point;
        PrimSprite* sprite;

        self->mPrim->mFlags &= ~kNotShown;
        if (distance < 3000) {
            distance = 24;
        } else {
            distance = (10000 - distance) * 24 / 7000;
        }
        point = self->mPrim->mPoints[which];
        sprite = self->mPrim->mVertices[which];
        for (i = 0; i < kSparkles; i++) {
            point->x = 200.0f * RandomBothWays() + at.x;
            point->y = 100.0f * RandomBothWays() + (0.5f * self->mRadius + at.y);
            point->z = 200.0f * RandomBothWays() + at.z;
            point++;
            sprite->a = distance;
            sprite++;
        }
    } else if (self->mPrim != NULL) {
        self->mPrim->mFlags |= kNotShown;
    }
}

/* What throws the shadow of something at `from` on the ground. */
static void PickupShadowMatrix(Pickup* self, Matrix* to, Matrix* from) {
    Matrix flat;

    fn_7F114954(&flat, &sUp, 0, self->mGroundNormal.x, self->mGroundNormal.y, self->mGroundNormal.z);
    PSMTX44Concat(from, &flat, to);
    to->mRow[3].x = self->mPlace.x;
    to->mRow[3].y = self->mShadowHeight;
    to->mRow[3].z = self->mPlace.z;
}

static void PickupPlaceObjects(Pickup* self) {
    Matrix matrix;
    Vec4 place, way;

    if (self->mObject != NULL) {
        ObjectUseTextures(self->mObject, self->mControl.mMapBit);
    }
    if (self->mSecond != NULL) {
        ObjectUseTextures(self->mSecond, self->mControl.mMapBit);
    }
    if (self->mShadow != NULL) {
        ObjectUseTextures(self->mShadow, self->mControl.mMapBit);
    }
    if (self->mSparkles) {
        PrimUseTexture(self->mPrim, self->mControl.mMapBit);
    }
    place = self->mControl.mPosition;
    place.y = place.y + self->mHeight - self->mRadius;
    TransformMake(&place, &self->mControl.mRotation);
    TransformMove(&self->mCenter);
    if (self->mRefusedTime > 0) {
        self->mRefusedTime--;
        way.x = self->mRefusedTime * (200.0f * RandomBothWays()) / 60.0f;
        way.y = 0.0f;
        way.z = self->mRefusedTime * (200.0f * RandomBothWays()) / 60.0f;
    } else {
        way = lbl_7F493220;
    }
    if (self->mState >= kPickupThins) {
        TransformGet2(&matrix);
        place.x = place.z = 2.0f - self->mScale;
        place.y = self->mScale;
        PSVEC4Scale(&matrix.mRow[0], &matrix.mRow[0], place.x);
        PSVEC4Scale(&matrix.mRow[1], &matrix.mRow[1], place.y);
        PSVEC4Scale(&matrix.mRow[2], &matrix.mRow[2], place.z);
        TransformSet(&matrix);
        TransformMove(&way);
        TransformGet2(&matrix);
        self->mPlaceShown = matrix.mRow[3];
        TransformToObject(self->mObject);
        if (self->mSecond != NULL) {
            TransformToObject(self->mSecond);
        }
        PickupShadowMatrix(self, &self->mShadowMatrix, &matrix);
        TransformSet(&self->mShadowMatrix);
        TransformToObject(self->mShadow);
    } else {
        TransformMove(&way);
        TransformGet2(&matrix);
        self->mPlaceShown = matrix.mRow[3];
        TransformToObject(self->mObject);
        if (self->mSecond != NULL) {
            TransformToObject(self->mSecond);
        }
        if (self->mState != kPickupTurns) {
            PickupShadowMatrix(self, &self->mShadowMatrix, &kIdentity);
        } else {
            self->mShadowMatrix.mRow[3].x = self->mControl.mPosition.x;
            self->mShadowMatrix.mRow[3].y = self->mShadowHeight;
            self->mShadowMatrix.mRow[3].z = self->mControl.mPosition.z;
        }
        TransformSet(&self->mShadowMatrix);
        TransformMove(&way);
        TransformTurn(&self->mControl.mRotation);
        TransformToObject(self->mShadow);
    }
}

/* 1: somebody there can take it */
static s32 IsInReach(const Vec4* who, const Vec4* at, f32 height) {
    f32 y = at->y + height;

    if (who->y - gPickupReach.y < y && who->y + gPickupReach.y > y && who->x - gPickupReach.x < at->x && who->x + gPickupReach.x > at->x &&
        who->z - gPickupReach.z < at->z && who->z + gPickupReach.z > at->z) {
        return 1;
    }
    return 0;
}

static void PickupRise(Pickup* self) {
    self->mControl.mStep = lbl_7F493220;
    self->mSpinBefore = self->mSpin.y;
    self->mState = kPickupRises;
    self->mTime = 120;
}

/* It stands up, a sixteenth of the way each frame. */
#define TURN_UPRIGHT(control)                                                                                                             \
    (control)->mTurn.x &= 0xFFF;                                                                                                          \
    if ((control)->mTurn.x < 0x800) {                                                                                                     \
        (control)->mTurn.x = (control)->mTurn.x * 15 / 16;                                                                                \
    } else {                                                                                                                              \
        (control)->mTurn.x = 0x1000 - (0x1000 - (control)->mTurn.x) * 15 / 16;                                                            \
    }

static void PickupFall(Pickup* self, Vec4* before) {
    s32 isDown = 0;
    Control* control = &self->mControl;
    Vec4 way;

    if (control->mWallCount) {
        ControlWall* wall = control->mWalls;

        way.x = wall->z1 - wall->z0;
        way.y = 0.0f;
        way.z = wall->x0 - wall->x1;
        VecNormalize(&way, &way);
        PickupSpinAnyhow(self);
        MirrorDirection(&way, &control->mStep, &control->mStep);
        control->mStep.x *= 0.95f;
        control->mStep.z *= 0.95f;
    }
    if ((control->mOnGround & 1) && !self->mIsThrown) {
        isDown = 1;
        PickupSpinAnyhow(self);
        if (self->mBounces > 3) {
            PickupRise(self);
            return;
        }
        control->mStep.y *= -0.6f;
        control->mStep.x = 0.6f * control->mStep.x;
        control->mStep.z = 0.6f * control->mStep.z;
        PushFromWalls(&way, &control->mPosition, self->mRadius, self->mGrounds);
        PSVEC4Scale(&way, &way, 1.0f);
        PSVEC4Add(&control->mStep, &way, &control->mStep);
        if (ABS(control->mStep.y) < 20.0f) {
            self->mBounces++;
        } else {
            if (self->mKind == 0 && self->mWhich == 33) {
                SoundPlay(SoundPanAt(&control->mPosition, 1), 63, 161);
            } else {
                SoundPlay(SoundPanAt(&control->mPosition, 1), 63, 72);
            }
            self->mBounces = 0;
        }
    }
    if (!isDown) {
        control->mStep.y += kGravity;
    }
    if (self->mText != -1) {
        control->mTurn.x = 0;
        control->mRotation.x = 0;
    } else {
        TURN_UPRIGHT(control);
        control->mTurn.x += self->mSpin.x;
        control->mRotation.x = control->mTurn.x;
    }
    control->mPosition.w = 1.0f;
}

static void PickupReadMessages(Pickup* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            self->x6c_ = 1;
            self->mNoShadow = 1;
            break;
        case 1:
            self->x6c_ = 0;
            self->mNoShadow = 0;
            break;
        case 3:
            self->x6c_ = 0;
            self->mNoShadow = 1;
            break;
        case 4:
            self->mIsThrown = 1;
            self->mSpin.x = 60;
            self->mSpin.y = 250;
            self->mSpin.z = 0;
            self->mSpin.y = 128;
            self->mSpinBefore = self->mSpin.y;
            self->mControl.mTurn.x = Random() & 0xFFF;
            self->mControl.mTurn.y = Random() & 0xFFF;
            self->mControl.mTurn.z = 0;
            self->mState = kPickupFalls;
            self->mBounces = -30;
            self->mControl.mStep.x = 0.0f;
            self->mControl.mStep.y = 0.0f;
            self->mControl.mStep.z = 0.0f;
            self->mControl.mPosition.y += self->mHeight;
            self->xc4_ = 0.0f;
            self->mHeightTo = 0.0f;
            self->mHeight = 0.0f;
            break;
        case -1:
        case 2:
        case 0xFFFFFF:
            ActorEnd(self);
            break;
        }
        message--;
    }
}

static void PickupTextStart(Pickup* self, s32 state) {
    self->mTextState = state;
    self->mTextPlace = self->mControl.mPosition;
    self->mTextPlace.y += self->mHeight;
    self->mTextTime = 10;
}

static void PickupTextDraw(Pickup* self, Vec4* at, u32 what, s32 alpha) {
    const char* item;
    const char* weapon;
    Vec4 seen;
    f32 w;
    s32 isOutside;

    if (alpha <= 0) {
        return;
    }
    if (GameStatus(0x78000000)) {
        return;
    }
    isOutside = 0;
    w = at->w;
    at->w = 1.0f;
    MatrixApply(&gChannels[0].mWorldToScreen, at, &seen);
    at->w = w;
    if (seen.z <= seen.w) {
        isOutside = 1;
    }
    if (seen.w < 0.0f) {
        seen.w = -seen.w;
    }
    if (seen.x > 2.0f * seen.w || seen.x < 2.0f * -seen.w) {
        isOutside = 1;
    }
    if (seen.y > seen.w || seen.y < -seen.w) {
        isOutside = 1;
    }
    if (SnakeStatus(2, 0)) {
        isOutside = 0;
    }
    if (SnakeStatus(0x40000000003ULL, 0)) {
        if (seen.y > 0.5f * seen.w) {
            seen.y = 0.5f * seen.w;
        } else if (seen.y < 0.5f * -seen.w) {
            seen.y = 0.5f * -seen.w;
        }
        if (seen.x > 0.5f * seen.w) {
            seen.x = 0.5f * seen.w;
        } else if (seen.x < 0.5f * -seen.w) {
            seen.x = 0.5f * -seen.w;
        }
    }
    if (!isOutside) {
        self->mTextIsPlaced = 1;
        self->mTextX = (s32)(512.0f * (seen.x / seen.w) / 2.0f) + 256;
        self->mTextY = (s32)(448.0f * (seen.y / -seen.w) / 2.0f) + 192;
    } else if (!self->mTextIsPlaced) {
        return;
    }
    if (self->mTitle[0] == '\0') {
        item = gItemNames[self->mWhich];
        weapon = gWeaponNames[self->mWhich];
    } else {
        item = self->mTitle;
        weapon = self->mTitle;
    }
    if (self->mText != -1) {
        item = (const char*)self->mText;
        weapon = (const char*)self->mText;
    }
    if (self->mTextX > 1024.0f) {
        self->mTextX = 1024;
    } else if (self->mTextX < -1024.0f) {
        self->mTextX = -1024;
    }
    if (self->mTextY > 1024.0f) {
        self->mTextY = 1024;
    } else if (self->mTextY < -1024.0f) {
        self->mTextY = -1024;
    }
    MenuTextBlendCommon(0x44);
    fn_7F0B9990(0, self->mTextX, self->mTextY, 2);
    switch (what) {
    case kTextTaken:
        MenuTextColorCommon(0, 196, 196, 196, alpha);
        MenuTextPrint("%s\n", item);
        break;
    case kTextTaken + 1:
        MenuTextColorCommon(0, 196, 196, 196, alpha);
        MenuTextPrint("%s BULLET x %d\n", weapon, self->mCount);
        break;
    case kTextTaken + 2:
        MenuTextColorCommon(0, 196, 196, 196, alpha);
        MenuTextPrint("%s\n", weapon);
        break;
    case kTextFull:
        MenuTextColorCommon(0, 196, 64, 64, alpha);
        MenuTextPrint("%s  FULL\n", item);
        break;
    case kTextFull + 1:
        MenuTextColorCommon(0, 196, 64, 64, alpha);
        MenuTextPrint("%s BULLET  FULL\n", weapon);
        break;
    case kTextFull + 2:
        MenuTextColorCommon(0, 196, 64, 64, alpha);
        MenuTextPrint("%s  FULL\n", weapon);
        break;
    case kTextFirst + 1:
        MenuTextColorCommon(0, 196, 64, 64, alpha);
        MenuTextPrint("GET %s FIRST\n", weapon);
        break;
    }
}

static void PickupTextStep(Pickup* self) {
    s32 alpha;

    switch (self->mTextState) {
    case kTextTaken + kTextComes:
        alpha = (10 - self->mTextTime) * 128 / 10;
        self->mTextTime--;
        if (self->mTextTime <= 0) {
            self->mTextState = kTextTaken + kTextStays;
            self->mTextTime = 120;
        }
        PickupTextDraw(self, &self->mTextPlace, self->mKind, alpha);
        break;
    case kTextTaken + kTextStays:
        self->mTextTime--;
        if (self->mTextTime <= 0) {
            self->mTextState = kTextTaken + kTextGoes;
            self->mTextTime = 30;
        }
        PickupTextDraw(self, &self->mTextPlace, self->mKind, 128);
        break;
    case kTextTaken + kTextGoes:
        alpha = self->mTextTime * 128 / 30;
        self->mTextTime--;
        if (self->mTextTime <= 0) {
            ActorEnd(self);
        }
        PickupTextDraw(self, &self->mTextPlace, self->mKind, alpha);
        break;
    case kTextFull + kTextComes:
        alpha = (10 - self->mTextTime) * 128 / 10;
        self->mTextTime--;
        if (self->mTextTime <= 0) {
            self->mTextState = kTextFull + kTextStays;
            self->mTextTime = 120;
        }
        PickupTextDraw(self, &self->mTextPlace, self->mKind + kTextFull, alpha);
        break;
    case kTextFull + kTextStays:
        self->mTextTime--;
        if (self->mTextTime <= 0) {
            self->mTextState = kTextFull + kTextGoes;
            self->mTextTime = 30;
        }
        PickupTextDraw(self, &self->mTextPlace, self->mKind + kTextFull, 128);
        break;
    case kTextFull + kTextGoes:
        alpha = self->mTextTime * 128 / 30;
        self->mTextTime--;
        if (self->mTextTime <= 0) {
            self->mTextState = 0;
        }
        PickupTextDraw(self, &self->mTextPlace, self->mKind + kTextFull, alpha);
        break;
    case kTextFirst + kTextComes:
        alpha = (10 - self->mTextTime) * 128 / 10;
        self->mTextTime--;
        if (self->mTextTime <= 0) {
            self->mTextState = kTextFirst + kTextStays;
            self->mTextTime = 120;
        }
        PickupTextDraw(self, &self->mTextPlace, self->mKind + kTextFirst, alpha);
        break;
    case kTextFirst + kTextStays:
        self->mTextTime--;
        if (self->mTextTime <= 0) {
            self->mTextState = kTextFirst + kTextGoes;
            self->mTextTime = 30;
        }
        PickupTextDraw(self, &self->mTextPlace, self->mKind + kTextFirst, 128);
        break;
    case kTextFirst + kTextGoes:
        alpha = self->mTextTime * 128 / 30;
        self->mTextTime--;
        if (self->mTextTime <= 0) {
            self->mTextState = 0;
        }
        PickupTextDraw(self, &self->mTextPlace, self->mKind + kTextFirst, alpha);
        break;
    }
}

#define HIDE_ALL(self)                                                                                                                    \
    if ((self)->mObject != NULL) {                                                                                                        \
        (self)->mObject->mFlags |= kNotShown;                                                                                             \
    }                                                                                                                                     \
    if ((self)->mSecond != NULL) {                                                                                                        \
        (self)->mSecond->mFlags |= kNotShown;                                                                                             \
    }                                                                                                                                     \
    if ((self)->mShadow != NULL) {                                                                                                        \
        (self)->mShadow->mFlags |= kNotShown;                                                                                             \
    }                                                                                                                                     \
    if ((self)->mPrim != NULL) {                                                                                                          \
        (self)->mPrim->mFlags |= kNotShown;                                                                                               \
    }

static void PickupUpdate(void* data) {
    Control* control;
    Pickup* self = data;

    self->mIsTouched = 0;
    PickupReadMessages(self);
    control = &self->mControl;
    if (self->mTextState) {
        PickupTextStep(self);
    }
    if (self->mState == kPickupFalls) {
        self->mGroups = CurrentTexture(control->mMapBit);
    }
    self->mObject->mFlags &= ~kNotShown;
    if (self->mSecond != NULL) {
        self->mSecond->mFlags &= ~kNotShown;
    }
    if (self->mNoShadow) {
        self->mShadow->mFlags |= kNotShown;
    } else {
        self->mShadow->mFlags &= ~kNotShown;
    }
    ObjectUseTextures(self->mObject, control->mMapBit);
    ObjectUseTextures(self->mSecond, control->mMapBit);
    ObjectUseTextures(self->mShadow, control->mMapBit);
    if (control->mPosition.y < -1000000.0f) {
        ActorEnd(self);
        return;
    }
    if (!self->mIsTaken) {
        switch (self->mState) {
        case kPickupFalls: {
            Vec4 before = control->mPosition;
            Vec4 step = control->mStep;

            fn_7F023170(control);
            control->mStep = step;
            PickupFall(self, &before);
            self->mGroundNormal.x = control->mFloor->mNormalX;
            self->mGroundNormal.y = control->mFloor->mNormalY;
            self->mGroundNormal.z = control->mFloor->mNormalZ;
            self->mPlace = control->mPosition;
            self->mShadowHeight = 5.0f + control->mGround;
            LightsAt(&control->mPosition, &self->mLight, &self->mObject->mLights);
            if ((self->mMode || self->mIsThrown) && control->mPosition.y < lbl_80556DEC && self->mCanBeLost) {
                PickupCallLost(self);
                ActorEnd(self);
                return;
            }
            break;
        }
        case kPickupRises:
            self->mTime--;
            self->mHeight = 0.7f * self->mHeight + 0.3f * self->mHeightTo;
            self->mSpin.y = (self->mSpinBefore - 32) * self->mTime / 120 + 32;
            TURN_UPRIGHT(control);
            control->mRotation.x = control->mTurn.x;
            if (self->mTime <= 0) {
                self->mState = kPickupTurns;
                LightsAtStill(&control->mPosition, &self->mLight, &self->mObject->mLights);
            } else {
                LightsAt(&control->mPosition, &self->mLight, &self->mObject->mLights);
            }
            break;
        case kPickupTurns:
            self->mHeight = self->mHeightTo;
            self->mSpin.y = 32;
            control->mTurn.x = 0;
            control->mRotation.x = 0;
            if (self->mAge > self->mLife && self->mMode) {
                self->mState = kPickupThins;
                self->mTime = 10;
                SoundPlayAt(133, &control->mPosition, 0);
            }
            if (self->mMode) {
                Vec4 at = self->mControl.mPosition;
                f32 heights[2];

                at.y += self->mHeightTo;
                if (fn_7F106A30(self->mGrounds, &at, 3, 0x2000000) & 1) {
                    fn_7F106FC0(heights);
                    if (self->mControl.mPosition.y - heights[0] > 1000.0f) {
                        self->mAge = self->mLife + 1;
                    }
                }
            }
            break;
        case kPickupThins:
            self->mScale = 0.25f + 0.75f * self->mTime / 10.0f;
            if (self->mTime-- <= 0) {
                self->mState = kPickupGrows;
                self->mTime = 10;
            }
            break;
        case kPickupGrows:
            self->mScale = 0.25f + 0.75f * (2.0f * (10 - self->mTime)) / 10.0f;
            if (self->mTime-- <= 0) {
                PickupCallLost(self);
                ActorEnd(self);
            }
            break;
        case kPickupTurnsFast:
            self->mHeight = 0.7f * self->mHeight + 0.3f * self->mHeightTo;
            self->mSpin.y = (self->mSpinBefore - 32) * self->mTime / 120 + 32;
            TURN_UPRIGHT(control);
            control->mRotation.x = control->mTurn.x;
            LightsAt(&control->mPosition, &self->mLight, &self->mObject->mLights);
            break;
        }
    }
    control->mTurn.y += self->mSpin.y;
    control->mRotation.y = control->mTurn.y;
    control->mPosition.w = 1.0f;
    if (!self->mIsTaken) {
        if (self->mAge > 30) {
            if (IsInReach(&gSnakePosition, &control->mPosition, self->mHeight)) {
                self->mIsTouched = 1;
                switch (AnyTake(self->mKind, self->mWhich, self->mCount)) {
                case 0:
                    SoundPlay(SoundPanAt(&control->mPosition, 1), 63, 22);
                    PickupTextStart(self, kTextTaken + kTextComes);
                    PickupCallTaken(self);
                    self->mIsTaken = 1;
                    break;
                case 1:
                    if (self->mRefusedTime <= 0 && !self->mWasRefused) {
                        self->mWasRefused = 1;
                        self->mRefusedTime = 60;
                        SoundPlay(SoundPanAt(&control->mPosition, 1), 63, 11);
                        PickupTextStart(self, kTextFull + kTextComes);
                    }
                    break;
                case 2:
                    if (self->mRefusedTime <= 0 && !self->mWasRefused) {
                        self->mWasRefused = 1;
                        self->mRefusedTime = 60;
                        SoundPlay(SoundPanAt(&control->mPosition, 1), 63, 11);
                        PickupTextStart(self, kTextFirst + kTextComes);
                    }
                    break;
                case 3:
                    if (self->mRefusedTime <= 0 && !self->mWasRefused) {
                        self->mWasRefused = 1;
                        self->mRefusedTime = 60;
                        SoundPlay(SoundPanAt(&control->mPosition, 1), 63, 11);
                        PickupTextStart(self, 31);      /* nothing is written then */
                    }
                    break;
                }
            } else {
                if (self->mRefusedTime <= 0) {
                    self->mWasRefused = 0;
                }
                self->mTextIsPlaced = 0;
            }
        }
        if (!(self->mIsTouched && SnakeStatus(3, 0)) && self->mSparkles) {
            PickupSparkle(self);
        }
    } else {
        HIDE_ALL(self);
    }
    PickupPlaceObjects(self);
    if (self->mIsTouched && SnakeStatus(3, 0)) {
        HIDE_ALL(self);
    }
    if (self->mText != -1 && !self->mIsTaken && self->mAge % 60 == 0) {
        void* glint = NewGlint(&self->mPlaceShown);

        ActorLink(self, glint);
    }
    self->mAge++;
}

static void PickupEnd(void* data) {
    Pickup* self = data;

    if (self->mObject != NULL) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
    if (self->mSecond != NULL) {
        ObjectHide(self->mSecond);
        ObjectFree(self->mSecond);
    }
    if (self->mShadow != NULL) {
        ObjectHide(self->mShadow);
        ObjectFree(self->mShadow);
    }
    fn_7F023E10(&self->mControl);
    if (self->mSparkles) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

/* Its size and center, from the shadow's model. */
#define MEASURE(self, model)                                                                                                              \
    (self)->mRadius = MAX((model)->mMax.x, (model)->mMax.z);                                                                              \
    (self)->mCenter.x = 0.5f * -((model)->mMax.x + (model)->mMin.x);                                                                      \
    (self)->mCenter.y = 0.5f * -((model)->mMax.y + (model)->mMin.y);                                                                      \
    (self)->mCenter.z = 0.5f * -((model)->mMax.z + (model)->mMin.z)

/* 0: an option is missing, or a file */
static s32 PickupReadOptions(Pickup* self) {
    s32 name;
    Model* model;

    self->mTitle = sNoTitle;
    if (ScriptFind('g')) {
        self->mTitle = ScriptNextString();
    }
    self->mSparkles = 0;
    if (ScriptFind('r')) {
        self->mSparkles = ScriptNextNumber();
    }
    self->mText = -1;
    if (ScriptFind('t')) {
        self->mText = ScriptNextNumber();
    }
    self->mNumber = -1;
    if (ScriptFind('u')) {
        self->mNumber = ScriptNextNumber();
    }
    if (ScriptFind('k')) {
        name = ScriptNextNumber();
        model = ResourceGet(ResourceId(name, 'k'));
        if (model == NULL) {
            return 0;
        }
        self->mObject = ObjectNew(model, 0x110, 0);
    } else {
        return 0;
    }
    if (ScriptFind('s')) {
        model = ResourceGet(ResourceId(ScriptNextNumber(), 'k'));
        if (model == NULL) {
            return 0;
        }
        self->mShadow = ObjectNew(model, 0x12, 0);
    } else {
        model = ResourceGet(ResourceId(name, 'k'));
        if (model == NULL) {
            return 0;
        }
        self->mShadow = ObjectNew(model, 0x12, 0);
    }
    MEASURE(self, model);
    if (ScriptFind('l')) {
        model = ResourceGet(ResourceId(ScriptNextNumber(), 'k'));
        if (model == NULL) {
            return 0;
        }
        self->mSecond = ObjectNew(model, 0x110, 0);
    } else {
        self->mSecond = NULL;
    }
    if (ScriptFind('p')) {
        self->mControl.mPosition.x = ScriptNextNumber();
        self->mControl.mPosition.y = 1.0f + ScriptNextNumber();
        self->mControl.mPosition.z = ScriptNextNumber();
        self->mControl.mPosition.w = 1.0f;
    } else {
        return 0;
    }
    self->mHeightTo = 0.0f;
    if (ScriptFind('h')) {
        self->mHeightTo = ScriptNextNumber();
        self->xc4_ = self->mHeightTo;
    }
    if (ScriptFind('f')) {
        self->mKind = ScriptNextNumber();
    } else {
        return 0;
    }
    if (ScriptFind('i')) {
        self->mWhich = ScriptNextNumber();
    } else {
        return 0;
    }
    if (ScriptFind('n')) {
        self->mCount = ScriptNextNumber();
    } else {
        return 0;
    }
    self->mMode = 0;
    if (ScriptFind('b')) {
        self->mMode = ScriptNextNumber();
    }
    if (ScriptFind('a')) {
        self->x1c4_.x = ScriptNextNumber();
        self->x1c4_.y = 1.0f + ScriptNextNumber();
        self->x1c4_.z = ScriptNextNumber();
        self->x1c4_.w = 1.0f;
    }
    switch (self->mMode) {
    case 0:
    default:
        self->mSpin.y = 32;
        self->mControl.mStep = lbl_7F493220;
        self->mSpinBefore = self->mSpin.y;
        self->mState = kPickupTurns;
        self->mTime = 0;
        PickupToGround(self);
        self->mHeight = self->mHeightTo;
        break;
    case 1:
        SoundPlay(SoundPanAt(&self->mControl.mPosition, 1), 63, 13);
        self->mSpin.y = 32;
        PickupRise(self);
        break;
    case 2:
        SoundPlay(SoundPanAt(&self->mControl.mPosition, 1), 63, 13);
        self->mState = kPickupFalls;
        PickupSpinAnyhow(self);
        self->mSpin.y = 128;
        self->mSpinBefore = self->mSpin.y;
        self->mControl.mTurn.x = Random() & 0xFFF;
        self->mControl.mTurn.y = Random() & 0xFFF;
        self->mControl.mTurn.z = 0;
        break;
    }
    self->mCode = 0;
    self->mFunction = 0;
    if (ScriptFind('x')) {
        self->mCode = ScriptNextNumber();
    } else if (ScriptFind('e')) {
        self->mFunction = ScriptNextNumber();
    }
    self->mLostFunction = 0;
    if (ScriptFind('z')) {
        self->mLostFunction = ScriptNextNumber();
    }
    if (ScriptFind('o')) {
        s32 mode = ScriptNextNumber();

        if (self->mObject != NULL) {
            self->mObject->mLights.mMode = mode;
            ObjectSetKind(self->mObject, (s16)mode);
        }
        if (self->mShadow != NULL) {
            self->mShadow->mLights.mMode = mode;
            ObjectSetKind(self->mShadow, (s16)mode);
        }
        if (self->mSecond != NULL) {
            self->mSecond->mLights.mMode = mode;
            ObjectSetKind(self->mSecond, (s16)mode);
        }
    }
    return 1;
}

static void PickupSparklesInit(Pickup* self, Prim* prim, Texture* texture) {
    PrimSprite* a;
    PrimSprite* b;
    s32 i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    a = prim->mVertices[0];
    b = prim->mVertices[1];
    for (i = 0; i < kSparkles; i++) {
        a->u0 = b->u0 = 0;
        a->v0 = b->v0 = 0;
        a->u1 = b->u1 = 4096;
        a->v1 = b->v1 = 4096;
        a->mWidth = b->mWidth = 100;
        a->mHeight = b->mHeight = 100;
        a->r = b->r = 92;
        a->g = b->g = 92;
        a->b = b->b = 92;
        a->a = b->a = 24;
        a++;
        b++;
    }
}

static s32 PickupInit(Pickup* self, s32 name, s32 map) {
    Control* control;
    Matrix matrix;

    self->mIsThrown = 0;
    self->mCanBeLost = 1;
    self->mWasRefused = 0;
    self->mRefusedTime = 0;
    self->mIsTaken = 0;
    self->mTextState = 0;
    self->mTextTime = 0;
    self->x6c_ = 0;
    self->mNoShadow = 0;
    self->mName = name;
    self->mMap = map;
    self->mScale = 1.0f;
    if (!self->mIsMade && ScriptFind('m')) {
        self->mMap = MapBitOfName(ScriptNextNumber());
    }
    self->mGroups = CurrentTexture(self->mMap);
    self->mGrounds = MapsGrounds(map);
    control = &self->mControl;
    if (fn_7F022FB4(control, self->mName, self->mMap, 0) < 0) {
        return -1;
    }
    fn_7F023FCC(control);
    if (!self->mIsMade) {
        if (!PickupReadOptions(self)) {
            return -1;
        }
    } else {
        self->mTitle = sNoTitle;
        self->mControl.mPosition = self->mPlaceFrom;
    }
    fn_7F023EA8(control);
    {
        s32 radius = self->mRadius;

        fn_7F023F7C(control, radius, radius, radius);
    }
    control->x9c_ = 0x10;
    control->xb4_ = 0x10;
    control->mFlags |= 0x30;
    fn_7F023170(control);
    self->mGroundNormal.x = self->mControl.mFloor->mNormalX;
    self->mGroundNormal.y = self->mControl.mFloor->mNormalY;
    self->mGroundNormal.z = self->mControl.mFloor->mNormalZ;
    self->mShadowHeight = 5.0f + self->mControl.mGround;
    if (self->mMode == 1) {
        control->mStep.x = 0.0f;
        control->mStep.y = 0.2f * (80.0f * Random01()) + 64.0f;
        control->mStep.z = 0.0f;
    } else if (self->mMode == 2) {
        if (0.0f == self->mWay.w) {
            Vec4 way;
            Angles angles;

            way.x = 0.0f;
            way.y = 0.0f;
            if (self->mNumber == -1) {
                way.z = 0.2f * (80.0f * Random01()) + 64.0f;
                angles.x = -((Random() & 0x1FF) + 0x300);
            } else {
                way.z = 0.2f * (70.0f * Random01()) + 56.0f;
                angles.x = -((Random() & 0x7F) + 0x3C0);
            }
            angles.y = Random() & 0xFFF;
            angles.z = 0;
            TransformMake(&lbl_7F493220, &angles);
            TransformPoints(&way, &control->mStep, 1);
        } else {
            VecNormalize(&self->mWay, &self->mWay);
            PSVEC4Scale(&self->mWay, &control->mStep, 0.2f * (80.0f * Random01()) + 64.0f);
        }
    } else {
        control->mStep.x = 0.0f;
        control->mStep.y = 0.0f;
        control->mStep.z = 0.0f;
    }
    ObjectShow(self->mObject);
    ObjectSetLighting(self->mObject, &self->mLight);
    ObjectShow(self->mShadow);
    ObjectSetLighting(self->mShadow, &sShadowLight);
    if (self->mSecond != NULL) {
        ObjectShow(self->mSecond);
    }
    if (self->mSecond != NULL) {
        ObjectSetLighting(self->mSecond, &self->mLight);
    }
    self->mBounces = 0;
    self->mAge = 0;
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TransformGet2(&matrix);
    PickupShadowMatrix(self, &self->mShadowMatrix, &matrix);
    LightsAt(&self->mControl.mPosition, &self->mLight, &self->mObject->mLights);
    if (self->mSparkles) {
        Prim* prim;
        Texture* texture = TextureFind(0x75FFA1);

        prim = self->mPrim = PrimNew(0xA0004, 1, kSparkles, 0);
        if (prim == NULL) {
            return -1;
        }
        PickupSparklesInit(self, prim, texture);
        prim->mFlags &= ~kNotShown;
    }
    if (!self->mSparkles) {
        self->mLife = 1800;
    } else {
        self->mLife = 7200;
    }
    return 0;
}

static void* NewPickupKind(s32 name, s32 where, s32 kind) {
    Pickup* self;

    if (kind == 1) {
        self = ActorNew(6, 0x2000, sizeof(Pickup), 0);
    } else {
        self = ActorNew(8, 0x1000, sizeof(Pickup), 0);
    }
    if (self != NULL) {
        ActorSetFuncs(self, PickupUpdate, PickupEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mIsMade = 0;
        self->mWay = lbl_7F493220;
        self->mWay.w = 0.0f;
        if (PickupInit(self, name, where) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewPickup(s32 name, s32 where) {
    return NewPickupKind(name, where, 0);
}

/* The same on another list, and it doesn't need so much free memory. */
void* NewPickupAlways(s32 name, s32 where) {
    return NewPickupKind(name, where, 1);
}

/* r5 is not used. Then its two models and the one of its shadow, the place, AnyTake's three numbers, the mode, the way it is thrown
 * (or NULL) and the script's function for when it is taken. */
void* fn_7F1C62E0(s32 name, s32 map, s32 r5, s32 object, s32 shadow, s32 second, Vec4* at, s32 kind, f32 height, s32 which, s32 count,
                  s32 mode, Vec4* way, s32 function) {
    Pickup* self = ActorNew(8, 0x1000, sizeof(Pickup), 0);
    Model* model;

    if (self != NULL) {
        ActorSetFuncs(self, PickupUpdate, PickupEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mIsMade = 1;
        self->mNumber = -1;
        self->mText = -1;
        model = ResourceGet(ResourceId(object, 'k'));
        if (model == NULL) {
            return NULL;
        }
        self->mObject = ObjectNew(model, 0x110, 0);
        model = ResourceGet(ResourceId(shadow, 'k'));
        if (model == NULL) {
            return NULL;
        }
        self->mShadow = ObjectNew(model, 0x12, 0);
        MEASURE(self, model);
        model = ResourceGet(ResourceId(second, 'k'));
        if (model == NULL) {
            return NULL;
        }
        self->mSecond = ObjectNew(model, 0x110, 0);
        self->mCanBeLost = 1;
        self->mPlaceFrom.x = at->x;
        self->mPlaceFrom.y = 1.0f + at->y;
        self->mPlaceFrom.z = at->z;
        self->mPlaceFrom.w = 1.0f;
        self->mHeightTo = height;
        self->mKind = kind;
        self->mWhich = which;
        self->mCount = count;
        self->mMode = mode;
        switch (self->mMode) {
        case 0:
        default:
            self->mSpin.y = 32;
            PickupRise(self);
            break;
        case 1:
            SoundPlay(SoundPanAt(&self->mControl.mPosition, 1), 63, 13);
            self->mSpin.y = 32;
            PickupRise(self);
            break;
        case 2:
            SoundPlay(SoundPanAt(&self->mControl.mPosition, 1), 63, 13);
            self->mState = kPickupFalls;
            PickupSpinAnyhow(self);
            self->mSpin.y = 128;
            self->mSpinBefore = self->mSpin.y;
            self->mControl.mTurn.x = Random() & 0xFFF;
            self->mControl.mTurn.y = Random() & 0xFFF;
            self->mControl.mTurn.z = 0;
            break;
        }
        self->mCode = 0;
        self->mFunction = function;
        self->mLostFunction = 0;
        if (way == NULL) {
            self->mWay = lbl_7F493220;
            self->mWay.w = 0.0f;
        } else {
            self->mWay = *way;
            self->mWay.w = 1.0f;
        }
        if (PickupInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* A script's command: from how far they can be taken. */
s32 PickupReachCommand(void) {
    if (ScriptMore() == NULL) {
        return -1;
    }
    gPickupReach.x = ScriptNextNumber();
    gPickupReach.y = ScriptNextNumber();
    gPickupReach.z = ScriptNextNumber();
    return 1;
}
