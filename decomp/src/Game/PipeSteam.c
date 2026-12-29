#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/HitEffects.h"
#include "Game/Items.h"
#include "Game/LensDrops.h"
#include "Game/PipeSteam.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"

/* Steam out of a hole in a pipe: 32 puffs that fly off one after the other, grow, and begin again until the time is over. All jets together
   may cover only so much of the picture: what is too much is left out. */

#define PIECES 2
#define PUFFS 16                    /* in each piece */
#define PUFF_FRAMES 32
#define MOST_COVERED 40.0f          /* the picture itself is 4: from -1 to 1 */
#define TWO_PI (2.0f * 3.1415937f)

enum { kItemKey = 42 };             /* the card key that changes with the heat (a guess) */

enum {                              /* mKind */
    kSteamPlain = 1,
    kSteamColored = 2,
    kSteamHurts = 3,
    kSteamLong = 4,
    kSteamOther = 10                /* nobody makes it here; it has two more effects */
};

enum { kHurtsLater = 1, kHurtsOften = 2 };      /* mHurts */

typedef struct PipeSteam {
    Actor mActor;                   /* 0x000 */
    u8 x30_[4];
    Prim* mPrim;                    /* 0x034 */
    Matrix mMatrix;                 /* 0x038 */
    f32 r, g, b, a;                 /* 0x078 */
    Vec4 mPlace;                    /* 0x088 */
    Vec4 mSpeeds[PIECES * PUFFS];   /* 0x098  w: how big the puff is now */
    s32 mLives[PIECES * PUFFS];     /* 0x298 */
    s32 x318_;                      /* 0x318 */
    s32 mAge;                       /* 0x31C */
    u8 x320_[8];
    s32 mFrames;                    /* 0x328 */
    s32 mHurts;                     /* 0x32C */
    Vec4 mSize;                     /* 0x330  of the targets */
    Target mTarget;                 /* 0x340 */
    TargetDamage mDamage;           /* 0x400 */
    Target mTarget2;                /* 0x420 */
    TargetDamage mDamage2;          /* 0x4E0 */
    s32 mKind;                      /* 0x500 */
    s32 mIsShort;                   /* 0x504  something is in its way */
    s32 mPipe;                      /* 0x508  0 or 1: NewPipeSteam1, 2; -1: another */
    u8 x50c_[4];
} PipeSteam;
CHECK_SIZEOF(PipeSteam, 0x510);

typedef struct Covered {
    f32 mArea;                      /* 0x0 */
    PrimSprite* mSprite;            /* 0x4  NULL: behind the eye */
} Covered;

static s32 sSound;                  /* the sounds take turns */
static u8 sIsPipe1;                 /* which kind of pipe was shot last */
static f32 sCoveredBefore;          /* by all jets in the last frame */
static f32 sCovered;                /* and up to now in this one */
static s32 sFrame;

#define ABS(x) ((x) < 0.0f ? -(x) : (x))

/* How much of the picture each sprite covers; returns the sum. */
static f32 PipeSteamCovers(Covered* covered, s32 count, Vec4* points, PrimSprite* sprites) {
    Matrix projection;
    Matrix view;
    Vec4 middle;
    Vec4 corner;
    f32 x, y, area;
    f32 sum;

    projection = gChannels[0].mProjection;
    view = gChannels[0].mView;
    sum = 0.0f;
    while (count != 0) {
        TransformSet(&view);
        TransformPoints(points, &middle, 1);
        if (middle.z < 0.0f) {
            corner.x = middle.x + sprites->mWidth;
            corner.y = middle.y + sprites->mHeight;
            corner.z = middle.z;
            corner.w = middle.w;
            TransformSet(&projection);
            TransformPoints(&middle, &middle, 1);
            TransformPoints(&corner, &corner, 1);
            corner.x /= corner.w;
            corner.y /= corner.w;
            corner.z /= corner.w;
            middle.x /= middle.w;
            middle.y /= middle.w;
            middle.z /= middle.w;
            x = ABS(corner.x - middle.x);
            y = ABS(corner.y - middle.y);
            area = x * y;
            covered->mArea = area;
            sum += area;
            covered->mSprite = sprites;
        } else {
            covered->mArea = 0.0f;
            covered->mSprite = NULL;
        }
        points++;
        sprites++;
        covered++;
        count--;
    }
    return sum;
}

