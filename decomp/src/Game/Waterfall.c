#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/BubbleBurst.h"
#include "Game/DropFountain.h"
#include "Game/PrimTools.h"
#include "Game/SoundPlace.h"
#include "Game/Wake.h"
#include "Game/WaterFoam.h"
#include "Game/Waterfall.h"
#include "Game/Wind.h"
#include "Runtime/String.h"
#include "Sound/Playing.h"
#include "Sound/Voice.h"

/* A stage's waterfall. The drops are sprites that begin again when they reach the ground; a few unseen puffs fall with them, and where one
   lands a splash begins. Nearly the same as Game/SceneWaterfall.c. */

enum { kSides = 16, kPuffPoints = 2 * kSides };
enum { kFalling = 30 };                         /* puffs from this number on fall behind the others, without splashes */
enum { kFixedSplashes = 6 };                    /* the first ones stay where the first puffs landed */

typedef struct Waterfall {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030 */
    s32 mMaps;                      /* 0x034 */
    Message* mMessages;             /* 0x038 */
    s32 mTime;                      /* 0x03C */
    s32 mIsHidden;                  /* 0x040 */
    s32 mPieces;                    /* 0x044  of the drops' prim */
    s32 mInPiece;                   /* 0x048 */
    s32 mPuffs;                     /* 0x04C */
    s32 mSplashes;                  /* 0x050 */
    s32 mHasFixed;                  /* 0x054  the fixed splashes are there */
    Matrix mMatrix;                 /* 0x058  where the water comes from; it flows along z */
    Vec4 mSpread;                   /* 0x098  how far beside it drops begin */
    Angles mAngles;                 /* 0x0A8  and how far to the side they go */
    f32 mSlowest, mFastest;         /* 0x0B0  mm a frame */
    f32 mSmallest, mLargest;        /* 0x0B8 */
    f32 mFall;                      /* 0x0C0  what y of a drop's direction loses in a frame */
    u32 mColor;                     /* 0x0C4  red is the highest byte */
    f32 mGround;                    /* 0x0C8  the height where drops end */
    Vec4* mWays;                    /* 0x0CC  of the drops: directions, */
    f32* mSpeeds;                   /* 0x0D0 */
    f32* mSizes;                    /* 0x0D4 */
    s16* mWaits;                    /* 0x0D8  frames until it begins */
    Vec4* mPuffPlaces;              /* 0x0DC */
    Vec4* mPuffWays;                /* 0x0E0 */
    f32* mPuffSpeeds;               /* 0x0E4 */
    f32* mPuffSizes;                /* 0x0E8 */
    s16* mPuffWaits;                /* 0x0EC */
    Vec4* mSplashPlaces;            /* 0x0F0 */
    Vec4* mSplashWays;              /* 0x0F4 */
    f32* mSplashSpeeds;             /* 0x0F8 */
    s16* mSplashTimes;              /* 0x0FC  frames left, 0: free */
    Prim* mDrops;                   /* 0x100 */
    u32 mVoice;                     /* 0x104  its sound, 0: none */
    Vec4 mPlace;                    /* 0x108 */
    Matrix mSprayAt;                /* 0x118 */
    f32 x158_, x15c_;               /* 0x158 */
} Waterfall;
CHECK_OFFSETOF(Waterfall, mWays, 0xCC);
CHECK_OFFSETOF(Waterfall, mSprayAt, 0x118);
CHECK_SIZEOF(Waterfall, 0x160);


/* The word of a message: 0: seen, 1: hidden. */
static void WaterfallReadMessages(Waterfall* self) {
    s32 i;
    Message* message;
    s32 count = MessagesFor(self->mName, &self->mMessages);

    message = self->mMessages;
    for (i = 0; i < count; i++, message++) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsHidden = 0;
            break;
        case 1:
            self->mIsHidden = 1;
            break;
        }
    }
}

