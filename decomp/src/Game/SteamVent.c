#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Matrix.h"
#include "Game/Ground.h"
#include "Game/SoundPlace.h"
#include "Game/StageSound.h"
#include "Game/SteamVent.h"
#include "Game/Target.h"
#include "Runtime/String.h"

/* A hole that steam comes out of in turns: nothing, a little of it as a warning, then a blast that hurts. The puffs are those of
   Game/PipeSteam.c. */

#define PIECES 2
#define SMALL_PUFFS 6               /* in each piece */
#define SMALL_FRAMES 12
#define PUFFS 16
#define PUFF_FRAMES 32
#define TWO_PI (2.0f * 3.1415937f)

enum {                              /* mState */
    kVentRests,
    kVentLeaks,
    kVentBlows,
    kVentOnce                       /* one great blast, fn_7F20EF40 */
};

typedef struct SteamVent {
    Actor mActor;                   /* 0x000 */
    u8 x30_[0x44];
    Vec4 mPlace;                    /* 0x074 */
    Angles mAngles;                 /* 0x084 */
    Vec4 mSmallSpeeds[PIECES * SMALL_PUFFS];    /* 0x08C  w: how big the puff is now */
    Vec4 mSpeeds[PIECES * PUFFS];   /* 0x14C */
    s32 mSmallLives[PIECES * SMALL_PUFFS];      /* 0x34C */
    s32 mLives[PIECES * PUFFS];     /* 0x37C */
    Prim* mSmall;                   /* 0x3FC  what is seen while it leaks */
    Prim* mPrim;                    /* 0x400  and while it blows */
    u8 x404_[4];
    s32 mAge;                       /* 0x408  frames in this state */
    u8 x40c_[8];
    Vec4 mSize;                     /* 0x414  of the targets */
    u8 x424_[0xC];
    Target mTarget;                 /* 0x430  what hurts, */
    TargetDamage mDamage;           /* 0x4F0 */
    Target mTarget2;                /* 0x510  and what throws over, once a blast (a guess) */
    TargetDamage mDamage2;          /* 0x5D0 */
    Vec4 mMiddle;                   /* 0x5F0  of the targets */
    s32 mIsShort;                   /* 0x600  something is in its way; always 0 */
    s32 mFrames;                    /* 0x604  this state lasts that long */
    s32 mTime;                      /* 0x608 */
    s32 mState;                     /* 0x60C  kVent... */
    s32 mForce;                     /* 0x610 */
    s32 mStrength;                  /* 0x614  1 to 3; the frames that are left with kVentOnce */
    s32 mTurn;                      /* 0x618  2: it has blown and rests next */
    s32 mLeaksAfter;                /* 0x61C  1: it leaks after a blast as well */
} SteamVent;
CHECK_SIZEOF(SteamVent, 0x620);

static f32 sLoudness = 1.0f;        /* 7F47F6A8 */

static void SteamVentSetFrames(SteamVent* self) {
    if (self->mState == kVentRests) {
        self->mFrames = rand() % 60 + 30;
    } else if (self->mState == kVentLeaks) {
        self->mFrames = 60;
    } else if (self->mState == kVentBlows) {
        if (self->mStrength == 1) {
            self->mFrames = 60;
        }
        if (self->mStrength == 2) {
            self->mFrames = 120;
        }
        if (self->mStrength == 3) {
            self->mFrames = 180;
        }
    }
    self->mTime = 0;
    self->mAge = 0;
}

