#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/LimbSnow.h"
#include "Game/PointTools.h"
#include "Game/PrimTools.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Flakes that come off eight places of a figure. Every one is drawn twice, in its color and a little beside it in a darker one. */

enum {
    kLimbs = 8,
    kMostPoints = 32,
    kFlakeLimit = 2,                /* new ones at a limb in a frame */
    kLimbSnowTurned = 2,            /* mKind: the third set of limbs */
    kLimbSnowLegs = 4,              /* the fourth (a guess: the name) */
    kEndFrames = 360
};

typedef struct LimbSnow {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30  messages: 0: for 180 frames, 1: no new flakes, 2: none, and it ends, 3: on again, 4: gone */
    Message* mMessages;             /* 0x34 */
    s32 mLimbs;                     /* 0x38  which set */
    s32 mRests;                     /* 0x3C  no new flakes */
    s32 mTimeToRest;                /* 0x40 */
    s32 mEnds;                      /* 0x44  the same, and then it is gone */
    s32 mTimeToEnd;                 /* 0x48 */
    s16 x4c_;                       /* 0x4C */
    Control* mControl;              /* 0x50 */
    Vec4* mSteps;                   /* 0x54  for each limb: how it moved, */
    Vec4* mPlaces;                  /* 0x58  where it was */
    Vec4* mOldSteps;                /* 0x5C  and how it moved a frame earlier */
    s16* mMade;                     /* 0x60  for each limb: new flakes in this frame, */
    s16* mWanted;                   /* 0x64  and how many there may be */
    s16* mLives;                    /* 0x68  for each flake: frames left */
    Vec4* mSpeeds;                  /* 0x6C */
    s32 mControlName;               /* 0x70 */
    s16 mPieces, mPoints;           /* 0x74  the prims' */
    s16 x78_, x7a_;                 /* 0x78  nobody reads them */
    s32 mTime;                      /* 0x7C  until it ends by itself; <= 0: it doesn't */
    f32 mSize, mSizeRange;          /* 0x80 */
    u32 mColor;                     /* 0x88  r, g, b, a from the top */
    u32 mDarkColor;                 /* 0x8C  only a counts */
    s32 mMinFrames, mMaxFrames;     /* 0x90 */
    s32 mIsGiven;                   /* 0x98  mControl isn't looked up by its name */
    s32 mKind;                      /* 0x9C */
    Prim* mPrim;                    /* 0xA0 */
    Prim* mDarker;                  /* 0xA4  with the same points */
    PrimSprite* mDarkSprites[2];    /* 0xA8 */
} LimbSnow;
CHECK_SIZEOF(LimbSnow, 0xB0);

/* Numbers of a body's parts: usual, while Snake looks out of his eyes, and by mKind. */
static u16 sLimbs[4][kLimbs] = {
    {19, 15, 10, 6, 18, 14, 9, 5},
    {19, 15, 19, 15, 19, 15, 19, 15},
    {19, 15, 17, 13, 12, 11, 7, 3},
    {17, 13, 2, 1, 12, 11, 7, 3}
};

#define LIMB_AT(control, i) (&(control)->mBody->mObject->mParts[sLimbs[self->mLimbs][i]].mMatrix.mRow[3])

static void LimbSnowMessages(LimbSnow* self) {
    Message* message;
    s32 count;

    count = MessagesFor(self->mName, &self->mMessages);
    message = self->mMessages;
    while (count-- > 0) {
        switch (message->mWords[0]) {
        case 0:
            self->mRests = 0;
            self->mTimeToRest = 180;
            break;
        case 1:
            self->mRests = 1;
            break;
        case 2:
            self->mRests = 0;
            self->mEnds = 1;
            self->mTimeToEnd = kEndFrames;
            break;
        case 3:
            self->mRests = 0;
            self->mEnds = 0;
            self->mTimeToEnd = self->mMaxFrames;
            self->mPrim->mFlags &= ~0x3000;
            self->mDarker->mFlags &= ~0x3000;
            break;
        case 4:
            ActorEnd(self);
            break;
        }
        message++;
    }
}

