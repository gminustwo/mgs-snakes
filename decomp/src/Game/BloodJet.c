#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/BoxFallen.h"
#include "Game/EffectTools.h"
#include "Game/Effects.h"
#include "Game/JeepSnake.h"
#include "Game/Map.h"
#include "Game/Status.h"
#include "Game/Walls.h"

/* Blood that spurts from a wound, in jets of changing strength and direction, and spots where the drops reach the ground. */

enum { kPieces = 4, kDrops = 16, kAllDrops = kPieces * kDrops };

/* A drop's or a spot's state is the w of its speed or of its first point. */
#define kFree 0.0f
#define kFlies 1.0f
#define kDone 2.0f

typedef struct BloodJet {
    Actor mActor;                   /* 0x000 */
    s32 x30_;
    const Matrix* mPart;            /* 0x034  what the wound is on */
    Vec4 mOffset;                   /* 0x038  the wound, seen from there */
    Vec4 mDirection;                /* 0x048 */
    Prim* mDrops;                   /* 0x058 */
    Prim* mMiddles;                 /* 0x05C  one more between each two drops */
    Prim* mSpots;                   /* 0x060 */
    Vec4 mSpeeds[kAllDrops];        /* 0x064 */
    f32 mStrength;                  /* 0x464  mm a frame */
    Angles mTurn;                   /* 0x468  off the direction */
    s32 x470_;                      /* 0x470  counts down from 64; nothing here reads it */
    s32 mTime;                      /* 0x474  frames left */
    s32 x478_[2];
    f32 mHeights[2];                /* 0x480  a little above the ground (fn_7F106FC0) */
} BloodJet;
CHECK_SIZEOF(BloodJet, 0x488);

/* the corners of a square that lies there, turned at random */
static void SpotPlace(Vec4* corners, Vec4* place, Angles* slope, f32 half) {
    Vec4 square[4];
    Angles turn;

    turn.x = 0;
    turn.y = 0;
    turn.z = Random() & 0xFFF;
    square[0].x = -half;
    square[0].y = half;
    square[0].z = 0.0f;
    square[1].x = half;
    square[1].y = half;
    square[1].z = 0.0f;
    square[2].x = -half;
    square[2].y = -half;
    square[2].z = 0.0f;
    square[3].x = half;
    square[3].y = -half;
    square[3].z = 0.0f;
    TransformMake(&lbl_7F493220, &turn);
    TransformPoints(square, corners, 4);
    TransformMake(place, slope);
    TransformPoints(corners, corners, 4);
}