/* The targets lie along its direction, one of six. */
static void SteamVentSetTargets(SteamVent* self) {
    Vec4 size;

    if (self->mState == kVentRests || self->mState == kVentLeaks) {
        size.z = size.y = size.x = 0.0f;
        self->mMiddle.z = self->mPlace.z;
    } else {
        size.z = size.y = size.x = 375.0f;
        if (self->mAngles.x != 0) {
            switch (self->mAngles.x) {
            case 0x400:
                size.y = 960.0f;
                self->mMiddle.y = self->mPlace.y + size.y;
                self->mMiddle.z = self->mPlace.z + size.z / 1.75;
                break;
            case 0x800:
                size.z = 960.0f;
                self->mMiddle.z = self->mPlace.z + size.z;
                break;
            case 0xC00:
                size.y = 960.0f;
                self->mMiddle.y = self->mPlace.y - size.y;
                self->mMiddle.z = self->mPlace.z + size.z / 1.75;
                break;
            }
        } else {
            switch (self->mAngles.y) {
            case 0x400:
                size.x = 960.0f;
                self->mMiddle.x = self->mPlace.x - size.x;
                self->mMiddle.z = self->mPlace.z + size.z / 1.75;
                break;
            case 0x800:
                size.z = 960.0f;
                self->mMiddle.z = self->mPlace.z + size.z;
                break;
            case 0xC00:
                size.x = 960.0f;
                self->mMiddle.x = self->mPlace.x + size.x;
                self->mMiddle.z = self->mPlace.z + size.z / 1.75;
                break;
            default:
                size.z = 960.0f;
                self->mMiddle.z = self->mPlace.z - size.z;
                break;
            }
        }
    }
    TargetSetSize(&self->mTarget, &size);
    TargetSetSize(&self->mTarget2, &size);
}

/* mKind has no room for the first bit: nothing comes of it. */
#define HIDE(prim)                  \
    (prim)->mKind |= 0x10000;       \
    (prim)->mFlags |= 0x3000

#define SHOW(prim)                  \
    (prim)->mKind &= ~0x10000;      \
    (prim)->mFlags &= ~0x3000