static void LimbSnowMove(LimbSnow* self) {
    s32 i;
    s32 k;
    s32 limb;
    s16* life;
    Vec4* speed;
    Vec4* to;
    PrimSprite* sprite;
    PrimSprite* dark;
    Vec4* from;
    PrimSprite* oldSprite;
    PrimSprite* oldDark;
    Vec4* points;
    PrimSprite* sprites;
    PrimSprite* darks;
    s32 darkAlpha;
    s32 alpha;
    Control* control;
    s32 buffer, old;

    control = self->mControl;
    alpha = self->mColor & 0xFF;
    darkAlpha = self->mDarkColor & 0xFF;
    PrimUseTexture(self->mPrim, gTextureSet);
    PrimUseTexture(self->mDarker, gTextureSet);
    old = self->mPrim->mBuffer;
    self->mPrim->mBuffer ^= 1;
    self->mDarker->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    from = self->mPrim->mPoints[old];
    oldSprite = self->mPrim->mVertices[old];
    oldDark = self->mDarker->mVertices[old];
    points = self->mPrim->mPoints[buffer];
    sprites = self->mPrim->mVertices[buffer];
    darks = self->mDarker->mVertices[buffer];
    life = self->mLives;
    speed = self->mSpeeds;
    limb = 0;
    for (i = 0; i < self->mPieces; i++) {
        to = points;
        sprite = sprites;
        dark = darks;
        for (k = 0; k < self->mPoints; k++) {
            if (*life > 0) {
                PSVEC4Add(from, speed, to);
                speed->y += 0.4f * kGravity * oldSprite->mWidth / self->mSize;
                --*life;
                sprite->a = oldSprite->a;
                dark->a = oldDark->a;
            } else if (SnakeStatus(3, 0) == 0 && !self->mEnds && !self->mRests && limb < kLimbs) {
                if (self->mMade[limb] < self->mWanted[limb]) {
                    PointBetween(to, LIMB_AT(control, limb), &self->mPlaces[limb], Random01());
                    to->x += 30.0f * RandomBothWays();
                    to->y += 30.0f * RandomBothWays();
                    to->z += 30.0f * RandomBothWays();
                    *speed = self->mSteps[limb];
                    PointBetween(speed, &self->mSteps[limb], &self->mOldSteps[limb], Random01());
                    speed->x += 5.0f * RandomBothWays();
                    speed->y += 5.0f * RandomBothWays();
                    speed->z += 5.0f * RandomBothWays();
                    *life = self->mMinFrames + rand() % (self->mMaxFrames - self->mMinFrames + 1);
                    sprite->a = alpha;
                    dark->a = darkAlpha;
                    self->mMade[limb]++;
                }
                if (self->mMade[limb] >= self->mWanted[limb]) {
                    limb++;
                }
            } else {
                to = from;          /* the pointer: from here on the flakes of this piece go back into the old points */
                dark->a = 0;
                sprite->a = 0;
            }
            to++;
            from++;
            sprite++;
            oldSprite++;
            dark++;
            oldDark++;
            life++;
            speed++;
        }
        points += self->mPoints;
        sprites += self->mPoints;
        darks += self->mPoints;
    }
    if (!self->mEnds && self->mTime > 0) {
        self->mTime--;
        if (self->mTime == 0) {
            self->mRests = 0;
            self->mEnds = 1;
            self->mTimeToEnd = kEndFrames;
        }
    }
}