static void BloodJetUpdate(BloodJet* self) {
    s32 n, m, i, k;
    Vec4* speed;
    ControlWall floors[2];
    Vec4 places[4];
    Angles slopes[4];
    Vec4 at, start, way;
    Vec4* middle;
    Vec4 last;
    f32 heights[2];
    Angles turn;
    s32 buffer;
    Vec4* point;
    Vec4* before;
    s32 kinds[2];
    PrimSprite* middleSprite;
    s32 left;
    PrimSprite* sprite;
    PrimVertex* vertex;
    s32 started, count, alpha, grounds;

    if (!GameStatus(0x10000000) && gIsCleaning) {
        ActorEnd(self);
        return;
    }
    grounds = MapsGrounds(gTextureSet);
    PrimUseTexture(self->mDrops, gTextureSet);
    PrimUseTexture(self->mMiddles, gTextureSet);
    PrimUseTexture(self->mSpots, gTextureSet);
    self->mDrops->mBuffer ^= 1;
    self->mMiddles->mBuffer ^= 1;
    self->mSpots->mBuffer ^= 1;
    buffer = self->mDrops->mBuffer;
    TransformSet((Matrix*)self->mPart);
    TransformPoints(&self->mOffset, &start, 1);
    TransformDirections(&self->mDirection, &way, 1);
    VecNormalize(&way, &way);
    middleSprite = self->mMiddles->mVertices[buffer];
    sprite = self->mDrops->mVertices[buffer];
    middle = self->mMiddles->mPoints[buffer];
    point = self->mDrops->mPoints[buffer];
    before = self->mDrops->mPoints[1 - buffer];
    last = *point;
    speed = self->mSpeeds;
    started = 0;
    count = 0;
    for (i = 0; i < kPieces; i++) {
        for (k = 0; k < kDrops; k++) {
            if (speed->w == kFree) {
                if (!started && (Random() & 7)) {
                    started = 1;
                    speed->x = way.x * self->mStrength;
                    speed->y = way.y * self->mStrength;
                    speed->z = way.z * self->mStrength;
                    turn.x = self->mTurn.x + (Random() & 0x3F);
                    turn.y = self->mTurn.y + (Random() & 0x3F);
                    turn.z = self->mTurn.z + (Random() & 0x3F);
                    TransformMake(&lbl_7F493220, &turn);
                    TransformDirections(speed, speed, 1);
                    *point = start;
                    speed->w = kFlies;
                }
            } else if (speed->w == kFlies) {
                point->x = before->x + speed->x;
                point->y = before->y + speed->y;
                point->z = before->z + speed->z;
                middle->x = 0.5f * (point->x + last.x);
                middle->y = 0.5f * (point->y + last.y);
                middle->z = 0.5f * (point->z + last.z);
                last = *point;
                speed->y += -0.5f;
                middleSprite->a = 64;
                sprite->a = 64;
                if (count < 4 && point->y < self->mHeights[0]) {
                    at.x = point->x > start.x ? point->x - 30.0f : point->x + 30.0f;
                    if (point->z > start.z) {
                        at.z = point->z - 30.0f;
                    } else {
                        at.z = point->z + 30.0f;
                    }
                    at.y = point->y;
                    if (fn_7F106A30(grounds, &at, 1, 0x10) & 1) {
                        fn_7F106DDC(floors, kinds);
                        if (!(kinds[0] & 0x800)) {
                            FloorAngles(&floors[0], &slopes[count]);
                            fn_7F106FC0(heights);
                            heights[0] += 2.0f;
                            places[count].x = at.x;
                            places[count].y = heights[0];
                            places[count].z = at.z;
                            count++;
                        }
                    }
                    speed->w = kDone;
                }
            } else {
                middleSprite->a = 0;
                sprite->a = 0;
            }
            middleSprite++;
            sprite++;
            middle++;
            point++;
            before++;
            speed++;
        }
    }
    if (!(Random() & 3) || self->mStrength < 3.0f) {
        self->mTurn.x = (Random() & 0x1FF) - 0x100;
        self->mTurn.y = (Random() & 0x1FF) - 0x100;
        self->mTurn.z = (Random() & 0x1FF) - 0x100;
        self->mStrength = 0.5f * (10.0f * (1.0f + Random01()));
    } else {
        self->mTurn.x += (Random() & 0x3F) - 0x20;
        self->mTurn.y += (Random() & 0x3F) - 0x20;
        self->mTurn.z += (Random() & 0x3F) - 0x20;
        self->mStrength *= 0.97f;
    }
    left = self->mTime < 64 ? self->mTime : 64;
    alpha = left;
    if (left < 0) {
        alpha = 0;
    }
    point = self->mSpots->mPoints[buffer];
    vertex = self->mSpots->mVertices[buffer];
    before = self->mSpots->mPoints[1 - buffer];
    *(Vec4*)&last = *(Vec4*)point;          /* nothing reads it */
    for (n = 0; n < kPieces; n++) {
        for (m = 0; m < kDrops; m++) {
            if (before->w == kFree) {
                if (count > 0) {
                    count--;
                    SpotPlace(point, &places[count], &slopes[count], 0.5f * (30.0f * (1.0f + Random01())));
                    point->w = kFlies;
                }
                vertex += 4;
                point += 4;
                before += 4;
            } else if (before->w == kFlies) {
                point->w = kDone;
                before->w = kDone;
                *point++ = *before++;
                *point++ = *before++;
                *point++ = *before++;
                *point++ = *before++;
                vertex += 4;
            } else if (before->w == kDone) {
                vertex++->a = alpha;
                vertex++->a = alpha;
                vertex++->a = alpha;
                vertex++->a = alpha;
                point += 4;
                before += 4;
            } else {
                vertex += 4;
                point += 4;
                before += 4;
            }
        }
    }
    self->x470_--;
    if (--self->mTime < 0) {
        ActorEnd(self);
    }
}

static void BloodJetEnd(BloodJet* self) {
    self->mDrops = fn_7F1C6BB4(self->mDrops);
    self->mMiddles = fn_7F1C6BB4(self->mMiddles);
    self->mSpots = fn_7F1C6BB4(self->mSpots);
}

#define kPi 3.1415937f

static void BloodJetMakeDrops(BloodJet* self, Prim* prim, Texture* texture) {
    PrimSprite* sprite;
    PrimSprite* sprite2;
    s32 i, k;
    f32 angle, size;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    sprite = prim->mVertices[0];
    sprite2 = prim->mVertices[1];
    for (i = 0; i < kPieces; i++) {
        for (k = 0; k < kDrops; k++) {
            sprite2->u0 = sprite->u0 = 0;
            sprite2->v0 = sprite->v0 = 0;
            sprite2->u1 = sprite->u1 = 0x1000;
            sprite2->v1 = sprite->v1 = 0x1000;
            angle = Random01();
            size = 0.5f * (20.0f * (1.0f + Random01()));
            angle = 2.0f * kPi * angle;
            sprite2->mWidth = sprite->mWidth = size * cosf(angle);
            sprite2->mHeight = sprite->mHeight = size * sinf(angle);
            sprite2->r = sprite->r = 16;
            sprite2->g = sprite->g = 0;
            sprite2->b = sprite->b = 0;
            sprite2->a = sprite->a = 0;
            sprite++;
            sprite2++;
        }
    }
}