static void SteamVentMovePuffs(SteamVent* self) {
    PrimSprite* sprite;
    Vec4* speed;
    Vec4* point;
    Vec4* before;
    s32 piece, i;
    s32 number;
    s32* life;
    s32 size, grows, most;
    s32 count, frames;

    if (self->mState == kVentRests) {
        speed = self->mSpeeds;
        life = self->mLives;
        size = 100;
        grows = 25;
        most = 1500;
        count = PUFFS;
        frames = PUFF_FRAMES;
        PrimUseTexture(self->mPrim, gTextureSet);
        self->mPrim->mBuffer ^= 1;
        point = self->mPrim->mPoints[self->mPrim->mBuffer];
        before = self->mPrim->mPoints[1 - self->mPrim->mBuffer];
        HIDE(self->mPrim);
        HIDE(self->mSmall);
    } else if (self->mState == kVentLeaks) {
        speed = self->mSmallSpeeds;
        life = self->mSmallLives;
        size = 100;
        grows = 10;
        most = 600;
        count = SMALL_PUFFS;
        frames = SMALL_FRAMES;
        PrimUseTexture(self->mSmall, gTextureSet);
        self->mSmall->mBuffer ^= 1;
        point = self->mSmall->mPoints[self->mSmall->mBuffer];
        before = self->mSmall->mPoints[1 - self->mSmall->mBuffer];
        sprite = self->mSmall->mVertices[self->mSmall->mBuffer];
        SHOW(self->mSmall);
        HIDE(self->mPrim);
    } else if (self->mState == kVentBlows) {
        speed = self->mSpeeds;
        life = self->mLives;
        size = 100;
        grows = 25;
        most = 1500;
        count = PUFFS;
        frames = PUFF_FRAMES;
        PrimUseTexture(self->mPrim, gTextureSet);
        self->mPrim->mBuffer ^= 1;
        point = self->mPrim->mPoints[self->mPrim->mBuffer];
        before = self->mPrim->mPoints[1 - self->mPrim->mBuffer];
        sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
        SHOW(self->mPrim);
        HIDE(self->mSmall);
    } else if (self->mState == kVentOnce) {
        speed = self->mSpeeds;
        life = self->mLives;
        size = 200;
        grows = 75;
        most = 3500;
        count = PUFFS;
        frames = PUFF_FRAMES;
        PrimUseTexture(self->mPrim, gTextureSet);
        self->mPrim->mBuffer ^= 1;
        point = self->mPrim->mPoints[self->mPrim->mBuffer];
        before = self->mPrim->mPoints[1 - self->mPrim->mBuffer];
        sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
        SHOW(self->mPrim);
        HIDE(self->mSmall);
    }
    SteamVentSetTargets(self);
    number = 0;
    if (self->mState != kVentRests) {
        for (piece = 0; piece < PIECES; piece++) {
            for (i = 0; i < count; i++) {
                if (speed->w == 0.0f) {
                    if (number < self->mAge) {
                        speed->w = size * Random01() + size;
                        point->x = self->mPlace.x + speed->x;
                        point->y = self->mPlace.y + speed->y;
                        point->z = self->mPlace.z + speed->z;
                        point->w = TWO_PI * Random01();
                        sprite->a = 16;
                        *life = frames;
                    }
                } else if (*life < 0) {
                    speed->w = size * Random01() + size;
                    point->x = self->mPlace.x + speed->x;
                    point->y = self->mPlace.y + speed->y;
                    point->z = self->mPlace.z + speed->z;
                    point->w = TWO_PI * Random01();
                    *life = frames;
                    sprite->a = 16;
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
                    sprite->a = *life * 16 / frames;
                }
                if (self->mState == kVentBlows && self->mAge <= 40) {       /* the front of the blast isn't further yet */
                    f32 reach = 500.0f + 1500.0f * (self->mAge / 40.0f);
                    f32 way;

                    if (self->mAngles.y == 0x400 || self->mAngles.y == 0xC00) {
                        way = point->x - self->mPlace.x;
                    } else {
                        way = point->z - self->mPlace.z;
                    }
                    if (way > reach || way < -reach) {
                        sprite->a = 0;
                    }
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
        }
    }
    self->mAge++;
}

static void SteamVentUpdate(SteamVent* self) {
    self->mTime++;
    if (self->mState == kVentRests) {
        if (self->mTime >= self->mFrames) {
            self->mState = kVentLeaks;
            self->mTurn = 1;
            SteamVentSetFrames(self);
            self->mTime = 0;
            self->mAge = 0;
            SoundPlayScaled(0x6F7, &self->mMiddle, 0, sLoudness);
        }
    } else if (self->mState == kVentLeaks) {
        if (self->mTime >= self->mFrames) {
            if ((rand() & 3) == 0) {
                self->mState = kVentRests;
                self->mTurn = 0;
                SteamVentSetFrames(self);
            } else {
                if (self->mTurn == 2) {
                    self->mState = kVentRests;
                    self->mTurn = 0;
                } else {
                    self->mState = kVentBlows;
                    self->mTurn = 1;
                }
                SteamVentSetFrames(self);
                if (self->mStrength == 1) {
                    SoundPlayScaled(0x6F7, &self->mMiddle, 0, sLoudness);
                }
                if (self->mStrength == 2) {
                    SoundPlayScaled(0x6F8, &self->mMiddle, 0, sLoudness);
                }
                if (self->mStrength == 3) {
                    SoundPlayScaled(0x6FD, &self->mMiddle, 0, sLoudness);
                }
            }
        }
    } else if (self->mState == kVentBlows) {
        if (self->mTime >= self->mFrames) {
            if (self->mLeaksAfter == 1) {
                self->mState = kVentLeaks;
                self->mTurn = 2;
            } else {
                self->mState = kVentRests;
                self->mTurn = 0;
            }
            SteamVentSetFrames(self);
        }
        TargetSetPlace(&self->mTarget, &self->mMiddle, gCurrentMap);
        TargetAdd(&self->mTarget);
        if (self->mTime == 1) {
            TargetSetPlace(&self->mTarget2, &self->mMiddle, gCurrentMap);
            TargetAdd(&self->mTarget2);
        }
    }
    SteamVentMovePuffs(self);
}

static void SteamVentEnd(SteamVent* self) {
    self->mSmall = fn_7F1C6BB4(self->mSmall);
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

#define WORD(x) (*(s32*)&(x))       /* two shorts at once */

static void SteamVentMakePrim(SteamVent* self, Prim* prim, Texture* texture, s32 kind) {
    PrimSprite* sprite;
    PrimSprite* sprite2;
    s32 k, i;
    s32 count;

    count = PUFFS;
    if (kind == 1) {
        count = SMALL_PUFFS;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    sprite = prim->mVertices[0];
    sprite2 = prim->mVertices[1];
    for (k = 0; k < PIECES; k++) {
        for (i = 0; i < count; i++) {
            WORD(sprite->u0) = WORD(sprite2->u0) = 0;
            WORD(sprite->u1) = WORD(sprite2->u1) = 0x10001000;
            WORD(sprite->mWidth) = WORD(sprite2->mWidth) = 0;
            sprite->mColor = sprite2->mColor = 0xFFFFFF00;
            sprite++;
            sprite2++;
        }
    }
}

static s32 SteamVentMakeTargets(SteamVent* self) {
    Vec4 offset;
    u16 force;
    s32 length;

    length = 1500;
    force = self->mForce;
    if (self->mIsShort) {
        length = 0;
    }
    self->mSize.y = self->mSize.x = 0.5f * (0.5f * length);
    self->mSize.z = 360.0f;
    offset.y = offset.x = 0.0f;
    offset.z = -(0.5f * self->mSize.z);
    TargetInit(&self->mTarget, kTargetAttacks | 1, gTextureSet, 1, &self->mSize, &offset);
    TargetSetDamage(&self->mTarget, &self->mDamage, 1, 0, 0, force, &lbl_7F493220);
    TargetSetKind(&self->mTarget, 0x1400100000000000LL);
    TargetInit(&self->mTarget2, kTargetAttacks, gTextureSet, 2, &self->mSize, &offset);
    TargetSetDamage(&self->mTarget2, &self->mDamage2, 3, 0xFF, 1, force, &lbl_7F493220);
    TargetSetKind(&self->mTarget2, 0x1400100000000000LL);
    TargetSetName(&self->mTarget2, 1000);
    return 0;
}

static s32 SteamVentRead(SteamVent* self) {
    s32 values[4];
    Angles angles;

    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), values);
        self->mPlace.x = values[0];
        self->mPlace.y = values[1];
        self->mPlace.z = values[2];
        self->mPlace.w = 1.0f;
    } else {
        return -1;
    }
    if (ScriptFind('r') != NULL) {
        ScriptInts(ScriptMore(), values);
        angles.x = values[0];
        angles.y = values[1];
        angles.z = values[2];
        angles.w = 1;
        self->mAngles = angles;
    } else {
        return -1;
    }
    if (ScriptFind('t') != NULL) {
        self->mStrength = ScriptNextNumber();
    } else {
        return -1;
    }
    if (ScriptFind('d') != NULL) {
        self->mForce = ScriptNextNumber();
    } else {
        return -1;
    }
    if (ScriptFind('c') != NULL) {
        self->mLeaksAfter = ScriptNextNumber();
    } else {
        self->mLeaksAfter = 0;
    }
    return 0;
}

static s32 SteamVentInit(SteamVent* self, s32 name, s32 where) {
    Matrix matrix;
    Vec4 direction;
    Vec4 to;
    Vec4 from;
    Vec4 place;
    Vec4 way;
    Angles turn;
    Angles angles;
    Texture* texture;
    Prim* prim;

    place = self->mPlace;
    angles = self->mAngles;
    self->mAge = 0;
    way.x = 0.0f;
    way.y = -1.0f;
    way.z = 0.0f;
    way.w = 1.0f;
    TransformMake(&place, &angles);
    TransformGet2(&matrix);
    VecNormalize(&way, &direction);
    PSVEC4Scale(&direction, &to, 100.0f);
    PSVEC4Add(&matrix.mRow[3], &to, &from);
    PSVEC4Scale(&direction, &to, 1000.0f);
    PSVEC4Add(&from, &to, &to);
    self->mIsShort = 0;
    if (fn_7F10B744(gShownGrounds, &from, &to, 0x4F, 4, 4) != 0) {
        self->mIsShort = 1;
    }
    self->mIsShort = 0;             /* the look at the walls was for nothing */
    self->mPlace = matrix.mRow[3];
    self->mMiddle = matrix.mRow[3];
    texture = TextureFind(0x98909E);
    prim = self->mSmall = PrimNew(kPrimSpritesTurned | kPrimTextured | kPrimFog | kPrimBlended, PIECES, SMALL_PUFFS, 0);
    if (prim == NULL) {
        return -1;
    }
    SteamVentMakePrim(self, prim, texture, 1);
    prim = self->mPrim = PrimNew(kPrimSpritesTurned | kPrimTextured | kPrimFog | kPrimBlended, PIECES, PUFFS, 0);
    if (prim == NULL) {
        return -1;
    }
    SteamVentMakePrim(self, prim, texture, 2);
    {
        s32* life;
        Vec4* point2;
        Vec4* point;
        Vec4* speed;
        s32 i, k;

        point = self->mSmall->mPoints[0];
        speed = self->mSmallSpeeds;
        point2 = self->mSmall->mPoints[1];
        life = self->mSmallLives;
        for (k = 0; k < PIECES; k++) {
            for (i = 0; i < SMALL_PUFFS; i++) {
                *point = self->mPlace;
                *point2 = *point;
                point->w = point2->w = TWO_PI * Random01();
                speed->x = 0.0f;
                speed->y = 0.0f;
                speed->z = -(20.0f * Random01() + 60.0f);
                if (self->mIsShort) {
                    speed->z *= 0.125f;
                }
                turn.x = angles.x + (Random() & 0x7F) - 0x40;
                turn.y = angles.y + (Random() & 0x7F) - 0x40;
                turn.z = Random() & 0xFFF;
                TransformMake(&lbl_7F493220, &turn);
                TransformDirections(speed, speed, 1);
                speed->w = 0.0f;
                *life = SMALL_FRAMES;
                point++;
                point2++;
                life++;
                speed++;
            }
        }
    }
    {
        s32 i, k;
        s32* life;
        Vec4* point2;
        Vec4* point;
        Vec4* speed;

        point = self->mPrim->mPoints[0];
        speed = self->mSpeeds;
        point2 = self->mPrim->mPoints[1];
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
                turn.x = angles.x + (Random() & 0x7F) - 0x40;
                turn.y = angles.y + (Random() & 0x7F) - 0x40;
                turn.z = Random() & 0xFFF;
                TransformMake(&lbl_7F493220, &turn);
                TransformDirections(speed, speed, 1);
                speed->w = 0.0f;
                *life = PUFF_FRAMES;
                point++;
                point2++;
                life++;
                speed++;
            }
        }
    }
    SteamVentMakeTargets(self);
    self->mFrames = 60;
    self->mTime = 0;
    self->mState = kVentRests;
    self->mTurn = 0;
    return 0;
}