static void LimbSnowUpdate(LimbSnow* self) {
    Control* control;
    s32 i;
    Control* figure;
    s16* made;
    s16* wanted;
    Vec4* step;
    Vec4* place;
    Vec4* oldStep;
    f32 length;

    if (!self->mIsGiven) {
        control = self->mControl = ControlFind(self->mControlName);
        if (control == NULL) {
            ActorEnd(self);
            return;
        }
    } else {
        control = self->mControl;
        if ((control == NULL) | (control->mBody == NULL) | (control->mBody->mObject == NULL)) {
            ActorEnd(self);
            return;
        }
    }
    if ((control->mBody->mObject->mFlags & 0x1000) && (control->mBody->mObject->mFlags & 0x2000)) {
        BodyShadow* shadow = control->mBody->mShadow;

        if (shadow != NULL) {
            if ((shadow->mFlags & 0x100) && (shadow->mFlags & 0x200)) {
                self->mPrim->mFlags |= 0x3000;
                self->mDarker->mFlags |= 0x3000;
            } else {
                self->mPrim->mFlags &= ~0x3000;
                self->mDarker->mFlags &= ~0x3000;
            }
        } else {
            self->mPrim->mFlags |= 0x3000;
            self->mDarker->mFlags |= 0x3000;
        }
    } else {
        self->mPrim->mFlags &= ~0x3000;
        self->mDarker->mFlags &= ~0x3000;
    }
    if (self->mKind & kLimbSnowTurned) {
        self->mLimbs = 2;
    } else if (self->mKind & kLimbSnowLegs) {
        self->mLimbs = 3;
    } else if (SnakeStatus(3, 0)) {
        self->mLimbs = 1;
    } else {
        self->mLimbs = 0;
    }
    figure = self->mControl;
    made = self->mMade;
    wanted = self->mWanted;
    step = self->mSteps;
    place = self->mPlaces;
    oldStep = self->mOldSteps;
    for (i = 0; i < kLimbs; i++) {
        *oldStep = *step;
        PSVEC4Subtract(LIMB_AT(figure, i), place, step);
        length = WayLength(step);
        if (length >= 60.0f) {
            PSVEC4Scale(step, step, 60.0f / length);
        }
        *made = 0;
        *wanted = (s32)(5.0f * length / 60.0f) + rand() % 2;
        if (*wanted >= kFlakeLimit) {
            *wanted = kFlakeLimit;
        }
        made++;
        wanted++;
        step++;
        place++;
        oldStep++;
    }
    LimbSnowMessages(self);
    LimbSnowMove(self);
    place = self->mPlaces;
    for (i = 0; i < kLimbs; i++) {
        *place++ = *LIMB_AT(control, i);
    }
    if (!self->mRests && self->mTimeToRest > 0) {
        self->mTimeToRest--;
        if (self->mTimeToRest == 0) {
            self->mRests = 1;
        }
    }
    if (self->mEnds && self->mTimeToEnd > 0) {
        self->mTimeToEnd--;
        if (self->mTimeToEnd == 0) {
            ActorEnd(self);
        }
    }
}

static void LimbSnowEnd(LimbSnow* self) {
    self->mPrim = PrimEnd(self->mPrim);
    self->mDarker = PrimEnd(self->mDarker);
    if (self->mSteps != NULL) {
        GV_FreeMemory(self->mSteps);
    }
    if (self->mPlaces != NULL) {
        GV_FreeMemory(self->mPlaces);
    }
    if (self->mOldSteps != NULL) {
        GV_FreeMemory(self->mOldSteps);
    }
    if (self->mMade != NULL) {
        GV_FreeMemory(self->mMade);
    }
    if (self->mWanted != NULL) {
        GV_FreeMemory(self->mWanted);
    }
    if (self->mLives != NULL) {
        GV_FreeMemory(self->mLives);
    }
    if (self->mSpeeds != NULL) {
        GV_FreeMemory(self->mSpeeds);
    }
    if (self->mDarkSprites[0] != NULL) {
        GV_FreeMemory(self->mDarkSprites[0]);
    }
    if (self->mDarkSprites[1] != NULL) {
        GV_FreeMemory(self->mDarkSprites[1]);
    }
}

static s32 LimbSnowFill(LimbSnow* self, Texture* texture) {
    s32 i;
    PrimSprite* sprites = self->mPrim->mVertices[0];
    PrimSprite* sprites2 = self->mPrim->mVertices[1];
    PrimSprite* darks = self->mDarker->mVertices[0];
    PrimSprite* darks2 = self->mDarker->mVertices[1];
    u8 r = (self->mColor & 0xFF000000) >> 24;
    u8 g = (self->mColor & 0xFF0000) >> 16;
    u8 b = (self->mColor & 0xFF00) >> 8;
    u8 a = self->mColor & 0xFF;
    s32 k;
    PrimSprite* sprite;
    Vec4* point;
    Vec4* point2;

    for (i = 0; i < self->mPieces; i++) {
        sprite = sprites;
        for (k = 0; k < self->mPoints; k++) {
            sprite->mHeight = sprite->mWidth = self->mSizeRange * Random01() + self->mSize;
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->r = r;
            sprite->g = g;
            sprite->b = b;
            sprite->a = a;
            sprite++;
        }
        memcpy(sprites2, sprites, self->mPoints * sizeof(PrimSprite));
        memcpy(darks, sprites, self->mPoints * sizeof(PrimSprite));
        memcpy(darks2, sprites, self->mPoints * sizeof(PrimSprite));
        sprites += self->mPoints;
        sprites2 += self->mPoints;
        darks += self->mPoints;
        darks2 += self->mPoints;
    }
    point = self->mPrim->mPoints[0];
    point2 = self->mPrim->mPoints[1];
    for (i = 0; i < self->mPieces; i++) {
        for (k = 0; k < self->mPoints; k++) {
            *point++ = lbl_7F493220;
            *point2++ = lbl_7F493220;
        }
    }
    darks = self->mDarker->mVertices[0];
    darks2 = self->mDarker->mVertices[1];
    for (i = 0; i < self->mPieces; i++) {
        for (k = 0; k < self->mPoints; k++) {
            darks2->r = darks->r = 0;
            darks2->g = darks->g = 0;
            darks2->b = darks->b = 0;
            darks2->a = darks->a = 0;
            darks++;
            darks2++;
        }
    }
    return 0;
}