static void PipeSteamUpdate(PipeSteam* self) {
    Covered covered[PIECES * PUFFS];
    PrimSprite* sprite;
    Vec4* speed;
    Vec4* point;
    Vec4* before;
    s32 piece, i;
    s32 ended, number;
    s32* life;
    s32 size, grows, most;
    Covered* cover;
    Vec4* firstPoint;
    PrimSprite* firstSprite;
    s32 left;
    f32 sum, over;

    sum = 0.0f;
    switch (self->mKind) {
    case 0:
    default:
        size = 100;
        grows = 10;
        most = 600;
        break;
    case kSteamPlain:
        size = 100;
        grows = 10;
        most = 1000;
        break;
    case kSteamColored:
    case kSteamLong:
        size = 100;
        grows = 25;
        most = 1500;
        break;
    case kSteamHurts:
        size = 100;
        grows = 15;
        most = 3000;
        break;
    case kSteamOther:
        size = 100;
        grows = 25;
        most = 1500;
        break;
    }
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    before = self->mPrim->mPoints[1 - self->mPrim->mBuffer];
    sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    speed = self->mSpeeds;
    life = self->mLives;
    cover = covered;
    ended = 0;
    number = 0;
    for (piece = 0; piece < PIECES; piece++) {
        firstPoint = point;
        firstSprite = sprite;
        for (i = 0; i < PUFFS; i++) {
            if (speed->w == 0.0f) {
                if (number < self->mAge) {
                    speed->w = size * Random01() + size;
                    point->x = self->mPlace.x + speed->x;
                    point->y = self->mPlace.y + speed->y;
                    point->z = self->mPlace.z + speed->z;
                    point->w = TWO_PI * Random01();
                    sprite->a = self->a;
                    *life = PUFF_FRAMES;
                }
            } else if (*life < 0) {
                ended++;
                speed->w = size * Random01() + size;
                point->x = self->mPlace.x + speed->x;
                point->y = self->mPlace.y + speed->y;
                point->z = self->mPlace.z + speed->z;
                point->w = TWO_PI * Random01();
                if (self->mAge < self->mFrames) {
                    *life = PUFF_FRAMES;
                    sprite->a = self->a;
                } else {
                    *life = PUFF_FRAMES - (self->mAge - self->mFrames);
                    if (*life > 0) {
                        sprite->a = self->a * *life / 32.0f;
                    } else {
                        sprite->a = 0;
                    }
                }
            } else {
                speed->w += grows;
                if (speed->w > most) {
                    speed->w = most;
                }
                point->x = before->x + speed->x;
                point->y = before->y + speed->y;
                point->z = before->z + speed->z;
                if (i % 2) {
                    point->w = before->w + TWO_PI / 10.0f * Random01();
                } else {
                    point->w = before->w - TWO_PI / 10.0f * Random01();
                }
                sprite->a = self->a * *life / 32.0f;
            }
            sprite->mWidth = speed->w * cosf(point->w);
            sprite->mHeight = speed->w * sinf(point->w);
            (*life)--;
            number++;
            point++;
            before++;
            speed++;
            sprite++;
            life++;
        }
        sum += PipeSteamCovers(cover, PUFFS, firstPoint, firstSprite);
        cover += PUFFS;
    }
    if (sFrame != gFrames) {
        sCoveredBefore = sCovered;
        sFrame = gFrames;
        sCovered = sum;
    } else {
        sCovered += sum;
    }
    if (sCoveredBefore >= MOST_COVERED) {
        over = (sCoveredBefore - MOST_COVERED) * (sum / sCoveredBefore);
        cover = covered;
        left = PIECES * PUFFS;
        while (over > 0.0f && left > 0) {
            if (cover->mSprite != NULL) {
                cover->mSprite->mHeight = 0;
                cover->mSprite->mWidth = 0;
                over -= cover->mArea;
            }
            cover++;
            left--;
        }
    }
    switch (self->mHurts) {
    case kHurtsLater:
        if ((gFrames & 0x1F) == 0) {
            if (ItemCount(kItemKey) != 0 && self->mPipe != -1 && (s64)self->mTarget.mHit > 0) {
                ScriptCall(sIsPipe1 ? 0xF728C8 : 0x470D79, NULL);
                self->mTarget.mHit = 0;
                self->mTarget2.mHit = 0;
            }
            TargetSetMatrix(&self->mTarget, &self->mMatrix, gTextureSet);
            TargetAdd(&self->mTarget);
            TargetSetMatrix(&self->mTarget2, &self->mMatrix, gTextureSet);
            TargetAdd(&self->mTarget2);
        }
        break;
    case kHurtsOften:
        if (gFrames % 15 == 0) {
            TargetSetMatrix(&self->mTarget, &self->mMatrix, gTextureSet);
            TargetAdd(&self->mTarget);
        }
        if (gFrames % 240 == 0) {
            TargetSetMatrix(&self->mTarget2, &self->mMatrix, gTextureSet);
            TargetAdd(&self->mTarget2);
        }
        break;
    }
    self->mAge++;
    if (ended >= PIECES * PUFFS - 1) {
        ActorEnd(self);
    }
}

