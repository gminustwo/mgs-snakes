#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/gcn_dgd.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/BubbleStreams.h"
#include "Game/Control.h"
#include "Game/DropFountain.h"
#include "Game/LensBubbles.h"
#include "Game/PadVibration.h"
#include "Game/PointTools.h"
#include "Game/PointWake.h"
#include "Game/PrimTools.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Wake.h"
#include "Game/Waterfall.h"
#include "Runtime/Math.h"
#include "Runtime/String.h"

/* Falling water in a cutscene. The drops are sprites that begin again when they reach the ground. The puffs of spray, rings that grow while
   they fall, and the splashes are never made here: their counts stay 0. (Game/Waterfall.c is nearly the same and has them.) */

enum { kSides = 32, kPuffPoints = 2 * kSides };
enum { kHidden = 0x3000 };                      /* Prim.mHidden: in both channels */

typedef struct Waterfall {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030  0 */
    s32 mMaps;                      /* 0x034 */
    Message* mMessages;             /* 0x038 */
    s32 mTime;                      /* 0x03C */
    s32 mIsHidden;                  /* 0x040 */
    s32 mPieces;                    /* 0x044  of the drops' prim */
    s32 mInPiece;                   /* 0x048 */
    s32 mPuffs;                     /* 0x04C */
    s32 mSplashes;                  /* 0x050 */
    Matrix mMatrix;                 /* 0x054  where the water comes from; it flows along z */
    Vec4 mSpread;                   /* 0x094  how far beside it drops begin */
    Angles mAngles;                 /* 0x0A4  and how far to the side they go */
    f32 mSlowest, mFastest;         /* 0x0AC  mm a frame */
    f32 mSmallest, mLargest;        /* 0x0B4 */
    f32 mFall;                      /* 0x0BC  what y of a drop's direction loses in a frame */
    u32 mColor;                     /* 0x0C0 */
    f32 mGround;                    /* 0x0C4  the height where drops end */
    s32 xc8_;                       /* 0x0C8 */
    u8 mSound;                      /* 0x0CC  0, 1: two sounds take turns, */
    u8 mSnakeSound;                 /* 0x0CD  and two more where Snake is */
    s32 mSoundAt;                   /* 0x0D0  when the last one began, in vertical blanks */
    s32 mSnakeSoundAt;              /* 0x0D4 */
    s32 mSoundWait;                 /* 0x0D8 */
    s32 mSnakeSoundWait;            /* 0x0DC */
    Vec4* mWays;                    /* 0x0E0  of the drops: directions, */
    f32* mSpeeds;                   /* 0x0E4 */
    f32* mSizes;                    /* 0x0E8 */
    Vec4* mPuffPlaces;              /* 0x0EC */
    Vec4* mPuffWays;                /* 0x0F0 */
    f32* mPuffSpeeds;               /* 0x0F4 */
    f32* mPuffSizes;                /* 0x0F8 */
    s16* mPuffWaits;                /* 0x0FC  frames until it begins */
    Vec4* mSplashPlaces;            /* 0x100 */
    Vec4* mSplashWays;              /* 0x104 */
    f32* mSplashSpeeds;             /* 0x108 */
    s16* mSplashTimes;              /* 0x10C  frames left, 0: free */
    Prim* mDrops;                   /* 0x110 */
    Prim* mPuffPrim;                /* 0x114  the puffs are drawn twice */
    Prim* mPuffPrim2;               /* 0x118 */
    s32 mHasSpray;                  /* 0x11C */
    Matrix mSprayAt;                /* 0x120 */
    f32 x160_, x164_;               /* 0x160 */
    s32 mHasSnakeSpray;             /* 0x168 */
    s32 mSnakeSprayName;            /* 0x16C */
    s32 mSnakeIsWet;                /* 0x170 */
    Matrix mSnakeSprayAt;           /* 0x174 */
    f32 x1b4_, x1b8_;               /* 0x1B4 */
    f32 mPushX, mPushY;             /* 0x1BC  of the drops on the camera */
} Waterfall;
CHECK_OFFSETOF(Waterfall, mWays, 0xE0);
CHECK_OFFSETOF(Waterfall, mSprayAt, 0x120);
CHECK_SIZEOF(Waterfall, 0x1C4);