static s32 LimbSnowInit(LimbSnow* self, s32 name, s32 map) {
    Texture* texture;
    Control* control;
    Vec4* step;
    Vec4* place;
    Vec4* oldStep;
    s32 i;

    self->mLimbs = 0;
    self->mRests = 0;
    self->mEnds = 0;
    self->mTimeToEnd = 0;
    self->x4c_ = 0;
    if ((self->mMade = GV_AllocMemory(kLimbs * sizeof(s16))) == NULL) {
        return -1;
    }
    MemClear(self->mMade, kLimbs * sizeof(s16));
    if ((self->mWanted = GV_AllocMemory(kLimbs * sizeof(s16))) == NULL) {
        return -1;
    }
    MemClear(self->mWanted, kLimbs * sizeof(s16));
    if ((self->mSteps = GV_AllocMemory(kLimbs * sizeof(Vec4))) == NULL) {
        return -1;
    }
    MemClear(self->mSteps, kLimbs * sizeof(Vec4));
    if ((self->mPlaces = GV_AllocMemory(kLimbs * sizeof(Vec4))) == NULL) {
        return -1;
    }
    MemClear(self->mPlaces, kLimbs * sizeof(Vec4));
    if ((self->mOldSteps = GV_AllocMemory(kLimbs * sizeof(Vec4))) == NULL) {
        return -1;
    }
    MemClear(self->mOldSteps, kLimbs * sizeof(Vec4));
    if (!self->mIsGiven) {
        self->mControl = ControlFind(self->mControlName);
        if (self->mControl == NULL) {
            return -1;
        }
    }
    control = self->mControl;
    step = self->mSteps;
    place = self->mPlaces;
    oldStep = self->mOldSteps;
    for (i = 0; i < kLimbs; i++) {
        *step = lbl_7F493220;
        *place++ = *LIMB_AT(control, i);
        *oldStep++ = *step++;
    }
    if ((self->mLives = GV_AllocMemory(self->mPieces * sizeof(s16) * self->mPoints)) == NULL) {
        return -1;
    }
    MemClear(self->mLives, self->mPieces * sizeof(s16) * self->mPoints);
    if ((self->mSpeeds = GV_AllocMemory(self->mPieces * sizeof(Vec4) * self->mPoints)) == NULL) {
        return -1;
    }
    MemClear(self->mSpeeds, self->mPieces * sizeof(Vec4) * self->mPoints);
    if ((self->mDarkSprites[0] = GV_AllocMemory(self->mPieces * sizeof(PrimSprite) * self->mPoints)) == NULL) {
        return -1;
    }
    MemClear(self->mDarkSprites[0], self->mPieces * sizeof(PrimSprite) * self->mPoints);
    if ((self->mDarkSprites[1] = GV_AllocMemory(self->mPieces * sizeof(PrimSprite) * self->mPoints)) == NULL) {
        return -1;
    }
    MemClear(self->mDarkSprites[1], self->mPieces * sizeof(PrimSprite) * self->mPoints);
    if (self->mKind & (kLimbSnowTurned | kLimbSnowLegs)) {
        texture = TextureFind(0x68CB1A);
    } else {
        texture = TextureFind(0x46D73B);
    }
    self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSprites, self->mPieces, self->mPoints, 0);
    if (self->mPrim == NULL) {
        return -1;
    }
    PrimSetTexture(self->mPrim, texture);
    self->mPrim->mAlpha = 0x48;
    self->mDarker = PrimNew(kPrimBlended | kPrimTextured | kPrimNoBuffers | kPrimSprites, self->mPieces, self->mPoints, 0);
    if (self->mDarker == NULL) {
        return -1;
    }
    PrimSetBuffers(self->mDarker, self->mPrim->mPoints[0], self->mPrim->mPoints[1], self->mDarkSprites[0], self->mDarkSprites[1]);
    PrimSetTexture(self->mDarker, texture);
    self->mDarker->mAlpha = 0x42;
    self->mDarker->mMatrix.mRow[0].w = 10.0f;       /* a guess: the last row's x was meant */
    LimbSnowFill(self, texture);
    LimbSnowMessages(self);
    return 0;
}