/* n: which one in its piece. The first 32 fall at the two sides. */
static void WaterfallStartDrop(Waterfall* self, Vec4* place, Vec4* way, f32* speed, f32* size, PrimSprite* sprite, s32 n) {
    f32 speeds = self->mFastest - self->mSlowest;
    Matrix at;
    Vec4 offset;
    Angles angles;

    TransformSet(&self->mMatrix);
    angles.x = self->mAngles.x * RandomBothWays();
    angles.y = self->mAngles.y * RandomBothWays();
    angles.z = self->mAngles.z * RandomBothWays();
    TransformTurn(&angles);
    if (n <= 15) {
        offset.x = -(300.0f + self->mSpread.x);
    } else if (n <= 31) {
        offset.x = 300.0f + self->mSpread.x;
    } else {
        offset.x = (250.0f + self->mSpread.x) * RandomBothWays();
    }
    offset.y = self->mSpread.y * RandomBothWays();
    offset.z = self->mSpread.z * RandomBothWays();
    offset.w = 1.0f;
    TransformMove(&offset);
    TransformGet2(&at);
    *place = at.mRow[3];
    *way = at.mRow[2];
    *speed = speeds * Random01() + self->mSlowest;
    *size = self->mSmallest;
    sprite->mWidth = sprite->mHeight = *size;
}

static void WaterfallStartPuff(Waterfall* self, Vec4* place, Vec4* way, f32* speed, f32* size, s32 n) {
    Matrix at;
    Vec4 offset;
    f32 faster;

    TransformSet(&self->mMatrix);
    if (n >= kFalling) {
        offset.x = -(20.0f + self->mSpread.x) + (2.0f * self->mSpread.x + 120.0f) * Random01();
    } else {
        offset.x = -self->mSpread.x + n % 6 * ((2.0f * self->mSpread.x + 960.0f) / 6.0f);
    }
    offset.y = self->mSpread.y - 400.0f;
    offset.z = self->mSpread.z;
    offset.w = 1.0f;
    TransformMove(&offset);
    TransformGet2(&at);
    *place = at.mRow[3];
    *way = at.mRow[2];
    faster = 50.0f;
    *speed = self->mSlowest + faster;
    *size = 500.0f;
}

static s32 WaterfallFindSplash(Waterfall* self) {
    s16* time = self->mSplashTimes;
    s32 i;

    for (i = 0; i < self->mSplashes; i++) {
        if (*time == 0) {
            return i;
        }
        time++;
    }
    return -1;
}

static void WaterfallMoveSplashes(Waterfall* self) {
    s32 i;
    Vec4* place = &self->mSplashPlaces[kFixedSplashes];
    Vec4* way = &self->mSplashWays[kFixedSplashes];
    f32* speed = &self->mSplashSpeeds[kFixedSplashes];
    s16* time = &self->mSplashTimes[kFixedSplashes];

    for (i = kFixedSplashes; i < self->mSplashes; i++) {
        if (*time > 0) {
            Vec4 step;

            PSVEC4Scale(way, &step, *speed);
            PSVEC4Add(place, &step, place);
            way->y += 0.2f;
            VecNormalize(way, way);
            --*time;
        }
        place++;
        way++;
        speed++;
        time++;
    }
}