Prim* PrimEnd(Prim* prim);                      /* 7F350270 */

static const s32 sSoundWaits[] = {8, 11, 16, 18};
static const s32 sSnakeParts[] = {12, 7, 3};
static const u8 sVibration[] = {56, 1, 0, 0};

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

static void WaterfallStartDrop(Waterfall* self, Vec4* place, Vec4* way, f32* speed, f32* size, PrimSprite* sprite) {
    f32 speeds = self->mFastest - self->mSlowest;
    f32 sizes = self->mLargest - self->mSmallest;
    Matrix at;
    Vec4 offset;
    Angles angles;

    TransformSet(&self->mMatrix);
    angles.x = self->mAngles.x * RandomBothWays();
    angles.y = self->mAngles.y * RandomBothWays();
    angles.z = self->mAngles.z * RandomBothWays();
    TransformTurn(&angles);
    offset.x = self->mSpread.x * RandomBothWays();
    offset.y = self->mSpread.y * RandomBothWays();
    offset.z = self->mSpread.z * RandomBothWays();
    offset.w = 1.0f;
    TransformMove(&offset);
    TransformGet2(&at);
    *place = at.mRow[3];
    *way = at.mRow[2];
    *speed = speeds * Random01() + self->mSlowest;
    *size = sizes * Random01() + self->mSmallest;
}