#define CORNER(n, uu, vv, flags)                      \
    vertex[n].u = vertex2[n].u = uu;                  \
    vertex[n].v = vertex2[n].v = vv;                  \
    vertex[n].q = vertex2[n].q = 0x1000;              \
    vertex[n].mFlags = vertex2[n].mFlags = flags;     \
    vertex[n].r = vertex2[n].r = 16;                  \
    vertex[n].g = vertex2[n].g = 0;                   \
    vertex[n].b = vertex2[n].b = 0;                   \
    vertex[n].a = vertex2[n].a = 0

static void BloodJetMakeSpots(BloodJet* self, Prim* prim, Texture* texture) {
    PrimVertex* vertex;
    PrimVertex* vertex2;
    s32 i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    vertex = prim->mVertices[0];
    vertex2 = prim->mVertices[1];
    for (i = 0; i < kPieces; i++) {
        for (k = 0; k < kDrops; k++) {
            CORNER(0, 0, 0, 0x8FFF);
            CORNER(1, 0x1000, 0, 0x8FFF);
            CORNER(2, 0, 0x1000, 0xFFF);
            CORNER(3, 0x1000, 0x1000, 0xFFF);
            vertex += 4;
            vertex2 += 4;
        }
    }
}

static s32 BloodJetInit(BloodJet* self) {
    s32 n;
    Texture* texture;
    Prim* prim;
    Vec4* point;
    Vec4* point2;
    s32 m;
    Vec4* speed;
    Vec4 at;
    s32 i, k;

    texture = TextureFind(0xA76C93);
    prim = self->mDrops = PrimNew(kPrimSpritesTurned | kPrimBlended | kPrimFog | kPrimTextured, kPieces, kDrops, 0);
    if (prim == NULL) {
        return -1;
    }
    BloodJetMakeDrops(self, prim, texture);
    prim->mFlags &= ~0x3000;
    prim = self->mMiddles = PrimNew(kPrimSpritesTurned | kPrimBlended | kPrimFog | kPrimTextured, kPieces, kDrops, 0);
    if (prim == NULL) {
        return -1;
    }
    BloodJetMakeDrops(self, prim, texture);
    prim->mFlags &= ~0x3000;
    prim = self->mSpots = PrimNew(kPrimStrip | kPrimBlended | kPrimFog | kPrimTextured | 0x10000, kPieces, kDrops * 4, 0);
    if (prim == NULL) {
        return -1;
    }
    BloodJetMakeSpots(self, prim, texture);
    prim->mFlags &= ~0x3000;
    at = self->mPart->mRow[3];
    point = self->mDrops->mPoints[0];
    point2 = self->mDrops->mPoints[1];
    speed = self->mSpeeds;
    for (n = 0; n < kPieces; n++) {
        for (m = 0; m < kDrops; m++) {
            *point++ = at;
            *point2++ = at;
            speed->w = kFree;
            speed++;
        }
    }
    point = self->mMiddles->mPoints[0];
    point2 = self->mMiddles->mPoints[1];
    for (i = 0; i < kPieces; i++) {
        for (k = 0; k < kDrops; k++) {
            *point++ = at;
            *point2++ = at;
        }
    }
    point = self->mSpots->mPoints[0];
    point2 = self->mSpots->mPoints[1];
    for (i = 0; i < kPieces; i++) {
        for (k = 0; k < kDrops * 4; k++) {
            *point = at;
            *point2 = at;
            point->w = kFree;
            point2->w = kFree;
            point++;
            point2++;
        }
    }
    self->x470_ = 64;
    self->mTime = 600 + 64;
    self->mTurn.x = Random() & 0x1FF;
    self->mTurn.y = Random() & 0x1FF;
    self->mTurn.z = Random() & 0x1FF;
    self->mStrength = 10.0f * Random01();
    if (fn_7F106A30(MapsGrounds(gTextureSet), &at, 1, 0x10) & 1) {
        fn_7F106FC0(self->mHeights);
        self->mHeights[0] += 30.0f;
    } else {
        self->mHeights[0] = 30.0f + at.y;
    }
    return 0;
}

void* fn_7F1E44B4(const Matrix* part, const Vec4* at, const Vec4* direction) {
    BloodJet* self;

    if (gState->mFlags & 8) {
        return NULL;
    }
    if (JeepSnakeIsThere()) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(BloodJet), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodJetUpdate, (ActorFunc)BloodJetEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPart = part;
        self->mOffset = *(Vec4*)at;
        self->mDirection = *(Vec4*)direction;
        if (BloodJetInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