/* The rings of points are worked out as if they were drawn (Game/SceneWaterfall.c), but nobody looks at them. */
static void WaterfallMovePuffs(Waterfall* self, s32 count, Prim* prim, Prim* second, Vec4* places, Vec4* ways, f32* speeds, f32* sizes,
                               s16* waits, f32 growth, f32 half) {
    f32 back;
    Vec4* point;
    s32 i, k;
    Vec4* points;

    back = -half;
    points = (Vec4*)gScratchpad;
    for (i = 0; i < count; i++) {
        point = (Vec4*)gScratchpad;
        if (*waits > 0) {
            --*waits;
        } else {
            Vec4 step;
            Angles angles;

            for (k = 0; k < kSides - 1; k++) {
                s32 angle = k * 0x1000 / (kSides - 1) + 0x800;
                f32 x = *sizes * fn_7F22F6C4(angle);
                f32 y = *sizes * fn_7F22F6C4(angle + 0x400);

                point->x = x;
                point->y = y;
                point->z = back;
                point++;
                point->x = x;
                point->y = y;
                point->z = half;
                point++;
            }
            point->x = 0.0f;
            point->y = *sizes;
            point->z = back;
            point++;
            point->x = 0.0f;
            point->y = *sizes;
            point->z = half;
            PSVEC4Scale(ways, &step, *speeds);
            PSVEC4Add(places, &step, places);
            ways->y -= self->mFall;
            VecNormalize(ways, ways);
            fn_7F22F628(&angles, ways);
            angles.z = i * 0x1000 / count;
            TransformMake(places, &angles);
            TransformPoints(points, points, kPuffPoints);
            if (self->mSplashes > 0 && places->y < self->mGround) {
                if (i < kFalling) {
                    f32 atX = places->x - 1500.0f;
                    s32 n;

                    if (self->mHasFixed == 0) {
                        n = WaterfallFindSplash(self);
                        self->mSplashPlaces[n].x = atX;
                        self->mSplashPlaces[n].y = self->mGround;
                        self->mSplashPlaces[n].z = places->z;
                        self->mSplashPlaces[n].w = 1.0f;
                        self->mSplashWays[n].x = 0.0f;
                        self->mSplashWays[n].y = 0.0f;
                        self->mSplashWays[n].z = 0.0f;
                        self->mSplashWays[n].w = 1.0f;
                        self->mSplashSpeeds[n] = 0.0f;
                        self->mSplashTimes[n] = 2;
                        if (n == kFixedSplashes - 1) {
                            self->mHasFixed = 1;
                        }
                    } else {
                        n = WaterfallFindSplash(self);
                        if (n >= 0) {
                            self->mSplashPlaces[n].x = 1.2f * (*sizes * RandomBothWays()) + atX;
                            self->mSplashPlaces[n].y = self->mGround - 400.0f;
                            self->mSplashPlaces[n].z = 1.2f * (*sizes * RandomBothWays()) + places->z;
                            self->mSplashPlaces[n].w = 1.0f;
                            self->mSplashWays[n].x = 0.002f * (self->mSplashPlaces[n].x - atX);
                            self->mSplashWays[n].y = 2.0f * -*sizes;
                            self->mSplashWays[n].z = 0.002f * (self->mSplashPlaces[n].z - places->z);
                            self->mSplashWays[n].w = 1.0f;
                            VecNormalize(&self->mSplashWays[n], &self->mSplashWays[n]);
                            self->mSplashSpeeds[n] = rand() % 11 + 40;
                            self->mSplashTimes[n] = 80;
                        }
                    }
                }
                WaterfallStartPuff(self, places, ways, speeds, sizes, i);
                if (i >= kFalling) {
                    *waits = 2.0f * Random01();
                }
            }
        }
        places++;
        ways++;
        speeds++;
        sizes++;
        waits++;
    }
}

/* It is heard within 9 to 23 meters of the ear, softer with the distance. */
void WaterfallSoundUpdate(s32 voice, const Vec4* place, u8 volume, u8 less) {
    Vec4* ear;
    u8 percent;
    s32 left, level;

    if (voice != 0) {
        ear = SnakePlace();
        if (ear != NULL) {
            s32 distance = fn_80051D98(ear->x, ear->y, ear->z, place->x, place->y, place->z);
            s32 most = 15;

            if (ear->z > 6000.0f) {
                most = 50;
            }
            distance = distance < 9000 ? 9000 : distance > 23000 ? 23000 : distance;
            percent = 100 - (distance - 9000) * most / 14000;
            percent = percent * volume / 100;
        } else {
            percent = SoundVolumePercent(SoundVolumeAt(place, 1), volume);
        }
        left = percent - less;
        percent = left < 0 ? 0 : left;
        fn_80051130(voice, percent);
        level = fn_80052050(percent);
        fn_800506B8(voice, level, 10);
    }
}