void* NewSteamVent(s32 name, s32 where) {
    SteamVent* self = ActorNew(6, 0x2000, sizeof(SteamVent), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SteamVentUpdate, (ActorFunc)SteamVentEnd);
        if (SteamVentRead(self) < 0 || SteamVentInit(self, name, where) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

static void SteamVentUpdateOnce(SteamVent* self) {
    self->mStrength--;
    if (self->mStrength <= 0) {
        ActorEnd(self);
        return;
    }
    TargetSetPlace(&self->mTarget, &self->mMiddle, gCurrentMap);
    TargetAdd(&self->mTarget);
    self->mState = kVentOnce;
    SteamVentMovePuffs(self);
}

static void SteamVentEndOnce(SteamVent* self) {
    self->mSmall = fn_7F1C6BB4(self->mSmall);
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

s32 fn_7F20EF40(Vec4 at, Angles angles, s32 frames, s32 force) {
    SteamVent* self = ActorNew(6, 0x2000, sizeof(SteamVent), 0);

    if (self != NULL) {
        self->mPlace = at;
        self->mAngles = angles;
        self->mStrength = frames;
        self->mForce = force;
        ActorSetFuncs(self, (ActorFunc)SteamVentUpdateOnce, (ActorFunc)SteamVentEndOnce);
        if (SteamVentInit(self, 0, 0) < 0) {
            ActorEnd(self);
            return -1;
        }
    }
    return 0;
}

void fn_7F20F008(s32 percent) {
    sLoudness = percent / 100.0f;
}

s32 SteamVentCommand(void) {
    fn_7F20F008(ScriptNumber('p', 100));
    return 0;
}