static void WaterfallStartPuff(Waterfall* self, Vec4* place, Vec4* way, f32* speed, f32* size) {
    f32 speeds = self->mFastest - self->mSlowest;
    Matrix at;

    TransformSet(&self->mMatrix);
    TransformGet2(&at);
    *place = at.mRow[3];
    *way = at.mRow[2];
    *speed = 0.5f * speeds + self->mSlowest;
    *size = 20.0f;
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

static void WaterfallMoveSplashes(Waterfall* self, f32 rise) {
    s32 i;
    Vec4* place = self->mSplashPlaces;
    Vec4* way = self->mSplashWays;
    f32* speed = self->mSplashSpeeds;
    s16* time = self->mSplashTimes;

    for (i = 0; i < self->mSplashes; i++) {
        if (*time > 0) {
            Vec4 step;

            PSVEC4Scale(way, &step, *speed);
            PSVEC4Add(place, &step, place);
            way->y += rise;
            VecNormalize(way, way);
            --*time;
        }
        place++;
        way++;
        speed++;
        time++;
    }
}

#define ABS(x) __abs(x)
#define CAMERA (&gChannels[kChannelMain].mCamera)
#define CAMERA_IS_ABOVE_WATER (CAMERA->mRow[3].y >= lbl_80556DEC)

/* One of two sounds after the other. */
#define SOUND_IN_TURN(at, isSecond, began, wait, first, second)     \
    if (isSecond) {                                                 \
        SoundPlayAt(first, at, 0);                                  \
    } else {                                                        \
        SoundPlayAt(second, at, 0);                                 \
    }                                                               \
    isSecond = ~isSecond & 1;                                       \
    began = gVBlankTotal;                                           \
    wait = sSoundWaits[rand() % 4]

static void WaterfallMovePuffs(Waterfall* self, s32 count, Prim* prim, Prim* second, Vec4* places, Vec4* ways, f32* speeds, f32* sizes,
                               s16* waits, f32 growth, f32 half) {
    f32 grow;
    f32 back;
    s32 i, k;
    Vec4* points;
    Vec4* points2;
    Vec4* point;

    points = prim->mPoints[prim->mBuffer];
    points2 = second->mPoints[second->mBuffer];
    second->mMatrix.mRow[0].w = 5.0f;
    if (self->mTime % 120 == 0) {
        f32 angle, distance;

        gWakeEverywhere = 1;
        angle = 0.01f * (rand() & 0xFFF);
        distance = Random() >> 8 & 1 ? 100.0 * sin(angle) : -100.0 * sin(angle);
        distance = Random() >> 8 & 1 ? 100.0f + distance : -100.0f + distance;
        angle = 0.025f * (rand() & 0xFFF);
        gWakePlace.x = distance * sinf(angle) + self->mSprayAt.mRow[3].x;
        gWakePlace.z = distance * cosf(angle) + self->mSprayAt.mRow[3].z;
        gWakePlace.y = lbl_80556DEC;
    }
    if (ABS(gVBlankTotal - self->mSoundAt) >= self->mSoundWait && CAMERA_IS_ABOVE_WATER) {
        SOUND_IN_TURN(&self->mSprayAt.mRow[3], self->mSound, self->mSoundAt, self->mSoundWait, 0x527, 0x528);
    }
    back = -half;
    grow = 0.01f * growth;
    for (i = 0; i < count; i++) {
        point = points;
        if (*waits > 0) {
            --*waits;
        } else {
            Vec4 step;
            Angles angles;

            *sizes = 0.99f * *sizes + grow;
            for (k = 0; k < kSides - 1; k++) {
                s32 angle = k * 0x1000 / (kSides - 1);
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
            memcpy(points2, points, kPuffPoints * sizeof(Vec4));
            if (places->y < self->mGround) {
                s32 n = WaterfallFindSplash(self);

                if (n >= 0) {
                    self->mSplashPlaces[n].x = *sizes * RandomBothWays() + places->x;
                    self->mSplashPlaces[n].y = self->mGround - 200.0f * Random01();
                    self->mSplashPlaces[n].z = *sizes * RandomBothWays() + places->z;
                    self->mSplashPlaces[n].w = 1.0f;
                    self->mSplashWays[n].x = 0.002f * (self->mSplashPlaces[n].x - places->x);
                    self->mSplashWays[n].y = 2.0f * -*sizes;
                    self->mSplashWays[n].z = 0.002f * (self->mSplashPlaces[n].z - places->z);
                    self->mSplashWays[n].w = 1.0f;
                    VecNormalize(&self->mSplashWays[n], &self->mSplashWays[n]);
                    self->mSplashSpeeds[n] = rand() % 11 + 40;
                    self->mSplashTimes[n] = rand() % 11 + 94;
                }
                if (self->mHasSpray == 0) {
                    self->mSprayAt.mRow[3].y = lbl_80556DEC;        /* and is overwritten */
                    self->mSprayAt.mRow[3] = *places;
                    ActorLink(self, NewDropFountain(self->mName, &self->mSprayAt, 32, 3, self->x160_, self->x164_, 20, 40, 100.0f, 200.0f,
                                                    0.125f, 0x80808040, 8.0f, 4.0f, 10.0f, 5.0f));
                    ActorLink(self, NewPointWake(self->mName, places));
                    self->mHasSpray = 1;
                }
                WaterfallStartPuff(self, places, ways, speeds, sizes);
            }
        }
        points += kPuffPoints;
        points2 += kPuffPoints;
        places++;
        ways++;
        speeds++;
        sizes++;
        waits++;
    }
    if (self->mHasSnakeSpray == 0) {
        ActorLink(self, NewDropFountain(self->mSnakeSprayName, &self->mSnakeSprayAt, 32, 6, self->x1b4_, self->x1b8_, 40, 80, 150.0f, 150.0f,
                                        0.125f, 0x80808040, 1.0f, 1.0f, 5.0f, 5.0f));
        self->mHasSnakeSpray = 1;
    } else {
        Angles turn;

        turn.x = 0x100;
        turn.y = rand() % 4096;
        turn.z = 0;
        TransformSet(&SnakeActorPtr->mObject->mParts[sSnakeParts[rand() % 3]].mMatrix);
        TransformTurn(&turn);
        TransformGet2(&self->mSnakeSprayAt);
        self->mSnakeSprayAt.mRow[3].y += 100.0f * Random01();
        self->x1b4_ = 50.0f;
        self->x1b8_ = 100.0f;
        if (SnakeStatus(3, 0) && IsNearer(&gSnakePosition, &self->mSprayAt.mRow[3], 1500) && CAMERA_IS_ABOVE_WATER) {
            f32 distance = PlaceDistance(&gSnakePosition, &self->mSprayAt.mRow[3]);
            f32 push = 20.0f * distance / 1500.0f;
            Vec4 way;

            PSVEC4Subtract(&self->mSprayAt.mRow[3], &CAMERA->mRow[3], &way);
            VecNormalize(&way, &way);
            if (distance < 300.0f || PSVECDotProduct(&CAMERA->mRow[2], &way) > -0.2f) {
                NewLensBubbles(0);
                self->mPushX = 0.9f * self->mPushX + 0.1f * (push * RandomBothWays());
                self->mPushY = 0.9f * self->mPushY + 0.1f * (push * RandomBothWays());
                LensBubblesPush(self->mPushX, self->mPushY);
            }
        }
        if (IsNearer(&gSnakePosition, &self->mSprayAt.mRow[3], 550) && CAMERA_IS_ABOVE_WATER) {
            if (self->mSnakeIsWet == 0) {
                self->mSnakeIsWet = 1;
                {
                    s32 words[1] = {3};
                    Message message;

                    message.mTo = self->mSnakeSprayName;
                    message.mWords = words;
                    message.mWordCount = 1;
                    MessageSend(&message);
                }
            }
            NewPadVibration(sVibration, 1);
            if (ABS(gVBlankTotal - self->mSnakeSoundAt) >= self->mSnakeSoundWait && CAMERA_IS_ABOVE_WATER) {
                SOUND_IN_TURN(&gSnakePosition, self->mSnakeSound, self->mSnakeSoundAt, self->mSnakeSoundWait, 0x529, 0x52A);
            }
        } else if (self->mSnakeIsWet != 0) {
            self->mSnakeIsWet = 0;
            {
                s32 words[1] = {2};
                Message message;

                message.mTo = self->mSnakeSprayName;
                message.mWords = words;
                message.mWordCount = 1;
                MessageSend(&message);
            }
        }
    }
}

static void WaterfallUpdate(Waterfall* self) {
    WaterfallReadMessages(self);
    if (self->mIsHidden != 0) {
        self->mDrops->mHidden |= kHidden;
        if (self->mPuffPrim != NULL) {
            self->mPuffPrim->mHidden |= kHidden;
        }
        if (self->mPuffPrim2 != NULL) {
            self->mPuffPrim2->mHidden |= kHidden;
        }
    } else {
        s32 i, k;
        Vec4* way;
        f32* size;
        Vec4* point;
        Vec4* old;
        PrimSprite* sprite;
        f32* speed;

        self->mDrops->mHidden &= ~kHidden;
        if (self->mPuffPrim != NULL) {
            self->mPuffPrim->mHidden &= ~kHidden;
        }
        if (self->mPuffPrim2 != NULL) {
            self->mPuffPrim2->mHidden &= ~kHidden;
        }
        PrimUseTexture(self->mDrops, self->mMaps);
        if (self->mPuffPrim != NULL) {
            PrimUseTexture(self->mPuffPrim, self->mMaps);
        }
        if (self->mPuffPrim2 != NULL) {
            PrimUseTexture(self->mPuffPrim2, self->mMaps);
        }
        self->mDrops->mBuffer ^= 1;
        if (self->mPuffPrim != NULL) {
            self->mPuffPrim->mBuffer ^= 1;
        }
        if (self->mPuffPrim2 != NULL) {
            self->mPuffPrim2->mBuffer ^= 1;
        }
        way = self->mWays;
        speed = self->mSpeeds;
        size = self->mSizes;
        point = self->mDrops->mPoints[self->mDrops->mBuffer];
        old = self->mDrops->mPoints[(self->mDrops->mBuffer + 1) % 2];
        sprite = self->mDrops->mVertices[self->mDrops->mBuffer];
        for (i = 0; i < self->mPieces; i++) {
            for (k = 0; k < self->mInPiece; k++) {
                Vec4 step;

                PSVEC4Scale(way, &step, *speed);
                PSVEC4Add(old, &step, point);
                way->y -= self->mFall;
                VecNormalize(way, way);
                *size = 0.99f * *size + 0.01f * self->mLargest;
                if (point->y < self->mGround) {
                    WaterfallStartDrop(self, point, way, speed, size, sprite);
                }
                way++;
                speed++;
                size++;
                point++;
                old++;
                sprite++;
            }
        }
        if (self->mPuffPrim != NULL && self->mPuffPrim2 != NULL) {
            WaterfallMovePuffs(self, self->mPuffs, self->mPuffPrim, self->mPuffPrim2, self->mPuffPlaces, self->mPuffWays,
                               self->mPuffSpeeds, self->mPuffSizes, self->mPuffWaits, 500.0f, 800.0f);
        }
        WaterfallMoveSplashes(self, 0.2f);
        self->mTime++;
    }
}

#define FREE(p)                 \
    if (p != NULL) {            \
        GV_FreeMemory(p);       \
    }

static void WaterfallEnd(Waterfall* self) {
    self->mDrops = PrimEnd(self->mDrops);
    self->mPuffPrim = PrimEnd(self->mPuffPrim);
    self->mPuffPrim2 = PrimEnd(self->mPuffPrim2);
    FREE(self->mWays);
    FREE(self->mSpeeds);
    FREE(self->mSizes);
    FREE(self->mPuffPlaces);
    FREE(self->mPuffWays);
    FREE(self->mPuffSpeeds);
    FREE(self->mPuffSizes);
    FREE(self->mPuffWaits);
    FREE(self->mSplashPlaces);
    FREE(self->mSplashWays);
    FREE(self->mSplashSpeeds);
    FREE(self->mSplashTimes);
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

static s32 WaterfallMakePuffs(Waterfall* self, Prim* prim, Prim* second, Texture* texture) {
    s32 i, k;
    f32* size;
    Vec4* point;
    Vec4* points0;
    Vec4* points1;
    PrimVertex* vertex0;
    PrimVertex* vertex1;
    Vec4* secondPoints0;
    Vec4* secondPoints1;
    PrimVertex* second0;
    PrimVertex* second1;

    prim->mPriority = 0;
    second->mPriority = 1000;
    PrimSetTexture(prim, texture);
    PrimSetTexture(second, texture);
    prim->mAlpha = 0x48;
    second->mAlpha = 0x42;
    size = self->mPuffSizes;
    points0 = prim->mPoints[0];
    points1 = prim->mPoints[1];
    vertex0 = prim->mVertices[0];
    vertex1 = prim->mVertices[1];
    secondPoints0 = second->mPoints[0];
    secondPoints1 = second->mPoints[1];
    second0 = second->mVertices[0];
    second1 = second->mVertices[1];
    for (i = 0; i < self->mPuffs; i++) {
        point = points0;
        for (k = 0; k < kSides - 1; k++) {
            s32 angle = k * 0x1000 / (kSides - 1);
            f32 x = *size * fn_7F22F6C4(angle);
            f32 y = *size * fn_7F22F6C4(angle + 0x400);
            f32 u = 0.5f * (1.0f + fn_7F22F6C4(angle));

            point->x = x;
            point->y = y;
            point->z = -800.0f;
            second1->u = second0->u = vertex1->u = vertex0->u = 4096.0f * u;
            second1->v = second0->v = vertex1->v = vertex0->v = 0;
            point++;
            vertex0++;
            vertex1++;
            second0++;
            second1++;
            point->x = x;
            point->y = y;
            point->z = 800.0f;
            second1->u = second0->u = vertex1->u = vertex0->u = 4096.0f * u;
            second1->v = second0->v = vertex1->v = vertex0->v = 0x1000;
            point++;
            vertex0++;
            vertex1++;
            second0++;
            second1++;
        }
        point->x = 0.0f;
        point->y = *size;
        point->z = -800.0f;
        second1->u = second0->u = vertex1->u = vertex0->u = 0;
        second1->v = second0->v = vertex1->v = vertex0->v = 0;
        point++;
        vertex0++;
        vertex1++;
        second0++;
        second1++;
        point->x = 0.0f;
        point->y = *size;
        point->z = 800.0f;
        second1->u = second0->u = vertex1->u = vertex0->u = 0;
        second1->v = second0->v = vertex1->v = vertex0->v = 0x1000;
        vertex0++;
        vertex1++;
        second0++;
        second1++;
        TransformSet(&self->mMatrix);
        TransformPoints(points0, points0, kPuffPoints);
        memcpy(points1, points0, kPuffPoints * sizeof(Vec4));
        memcpy(secondPoints0, points0, kPuffPoints * sizeof(Vec4));
        memcpy(secondPoints1, points0, kPuffPoints * sizeof(Vec4));
        points0 += kPuffPoints;
        points1 += kPuffPoints;
        secondPoints0 += kPuffPoints;
        secondPoints1 += kPuffPoints;
    }
    vertex0 = prim->mVertices[0];
    vertex1 = prim->mVertices[1];
    second0 = second->mVertices[0];
    second1 = second->mVertices[1];
    for (i = 0; i < self->mPuffs; i++) {
        for (k = 0; k < kPuffPoints; k++) {
            vertex1->q = vertex0->q = 0x1000;
            vertex1->mFlags = vertex0->mFlags = 0xFFF;
            vertex1->r = vertex0->r = 0x40;
            vertex1->g = vertex0->g = 0x40;
            vertex1->b = vertex0->b = 0x40;
            vertex1->a = vertex0->a = 0x30;
            vertex0++;
            vertex1++;
            second1->q = second0->q = 0x1000;
            second1->mFlags = second0->mFlags = 0xFFF;
            second1->r = second0->r = 0x30;
            second1->g = second0->g = 0x30;
            second1->b = second0->b = 0x30;
            second1->a = second0->a = 0x30;
            second0++;
            second1++;
        }
    }
    return 1;
}

#define ALLOCATE(field, size)                           \
    if ((field = GV_AllocMemory(size)) == NULL) {       \
        return -1;                                      \
    }                                                   \
    MemClear(field, size)

static s32 WaterfallInit(Waterfall* self, Matrix* at, s32 drops, const Vec4* angles, s32 color, f32 slowest, f32 fastest, f32 smallest,
                         f32 largest, f32 fall) {
    s32 i, k;
    Vec4* way;
    f32* speed;
    f32* size;
    f32 speeds, sizes;
    Texture* texture;
    Vec4 place;
    Angles turn;

    self->mTime = 0;
    self->mIsHidden = 0;
    self->mPieces = 16;
    self->mInPiece = drops;
    self->mPuffs = 0;
    self->mSplashes = 0;
    place.z = place.y = place.x = 0.0f;
    place.w = 1.0f;
    self->mGround = 0.0f;
    turn.z = turn.y = turn.x = 0;
    self->mSpread.z = self->mSpread.y = self->mSpread.x = 0.0f;
    self->mSpread.w = 1.0f;
    self->mAngles.x = angles->x;
    self->mAngles.y = angles->y;
    self->mAngles.z = angles->z;
    self->mSlowest = slowest;
    self->mFastest = fastest;
    self->mSmallest = smallest;
    self->mLargest = largest;
    self->mColor = color;
    self->mFall = fall;
    TransformMake(&place, &turn);
    TransformGet2(&self->mMatrix);
    ALLOCATE(self->mWays, self->mInPiece * (self->mPieces * sizeof(Vec4)));
    ALLOCATE(self->mSpeeds, self->mInPiece * (self->mPieces * sizeof(f32)));
    ALLOCATE(self->mSizes, self->mInPiece * (self->mPieces * sizeof(f32)));
    speeds = self->mFastest - self->mSlowest;
    sizes = self->mLargest - self->mSmallest;
    way = self->mWays;
    speed = self->mSpeeds;
    size = self->mSizes;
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
            offset.x = self->mSpread.x * RandomBothWays();
            offset.y = self->mSpread.y * RandomBothWays();
            offset.z = self->mSpread.z * RandomBothWays();
            offset.w = 1.0f;
            TransformMove(&offset);
            TransformGet2(&start);
            *way = start.mRow[2];
            *speed = speeds * Random01() + self->mSlowest;
            *size = sizes * Random01() + self->mSmallest;
            way++;
            speed++;
            size++;
        }
    }
    if (self->mPuffs > 0) {
        ALLOCATE(self->mPuffPlaces, self->mPuffs * sizeof(Vec4));
        ALLOCATE(self->mPuffWays, self->mPuffs * sizeof(Vec4));
        ALLOCATE(self->mPuffSpeeds, self->mPuffs * sizeof(f32));
        ALLOCATE(self->mPuffSizes, self->mPuffs * sizeof(f32));
        ALLOCATE(self->mPuffWaits, self->mPuffs * sizeof(s16));
        {
            Vec4* place = self->mPuffPlaces;
            Vec4* way = self->mPuffWays;
            f32* speed = self->mPuffSpeeds;
            f32* size = self->mPuffSizes;
            s16* wait = self->mPuffWaits;
            f32 speeds = self->mFastest - self->mSlowest;

            for (i = 0; i < self->mPuffs; i++) {
                *place++ = self->mMatrix.mRow[3];
                *way++ = self->mMatrix.mRow[2];
                *speed++ = self->mSlowest + 0.6f * speeds;
                *size++ = 10.0f;
                *wait++ = i * 10;
            }
        }
        {                           /* the same once more */
            s32 i = 0;
            Vec4* place = self->mPuffPlaces;
            Vec4* way = self->mPuffWays;
            f32* speed = self->mPuffSpeeds;
            f32* size = self->mPuffSizes;
            s16* wait = self->mPuffWaits;
            f32 speeds = self->mFastest - self->mSlowest;

            for (; i < self->mPuffs; i++) {
                *place++ = self->mMatrix.mRow[3];
                *way++ = self->mMatrix.mRow[2];
                *speed++ = self->mSlowest + 0.6f * speeds;
                *size++ = 10.0f;
                *wait++ = i * 10;
            }
        }
    }
    self->mDrops = PrimNew(kPrimBlended | kPrimTextured | kPrimSpritesTurned, self->mPieces, self->mInPiece, 0);
    if (self->mDrops == NULL) {
        return -1;
    }
    texture = TextureFind(0xEE9FA0);
    WaterfallMakeDrops(self, self->mDrops, texture);
    if (self->mPuffPrim != NULL && self->mPuffPrim2 != NULL) {
        WaterfallMakePuffs(self, self->mPuffPrim, self->mPuffPrim2, texture);
    }
    if (self->mSplashes > 0) {
        ALLOCATE(self->mSplashPlaces, self->mSplashes * sizeof(Vec4));
        ALLOCATE(self->mSplashWays, self->mSplashes * sizeof(Vec4));
        ALLOCATE(self->mSplashSpeeds, self->mSplashes * sizeof(f32));
        ALLOCATE(self->mSplashTimes, self->mSplashes * sizeof(s16));
        ActorLink(self, NewBubbleStreams(self->mName, self->mSplashPlaces, self->mSplashTimes, self->mSplashes, 0, 12, 16));
        self->mHasSpray = 0;
        PSMTX44Copy(&self->mMatrix, &self->mSprayAt);
        self->x160_ = 200.0f;
        self->x164_ = 300.0f;
        self->mHasSnakeSpray = 0;
        self->mSnakeIsWet = 1;
        self->mSnakeSprayName = NameHash("\xA5\xD7\xA5\xEC\xA5\xA4\xA5\xE4\xA1\xBC\xCE\xAE\xBF\xE5\xC8\xF4\xCB\xF5");    /* "player: spray of running water" */
        PSMTX44Copy(&self->mMatrix, &self->mSnakeSprayAt);
        self->x1b4_ = 50.0f;
        self->x1b8_ = 100.0f;
        self->mSound = 0;
        self->mSnakeSound = 0;
        self->mSoundAt = gVBlankTotal;
        self->mSnakeSoundAt = gVBlankTotal;
        self->mSoundWait = sSoundWaits[rand() % 4];
        self->mSnakeSoundWait = sSoundWaits[rand() % 4];
        self->mPushX = 0.0f;
        self->mPushY = 0.0f;
    }
    return 0;
}

static s32 WaterfallMessage(Waterfall* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        self->mIsHidden = 0;
        break;
    case 1:
        self->mIsHidden = 1;
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneWaterfall(Matrix* at, s32 drops, const Vec4* angles, s32 color, f32 slowest, f32 fastest, f32 smallest, f32 largest,
                        f32 fall) {
    Waterfall* self = ActorNew(9, kActorNoLowMemory, sizeof(Waterfall), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WaterfallUpdate, (ActorFunc)WaterfallEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMaps = gTextureSet;
        self->mName = 0;
        if (WaterfallInit(self, at, drops, angles, color, slowest, fastest, smallest, largest, fall) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)WaterfallMessage);
    }
    return self;
}