#define BEGIN(self)                                                                 \
    ActorSetFuncs(self, (ActorFunc)LimbSnowUpdate, (ActorFunc)LimbSnowEnd);         \
    self->mActor.mFlags |= 0x80;                                                    \
    self->mActor.mSibling = NULL;                                                   \
    self->mActor.mOwner = NULL;                                                     \
    self->mActor.mChild = NULL;                                                     \
    self->mActor.mMessage = ActorDefaultMessage

void* NewLimbSnow(s32 name, s32 control, s16 r5, s16 r6, s16 pieces, s16 points, s32 color, s32 darkColor, f32 size, f32 sizeRange,
                  s32 minFrames, s32 maxFrames, s32 time, s32 kind) {
    LimbSnow* self = ActorNew(9, kActorNoLowMemory, sizeof(LimbSnow), 0);

    if (self != NULL) {
        BEGIN(self);
        self->mName = name;
        self->mControlName = control;
        self->mPieces = pieces;
        self->mPoints = points;
        if (self->mPoints > kMostPoints) {
            self->mPoints = kMostPoints;
        }
        self->x78_ = r5;
        self->x7a_ = r6;
        self->mSize = size;
        self->mSizeRange = sizeRange;
        self->mColor = color;
        self->mDarkColor = darkColor;
        self->mMinFrames = minFrames;
        self->mMaxFrames = maxFrames;
        self->mTime = time;
        self->mIsGiven = 0;
        self->mKind = kind;
        if (LimbSnowInit(self, name, gTextureSet) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewLimbSnowScript(s32 name, s32 script) {
    LimbSnow* self = ActorNew(9, kActorNoLowMemory, sizeof(LimbSnow), 0);

    if (self != NULL) {
        BEGIN(self);
        self->mName = name;
        self->mControlName = ScriptNumber('n', NameHash("\xA4\xC6\xA4\xB9\xA4\xC6\xA4\xB9"));     /* "test test" */
        self->mPieces = ScriptNumber('p', 12);
        self->mPoints = ScriptNumber('v', 32);
        if (self->mPoints > kMostPoints) {
            self->mPoints = kMostPoints;
        }
        self->x78_ = ScriptNumber('o', 0);
        self->x7a_ = ScriptNumber('a', 32);
        self->mTime = ScriptNumber('t', -1);
        self->mSize = ScriptNumber('b', 10);
        self->mSizeRange = ScriptNumber('s', 10);
        self->mColor = ScriptNumber('r', 0x40404040);
        self->mDarkColor = ScriptNumber('g', 0x30303040);
        self->mMinFrames = ScriptNumber('l', 30);
        self->mMaxFrames = ScriptNumber('m', 40);
        self->mIsGiven = 0;
        self->mKind = 1;
        if (LimbSnowInit(self, name, script) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewLimbSnowOn(s32 name, Control* control, s16 r5, s16 r6, s16 pieces, s16 points, s32 time, f32 size, f32 sizeRange,
                    u32 color, u32 darkColor, s32 minFrames, s32 maxFrames) {
    LimbSnow* self = ActorNew(9, kActorNoLowMemory, sizeof(LimbSnow), 0);

    if (self != NULL) {
        BEGIN(self);
        self->mName = name;
        self->mControlName = NameHash("\xA4\xC6\xA4\xB9\xA4\xC6\xA4\xB9");
        self->mControl = control;
        self->mPieces = pieces;
        self->mPoints = points;
        if (self->mPoints > kMostPoints) {
            self->mPoints = kMostPoints;
        }
        self->x78_ = r5;
        self->x7a_ = r6;
        self->mTime = time;
        self->mSize = size;
        self->mSizeRange = sizeRange;
        self->mColor = color;
        self->mDarkColor = darkColor;
        self->mMinFrames = minFrames;
        self->mMaxFrames = maxFrames;
        self->mIsGiven = 1;
        self->mKind = 1;
        if (LimbSnowInit(self, name, gTextureSet) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