static void WaterfallUpdate(Waterfall* self) {
    u8 alpha = self->mColor;

    WaterfallReadMessages(self);
    if (self->mIsHidden == 0) {
        s32 i, k;
        Vec4* way;
        f32* speed;
        f32* size;
        s16* wait;
        Vec4* point;
        Vec4* old;
        PrimSprite* sprite;
        PrimSprite* oldSprite;
        Vec4 places[2];

        PrimUseTexture(self->mDrops, self->mMaps);
        self->mDrops->mBuffer ^= 1;
        way = self->mWays;
        speed = self->mSpeeds;
        size = self->mSizes;
        wait = self->mWaits;
        point = self->mDrops->mPoints[self->mDrops->mBuffer];
        old = self->mDrops->mPoints[(self->mDrops->mBuffer + 1) % 2];
        sprite = self->mDrops->mVertices[self->mDrops->mBuffer];
        oldSprite = self->mDrops->mVertices[(self->mDrops->mBuffer + 1) % 2];
        for (i = 0; i < self->mPieces; i++) {
            for (k = 0; k < self->mInPiece; k++) {
                if (*wait > 0) {
                    --*wait;
                } else {
                    Vec4 step;

                    PSVEC4Scale(way, &step, *speed);
                    PSVEC4Add(old, &step, point);
                    way->y -= self->mFall;
                    VecNormalize(way, way);
                    *size = 0.99f * *size + 0.01f * self->mLargest;
                    sprite->mWidth = *size;
                    sprite->mHeight = *size;
                    if (point->y - 3000.0f < self->mGround) {           /* near the ground the wind takes it along */
                        Vec4 drift;

                        PSVEC4Scale(&lbl_7F47ED28, &drift, 0.015f * (1.0f - (point->y - self->mGround) / 3000.0f));
                        PSVEC4Add(point, &drift, point);
                    }
                    if (point->y - 1500.0f + k * 5 < self->mGround && oldSprite->a != 0) {
                        sprite->a = oldSprite->a - 1;
                    } else {
                        sprite->a = alpha;
                    }
                    if (point->y < self->mGround) {
                        WaterfallStartDrop(self, point, way, speed, size, sprite, k);
                    }
                }
                way++;
                speed++;
                size++;
                wait++;
                point++;
                old++;
                sprite++;
                oldSprite++;
            }
        }
        WaterfallMovePuffs(self, self->mPuffs, NULL, NULL, self->mPuffPlaces, self->mPuffWays, self->mPuffSpeeds, self->mPuffSizes,
                           self->mPuffWaits, 610.0f, 1600.0f);
        if (self->mSplashes > 0) {
            WaterfallMoveSplashes(self);
        }
        if (self->mVoice == 0 || !fn_80051BB0(self->mVoice, 0, 0)) {
            self->mVoice = SoundStartWith(0x302, 0, &self->mPlace, 0x18, 0);
        }
        WaterfallSoundUpdate(self->mVoice, &self->mPlace, 95, 5);
        if (!(self->mTime & 0xF) && self->mTime > 180) {
            Vec4 way = {6.0f, 6.0f, 0.0f, 0.0f};

            places[0] = self->mSplashPlaces[1];
            places[0].z += 200.0f;
            NewBubbleBurst(self->mName, &places[0], &way, 250.0f, 450.0f, 30, 50, 0xB2E0CD00, 4, 64, 1);
            places[1] = self->mSplashPlaces[4];
            places[1].z -= 200.0f;
            NewBubbleBurst(self->mName, &places[1], &way, 250.0f, 450.0f, 30, 50, 0xB2E0CD00, 4, 64, 1);
        }
        self->mTime++;
    }
}

#define FREE(p)                 \
    if (p != NULL) {            \
        GV_FreeMemory(p);       \
    }

static void WaterfallEnd(Waterfall* self) {
    self->mDrops = PrimEnd(self->mDrops);
    FREE(self->mWays);
    FREE(self->mSpeeds);
    FREE(self->mSizes);
    FREE(self->mWaits);
    FREE(self->mPuffPlaces);
    FREE(self->mPuffWays);
    FREE(self->mPuffSpeeds);
    FREE(self->mPuffSizes);
    FREE(self->mPuffWaits);
    FREE(self->mSplashPlaces);
    FREE(self->mSplashWays);
    FREE(self->mSplashSpeeds);
    FREE(self->mSplashTimes);
    if (self->mVoice != 0) {
        fn_80050B54(self->mVoice, 30);
    }
}

static s32 WaterfallMakeDrops(Waterfall* self, Prim* prim, Texture* texture) {
    s32 a;
    s32 b;
    s32 g;
    s32 r;
    s32 i;
    s32 k;
    f32* size;
    Vec4* point0;
    Vec4* point1;
    PrimSprite* sprite0;
    PrimSprite* sprite1;

    prim->mPriority = 3000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    g = (self->mColor >> 16) & 0xFF;
    r = self->mColor >> 24;
    b = (self->mColor >> 8) & 0xFF;
    a = self->mColor & 0xFF;
    size = self->mSizes;
    point0 = prim->mPoints[0];
    point1 = prim->mPoints[1];
    sprite0 = prim->mVertices[0];
    sprite1 = prim->mVertices[1];
    for (i = 0; i < self->mPieces; i++) {
        for (k = 0; k < self->mInPiece; k++) {
            *point0++ = self->mMatrix.mRow[3];
            *point1++ = self->mMatrix.mRow[3];
            sprite1->mWidth = sprite0->mWidth = *size;
            sprite1->mHeight = sprite0->mHeight = *size;
            sprite1->u0 = sprite0->u0 = 0;
            sprite1->v0 = sprite0->v0 = 0;
            sprite1->u1 = sprite0->u1 = 0x1000;
            sprite1->v1 = sprite0->v1 = 0x1000;
            sprite1->r = sprite0->r = r;
            sprite1->g = sprite0->g = g;
            sprite1->b = sprite0->b = b;
            sprite1->a = sprite0->a = a;
            sprite0++;
            sprite1++;
            size++;
        }
    }
    return 1;
}