static void PipeSteamEnd(PipeSteam* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void PipeSteamMakePrim(PipeSteam* self, Prim* prim, void* texture) {
    PrimSprite* sprite;
    PrimSprite* sprite2;
    s32 i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    sprite = prim->mVertices[0];
    sprite2 = prim->mVertices[1];
    for (k = 0; k < PIECES; k++) {
        for (i = 0; i < PUFFS; i++) {
            sprite->u0 = sprite2->u0 = 0;
            sprite->v0 = sprite2->v0 = 0;
            sprite->u1 = sprite2->u1 = 0x1000;
            sprite->v1 = sprite2->v1 = 0x1000;
            sprite->mWidth = sprite2->mWidth = 0;
            sprite->mHeight = sprite2->mHeight = 0;
            sprite->r = sprite2->r = self->r;
            sprite->g = sprite2->g = self->g;
            sprite->b = sprite2->b = self->b;
            sprite->a = sprite2->a = 0;
            sprite++;
            sprite2++;
        }
    }
}

static s32 PipeSteamMakeTargets(PipeSteam* self) {
    Vec4 offset;
    u64 kind;
    s32 force;

    force = 1;
    kind = 0x1400100000000000LL;
    switch (self->mKind) {
    case kSteamOther:
        kind = 0x1080100000000000LL;
        break;
    case 0:
    case kSteamPlain:
    case kSteamColored:
    case kSteamHurts:
    case kSteamLong:
        break;
    }
    if (self->mKind == kSteamLong) {
        force = 5;
    }
    self->mSize.x = self->mSize.y = 250.0f;
    self->mSize.z = 1060.0f;
    offset.x = offset.y = 0.0f;
    offset.z = -(75.0f + 0.5f * self->mSize.z);
    TargetInit(&self->mTarget, kTargetAttacks | kTargetTurned, gTextureSet, 1, &self->mSize, &offset);
    TargetSetDamage(&self->mTarget, &self->mDamage, 3, 0xFF, 1, force, &lbl_7F493220);
    TargetSetKind(&self->mTarget, kind);
    TargetSetName(&self->mTarget, 1000);
    TargetSetMatrix(&self->mTarget, &self->mMatrix, gTextureSet);
    TargetAdd(&self->mTarget);
    TargetInit(&self->mTarget2, kTargetAttacks | kTargetTurned, gTextureSet, 2, &self->mSize, &offset);
    TargetSetDamage(&self->mTarget2, &self->mDamage2, 3, 0xFF, 1, force, &lbl_7F493220);
    TargetSetKind(&self->mTarget2, kind);
    TargetSetName(&self->mTarget2, 1000);
    TargetSetMatrix(&self->mTarget2, &self->mMatrix, gTextureSet);
    TargetAdd(&self->mTarget2);
    return 0;
}

void* fn_7F22D458(const Matrix* at);      /* an actor, for steam of kind 10 only: more on the picture (a guess) */

/* The cosine between two directions. */
static f32 DirectionsMeet(const Vec4* a, const Vec4* b);

#define NEXT_SOUND(first)           \
    switch (sSound) {               \
    case 0:                         \
        sound = first;              \
        sSound++;                   \
        break;                      \
    case 1:                         \
    default:                        \
        sSound = 0;                 \
        sound = first + 1;          \
        break;                      \
    }

static s32 PipeSteamInit(PipeSteam* self, const Matrix* at, Vec4* way) {
    Vec4 direction;
    Vec4 to;
    Vec4 from;
    Angles puffTurn;
    Angles turn;
    void* texture;
    Prim* prim;
    s32 k, i;
    Vec4* speed;
    Vec4* point;
    Vec4* point2;
    s32* life;
    s32 sound;

    sound = -1;
    VecNormalize(way, &direction);
    PSVEC4Scale(&direction, &to, 100.0f);
    PSVEC4Add(&at->mRow[3], &to, &from);
    PSVEC4Scale(&direction, &to, 1000.0f);
    PSVEC4Add(&from, &to, &to);
    self->mPipe = -1;
    self->mIsShort = 0;
    if (fn_7F10B744(gShownGrounds, &from, &to, 0x4F, 4, 4) != 0) {
        self->mIsShort = 1;
    }
    switch (self->mKind) {
    case 0:
    case kSteamHurts:
    default:
        NEXT_SOUND(0x24F)
        break;
    case kSteamPlain:
        NEXT_SOUND(0x24D)
        break;
    case kSteamColored:
    case kSteamLong:
        NEXT_SOUND(0x24B)
        break;
    case kSteamOther:
        fn_7F22B074(&at->mRow[3]);
        fn_7F22D458(at);
        break;
    }
    if (sound != -1) {
        SoundPlayAt(sound, &at->mRow[3], self->mHurts == kHurtsLater);
    }
    self->mPlace = *(Vec4*)&at->mRow[3];
    texture = TextureFind(0x98909E);
    prim = self->mPrim = PrimNew(kPrimSpritesTurned | kPrimTextured | kPrimFog | kPrimBlended, PIECES, PUFFS, 0);
    if (prim == NULL) {
        return -1;
    }
    PipeSteamMakePrim(self, prim, texture);
    to.x = 0.0f;
    to.y = -1.0f;
    to.z = 0.0f;
    TransformSet((Matrix*)at);
    TransformDirections(&to, &to, 1);
    if (DirectionsMeet(&to, way) < 0.0f) {
        way->x *= -1.0f;
        way->y *= -1.0f;
        way->z *= -1.0f;
    }
    fn_7F1C6BF4(&lbl_7F493220, way, &turn);
    turn.x += Random() & 0xFF;
    turn.z += Random() & 0xFFF;
    TransformMake(&self->mPlace, &turn);
    TransformGet2(&self->mMatrix);
    point = self->mPrim->mPoints[0];
    point2 = self->mPrim->mPoints[1];
    speed = self->mSpeeds;
    life = self->mLives;
    for (k = 0; k < PIECES; k++) {
        for (i = 0; i < PUFFS; i++) {
            *point = self->mPlace;
            *point2 = *point;
            point->w = point2->w = TWO_PI * Random01();
            speed->x = 0.0f;
            speed->y = 0.0f;
            speed->z = -(20.0f * Random01() + 60.0f);
            if (self->mIsShort) {
                speed->z *= 0.125f;
            }
            puffTurn.x = turn.x + (Random() & 0x7F) - 0x40;
            puffTurn.y = turn.y + (Random() & 0x7F) - 0x40;
            puffTurn.z = Random() & 0xFFF;
            TransformMake(&lbl_7F493220, &puffTurn);
            TransformDirections(speed, speed, 1);
            speed->w = 0.0f;
            *life = PUFF_FRAMES;
            point++;
            point2++;
            life++;
            speed++;
        }
    }
    self->mAge = 0;
    self->x318_ = 0;
    self->mFrames = 200;
    PipeSteamMakeTargets(self);
    NewLensDrops(&self->mPlace, &turn, 200, 2.0f * VecLength(&self->mSize));
    return 0;
}

static f32 DirectionsMeet(const Vec4* a, const Vec4* b) {
    Vec4 a1;
    Vec4 b1;

    VecNormalize(a, &a1);
    VecNormalize(b, &b1);
    return PSVECDotProduct(&b1, &a1);
}

#define NEW_STEAM(self)                                                                     \
    ActorSetFuncs(self, (ActorFunc)PipeSteamUpdate, (ActorFunc)PipeSteamEnd);               \
    self->mActor.mFlags |= 0x80;                                                            \
    self->mActor.mSibling = NULL;                                                           \
    self->mActor.mOwner = NULL;                                                             \
    self->mActor.mChild = NULL;                                                             \
    self->mActor.mMessage = ActorDefaultMessage

void* NewPipeSteam(const Matrix* at, Vec4* way) {
    PipeSteam* self = ActorNew(6, kActorNoLowMemory, sizeof(PipeSteam), 0);

    if (self != NULL) {
        NEW_STEAM(self);
        self->mKind = kSteamPlain;
        self->r = 255.0f;
        self->g = 255.0f;
        self->b = 255.0f;
        self->a = 16.0f;
        if (PipeSteamInit(self, at, way) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* PipeSteamTable(void) {
    ScriptFind('n');
    HitEffectAdd((HitEffectFunc)NewPipeSteam, ScriptNextNumber());
    return (void*)PipeSteamTable;
}

void* NewPipeSteamHurts(const Matrix* at, Vec4* way) {
    PipeSteam* self;

    PSVEC4Subtract(&gSnakePosition, &at->mRow[3], way);
    VecNormalize(way, way);
    self = ActorNew(6, kActorNoLowMemory, sizeof(PipeSteam), 0);
    if (self != NULL) {
        NEW_STEAM(self);
        self->mKind = kSteamHurts;
        self->mHurts = kHurtsLater;
        self->r = 255.0f;
        self->g = 255.0f;
        self->b = 255.0f;
        self->a = 16.0f;
        if (PipeSteamInit(self, at, way) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mFrames = 200;
    }
    return self;
}

void* NewPipeSteamLong(const Matrix* at, Vec4* way) {
    PipeSteam* self;

    PSVEC4Subtract(&gSnakePosition, &at->mRow[3], way);
    VecNormalize(way, way);
    self = ActorNew(6, kActorNoLowMemory, sizeof(PipeSteam), 0);
    if (self != NULL) {
        NEW_STEAM(self);
        self->mKind = kSteamLong;
        self->mHurts = kHurtsOften;
        self->r = 255.0f;
        self->g = 255.0f;
        self->b = 255.0f;
        self->a = 16.0f;
        if (PipeSteamInit(self, at, way) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mFrames = 480;
    }
    return self;
}

void* PipeSteamHurtsTable(void) {
    ScriptFind('n');
    HitEffectAdd((HitEffectFunc)NewPipeSteamHurts, ScriptNextNumber());
    return (void*)PipeSteamHurtsTable;
}

void* PipeSteamLongTable(void) {
    ScriptFind('n');
    HitEffectAdd((HitEffectFunc)NewPipeSteamLong, ScriptNextNumber());
    return (void*)PipeSteamLongTable;
}

void* NewPipeSteamColored(const Matrix* at, Vec4* way, const Vec4* color, s32 r6) {
    PipeSteam* self = ActorNew(6, kActorNoLowMemory, sizeof(PipeSteam), 0);

    if (self != NULL) {
        NEW_STEAM(self);
        self->mKind = kSteamColored;
        self->r = color->x;
        self->g = color->y;
        self->b = color->z;
        self->a = 2.0f * color->w;
        if (self->a > 255.0f) {
            self->a = 255.0f;
        }
        if (PipeSteamInit(self, at, way) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* PipeSteam1Table(void) {
    ScriptFind('n');
    HitEffectAdd((HitEffectFunc)NewPipeSteam1, ScriptNextNumber());
    return (void*)PipeSteam1Table;
}

void* NewPipeSteam1(const Matrix* at, Vec4* way) {
    PipeSteam* self;

    PSVEC4Subtract(&gSnakePosition, &at->mRow[3], way);
    VecNormalize(way, way);
    self = ActorNew(6, kActorNoLowMemory, sizeof(PipeSteam), 0);
    if (self != NULL) {
        NEW_STEAM(self);
        self->mKind = kSteamHurts;
        self->mHurts = kHurtsLater;
        self->r = 255.0f;
        self->g = 255.0f;
        self->b = 255.0f;
        self->a = 16.0f;
        if (PipeSteamInit(self, at, way) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mPipe = 0;
        sIsPipe1 = 1;
        self->mFrames = 200;
    }
    return self;
}

void* PipeSteam2Table(void) {
    ScriptFind('n');
    HitEffectAdd((HitEffectFunc)NewPipeSteam2, ScriptNextNumber());
    return (void*)PipeSteam2Table;
}

void* NewPipeSteam2(const Matrix* at, Vec4* way) {
    PipeSteam* self;

    PSVEC4Subtract(&gSnakePosition, &at->mRow[3], way);
    VecNormalize(way, way);
    self = ActorNew(6, kActorNoLowMemory, sizeof(PipeSteam), 0);
    if (self != NULL) {
        NEW_STEAM(self);
        self->mKind = kSteamHurts;
        self->mHurts = kHurtsLater;
        self->r = 255.0f;
        self->g = 255.0f;
        self->b = 255.0f;
        self->a = 16.0f;
        if (PipeSteamInit(self, at, way) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mPipe = 1;
        sIsPipe1 = 0;
        self->mFrames = 200;
    }
    return self;
}