#define ALLOCATE(field, size)                           \
    if ((field = GV_AllocMemory(size)) == NULL) {       \
        return -1;                                      \
    }                                                   \
    MemClear(field, size)

#define NO_PLACE(at)                    \
    (at).z = (at).y = (at).x = 0.0f;    \
    (at).w = 1.0f

/* Three numbers of an option, 0 without it. */
#define READ_ANGLES(letter, angles)                             \
    if (ScriptFind(letter) != NULL) {                           \
        if (ScriptMore() != NULL) {                             \
            s32 values[3];                                      \
                                                                \
            ScriptNextVector(values);                           \
            (angles).x = values[0];                             \
            (angles).y = values[1];                             \
            (angles).z = values[2];                             \
        } else {                                                \
            (angles).z = (angles).y = (angles).x = 0;           \
        }                                                       \
    } else {                                                    \
        (angles).z = (angles).y = (angles).x = 0;               \
    }

static s32 WaterfallInit(Waterfall* self, s32 name, s32 maps) {
    char* at;
    Texture* texture;
    s32 i, k;
    Vec4* way;
    f32* speed;
    f32* size;
    s16* wait;
    f32 speeds, sizes;
    Vec4 place, sprayPlace;
    Angles turn;

    self->mName = name;
    self->mMaps = maps;
    self->mTime = 0;
    self->mIsHidden = 0;
    self->mPieces = ScriptNumber('u', 16);
    self->mInPiece = ScriptNumber('v', 16);
    self->mPuffs = ScriptNumber('n', 12);
    self->mSplashes = ScriptNumber('k', 0);
    at = ScriptFind('p');
    if (at != NULL) {
        if (ScriptVector(at, &place) != 0) {
            NO_PLACE(place);
        } else {
            place.y -= 100.0f;
        }
    } else {
        NO_PLACE(place);
    }
    self->mGround = ScriptNumber('f', (s32)(place.y - 2500.0f));
    READ_ANGLES('r', turn);
    at = ScriptFind('o');
    if (at != NULL) {
        if (ScriptVector(at, &self->mSpread) != 0) {
            NO_PLACE(self->mSpread);
        }
    } else {
        NO_PLACE(self->mSpread);
    }
    READ_ANGLES('a', self->mAngles);
    self->mSlowest = ScriptNumber('i', 15);
    self->mFastest = ScriptNumber('s', 45);
    self->mSmallest = ScriptNumber('b', 15);
    self->mLargest = ScriptNumber('d', 50);
    self->mColor = ScriptNumber('c', 0x20202020);
    self->mFall = 0.01f * ScriptNumber('g', 5);
    TransformMake(&place, &turn);
    TransformGet2(&self->mMatrix);
    ALLOCATE(self->mWays, self->mInPiece * (self->mPieces * sizeof(Vec4)));
    ALLOCATE(self->mSpeeds, self->mInPiece * (self->mPieces * sizeof(f32)));
    ALLOCATE(self->mSizes, self->mInPiece * (self->mPieces * sizeof(f32)));
    ALLOCATE(self->mWaits, self->mInPiece * (self->mPieces * sizeof(s16)));
    speeds = self->mFastest - self->mSlowest;
    sizes = self->mLargest - self->mSmallest;
    way = self->mWays;
    speed = self->mSpeeds;
    size = self->mSizes;
    wait = self->mWaits;
    for (i = 0; i < self->mPieces; i++) {
        for (k = 0; k < self->mInPiece; k++) {
            Matrix start;
            Vec4 offset;
            Angles side;

            TransformSet(&self->mMatrix);
            side.x = self->mAngles.x * RandomBothWays();
            side.y = self->mAngles.y * RandomBothWays();
            side.z = self->mAngles.z * RandomBothWays();
            TransformTurn(&side);
            offset.x = (200.0f + self->mSpread.x) * RandomBothWays();
            offset.y = self->mSpread.y * RandomBothWays();
            offset.z = self->mSpread.z * RandomBothWays();
            offset.w = 1.0f;
            TransformMove(&offset);
            TransformGet2(&start);
            *way = start.mRow[2];
            *speed = speeds * Random01() + self->mSlowest;
            *size = sizes * Random01() + self->mSmallest;
            *wait = k * 4;
            way++;
            speed++;
            size++;
            wait++;
        }
    }
    ALLOCATE(self->mPuffPlaces, self->mPuffs * sizeof(Vec4));
    ALLOCATE(self->mPuffWays, self->mPuffs * sizeof(Vec4));
    ALLOCATE(self->mPuffSpeeds, self->mPuffs * sizeof(f32));
    ALLOCATE(self->mPuffSizes, self->mPuffs * sizeof(f32));
    ALLOCATE(self->mPuffWaits, self->mPuffs * sizeof(s16));
    {
        f32 faster = 0.6f * 100.0f;
        Vec4* puff = self->mPuffPlaces;
        Vec4* puffWay = self->mPuffWays;
        f32* puffSpeed = self->mPuffSpeeds;
        f32* puffSize = self->mPuffSizes;
        s16* puffWait = self->mPuffWaits;

        for (i = 0; i < self->mPuffs; i++) {
            *puff = self->mMatrix.mRow[3];
            *puffWay = self->mMatrix.mRow[2];
            *puffSpeed = self->mSlowest + faster;
            *puffSize = 500.0f;
            if (i >= kFalling) {
                *puffWait = 68.0f * Random01();
            } else {
                *puffWait = (s32)(i / 6.0f) * 36;
            }
            WaterfallStartPuff(self, puff, puffWay, puffSpeed, puffSize, i);
            puff++;
            puffWay++;
            puffSpeed++;
            puffSize++;
            puffWait++;
        }
    }
    self->mDrops = PrimNew(kPrimBlended | kPrimTextured | kPrimSpritesTurned, self->mPieces, self->mInPiece, 0);
    if (self->mDrops == NULL) {
        return -1;
    }
    texture = TextureFind(0x85FFA1);
    WaterfallMakeDrops(self, self->mDrops, texture);
    at = ScriptFind('e');
    if (at != NULL) {
        if (ScriptVector(at, &sprayPlace) != 0) {
            NO_PLACE(sprayPlace);
        }
    } else {
        NO_PLACE(sprayPlace);
    }
    {
        Angles sprayTurn;

        READ_ANGLES('h', sprayTurn);
        TransformMake(&sprayPlace, &sprayTurn);
        TransformGet2(&self->mSprayAt);
    }
    at = ScriptFind('j');
    if (at != NULL) {
        ScriptGoOnAt(at);
        self->x158_ = ScriptNextNumber();
        at = ScriptMore();
        if (at != NULL) {
            ScriptGoOnAt(at);
            self->x15c_ = ScriptNextNumber();
            ScriptMore();
        } else {
            self->x15c_ = 0.0f;
        }
    } else {
        self->x15c_ = self->x158_ = 0.0f;
    }
    ActorLink(self, NewDropFountain(self->mName, &self->mSprayAt, 32, 8, self->x158_, self->x15c_, 20, 50,
                                    200.0f, 480.0f, 0.5f, 0xB3E0CE20, 4.0f, 12.0f, 10.0f, 48.0f));
    if (self->mSplashes > 0) {
        ALLOCATE(self->mSplashPlaces, self->mSplashes * sizeof(Vec4));
        ALLOCATE(self->mSplashWays, self->mSplashes * sizeof(Vec4));
        ALLOCATE(self->mSplashSpeeds, self->mSplashes * sizeof(f32));
        ALLOCATE(self->mSplashTimes, self->mSplashes * sizeof(s16));
        ActorLink(self, NewWaterFoam(self->mName, self->mSplashPlaces, self->mSplashTimes, self->mSplashes, 0xB3E0CE00));
    }
    self->mPlace = place;
    {
        Vec4 wake = sprayPlace;

        wake.y -= 200.0f;
        NewWake(&wake, 600, 800, 3, 7, 1000, 600);
    }
    return 0;
}


void* NewWaterfallScript(s32 name, s32 maps) {
    Waterfall* self = ActorNew(9, kActorNoLowMemory, sizeof(Waterfall), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WaterfallUpdate, (ActorFunc)WaterfallEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (WaterfallInit(self, name, maps) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
