#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/AshCloud.h"
#include "Game/BigExplosion.h"
#include "Game/BlastSmoke.h"
#include "Game/Effects.h"
#include "Game/Explosion.h"
#include "Game/GameTask.h"
#include "Game/Map.h"
#include "Game/SmokeTrail.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* A big explosion: 512 glowing bits that fly off as short lines and bounce off the floor and the nearest walls, trails of smoke, more
   smoke, ash and a shaking pad. */

#define PI 3.1415937f                       /* the game's */

enum { kGroups = 16, kBits = 32, kLife = 600, kBounceTime = 15 };

/* on which side of a wall the bits stay */
enum { kNoWall = 0, kStayBelow = 1, kStayAbove = 2 };

typedef struct BigExplosion {
    Actor mActor;                           /* 0x0000 */
    s32 mLife;                              /* 0x0030 */
    s32 mShake, mShake2;                    /* 0x0034  frames, of the pad's two motors */
    s32 mCount;                             /* 0x003C  how many there were when it began */
    s32 mNumber;                            /* 0x0040 */
    s32 x44_;
    s32 mHasFloor;                          /* 0x0048 */
    f32 mFloor;                             /* 0x004C */
    s32 mSideX;                             /* 0x0050  a wall across x */
    f32 mWallX;                             /* 0x0054 */
    s32 mSideZ;                             /* 0x0058 */
    f32 mWallZ;                             /* 0x005C */
    Vec4 mPlace;                            /* 0x0060 */
    Vec4 mWays[kGroups * kBits];            /* 0x0070  w: an angle for the trembling */
    Prim* mPrim;                            /* 0x2070 */
} BigExplosion;
CHECK_SIZEOF(BigExplosion, 0x2074);

s32 lbl_8057EFF0;
static s32 sNumber;                         /* of the newest one */


static void PointAdd(Vec4* to, Vec4* from, Vec4* by);
static void VecMultiply(Vec4* to, Vec4* by);

static void BigExplosionUpdate(BigExplosion* self) {
    s32 i, k;
    s32 alpha;
    Vec4* way;
    Vec4* point;
    Vec4* before;
    PrimVertex* vertex;
    s32 buffer;
    Vec4 drag;
    Vec4 shake;

    if (self->mNumber == sNumber) {
        lbl_80556E24 = self->mLife * 1024 / kLife;
    }
    MapsGrounds(gTextureSet);
    drag.x = 0.97f;
    drag.y = 0.97f;
    drag.z = 0.97f;
    way = self->mWays;
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    alpha = self->mLife * 255 / kLife;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    vertex = self->mPrim->mVertices[buffer];
    before++;
    if (alpha < 0) {
        alpha = 0;
    }
    if (kLife - self->mLife < kBounceTime) {
        for (i = 0; i < kGroups; i++) {
            if (i < 8) {
                way->w += PI * 0.0002f;
            } else {
                way->w -= PI * 0.0002f;
            }
            shake.x = 20.0f * cosf(way->w);
            shake.y = 20.0f * sinf(way->w);
            shake.z = 20.0f * sinf(way->w);
            for (k = 0; k < kBits; k++) {
                *point++ = *before;
                VecMultiply(way, &drag);
                way->y += kGravity / 8.0f;
                PointAdd(point, before, way);
                PointAdd(point, point, &shake);
                if (self->mSideX == kStayBelow) {
                    if (point->x > self->mWallX) {
                        point->x = self->mWallX - 10.0f;
                        way->x = -way->x;
                    }
                } else if (self->mSideX == kStayAbove) {
                    if (point->x < self->mWallX) {
                        point->x = 10.0f + self->mWallX;
                        way->x = -way->x;
                    }
                }
                if (self->mSideZ == kStayBelow) {
                    if (point->z > self->mWallZ) {
                        point->z = self->mWallZ - 10.0f;
                        way->z = -way->z;
                    }
                } else if (self->mSideZ == kStayAbove) {
                    if (point->z < self->mWallZ) {
                        point->z = 10.0f + self->mWallZ;
                        way->z = -way->z;
                    }
                }
                if (way->y < 0.0f && self->mHasFloor && self->mFloor >= point->y) {
                    point->y = 10.0f + self->mFloor;
                    way->y = -way->y;
                }
                vertex[0].a = alpha;
                vertex[1].a = alpha;
                point++;
                before += 2;
                way++;
                vertex += 2;
            }
        }
    } else {
        for (i = 0; i < kGroups; i++) {
            if (i < 8) {
                way->w += PI * 0.0002f;
            } else {
                way->w -= PI * 0.0002f;
            }
            shake.x = 20.0f * cosf(way->w);
            shake.y = 20.0f * sinf(way->w);
            shake.z = 20.0f * sinf(way->w);
            shake.x = 0.0f;
            shake.y = 0.0f;
            shake.z = 0.0f;
            for (k = 0; k < kBits; k++) {
                *point++ = *before;
                VecMultiply(way, &drag);
                way->y += kGravity / 8.0f;
                PointAdd(point, before, way);
                PointAdd(point, point, &shake);
                vertex[0].a = alpha;
                vertex[1].a = alpha;
                point++;
                before += 2;
                way++;
                vertex += 2;
            }
        }
    }
    if (!GameStatus(0x10000000)) {
        if (self->mShake > 0) {
            self->mShake--;
            PadMotorSet(0, Random() & 1);
        }
        if (self->mShake2 > 0) {
            f32 strength;
            u32 most;

            self->mShake2--;
            strength = fn_7F2050F8(&self->mPlace, 1.0f);
            most = ((u32)Random() & 0xF) + 240;
            PadMotor2Set(0, most * strength);
        }
    }
    self->mLife--;
    if (self->mLife < -1) {
        ActorEnd(self);
    }
}

/* PSVECAdd wants the result last and these are passed on as they come: `by` gets the sum, `to` stays as it was. The game's mistake. */
static void PointAdd(Vec4* to, Vec4* from, Vec4* by) {
    PSVECAdd(to, from, by);
}

static void VecMultiply(Vec4* to, Vec4* by) {
    to->x *= by->x;
    to->y *= by->y;
    to->z *= by->z;
}

static void BigExplosionEnd(BigExplosion* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
    if (--lbl_8057EFF0 <= 0) {
        lbl_8057EFF0 = 0;
    }
    if (lbl_8057EFF0 == 0) {
        GameStatusClear(0x10);
    }
}

static void BigExplosionMakePrim(BigExplosion* self, Prim* prim, Texture* texture, Vec4* place) {
    s32 i;
    Vec4* point1;
    Vec4* point2;
    PrimVertex* vertex1;
    s32 k;
    Vec4 tip;
    PrimVertex* vertex2;

    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    vertex1 = prim->mVertices[0];
    vertex2 = prim->mVertices[1];
    point1 = prim->mPoints[0];
    point2 = prim->mPoints[1];
    tip = *place;
    tip.y += 10.0f;
    for (i = 0; i < kGroups; i++) {
        for (k = 0; k < kBits; k++) {
            point1[0] = tip;
            point2[0] = tip;
            vertex1[0].u = vertex2[0].u = 0x1000;
            vertex1[0].v = vertex2[0].v = 0x1000;
            vertex1[0].mFlags = vertex2[0].mFlags = 0x8FFF;
            vertex1[0].q = vertex2[0].q = 0x1000;
            vertex1[0].r = vertex2[0].r = 0xFF;
            vertex1[0].g = vertex2[0].g = 0x80;
            vertex1[0].b = vertex2[0].b = 0x20;
            vertex1[0].a = vertex2[0].a = 0xFF;
            point1[1] = *place;
            point2[1] = *place;
            vertex1[1].u = vertex2[1].u = 0;
            vertex1[1].v = vertex2[1].v = 0;
            vertex1[1].mFlags = vertex2[1].mFlags = 0xFFF;
            vertex1[1].q = vertex2[1].q = 0x1000;
            vertex1[1].r = vertex2[1].r = 0xFF;
            vertex1[1].g = vertex2[1].g = 0x80;
            vertex1[1].b = vertex2[1].b = 0x20;
            vertex1[1].a = vertex2[1].a = 0xFF;
            point1 += 2;
            point2 += 2;
            vertex2 += 2;
            vertex1 += 2;
        }
    }
}

/* Both ends of a wall lie on the same side of a place: it isn't next to it. */
#define IS_PAST(a, b, at) ((a) > (at) && (b) > (at) || (a) < (at) && (b) < (at))

static s32 BigExplosionInit(BigExplosion* self, Vec4* place, s32 r5) {
    Prim* prim;
    s32 i;
    f32 yaw;
    s32 k;
    u32 grounds;
    s32 hasFloor, count;
    Texture* texture;
    ControlWall walls[2];
    Vec4 way;
    f32 heights[2];
    s32 kinds[2];
    Angles blast, turn;
    Vec4* ways;
    f32 pitch, height;

    SoundPlayAt(0x42, place, 1);
    NewAshCloud(place, kLife);
    texture = TextureFind(0xE5A6BC);
    prim = self->mPrim = PrimNew(0x1B0001, kGroups, 2 * kBits, 0);
    if (prim == NULL) {
        return -1;
    }
    BigExplosionMakePrim(self, prim, texture, place);
    prim->mFlags &= ~0x3000;
    PrimUseTexture(prim, gTextureSet);
    way.x = 0.0f;
    way.y = 0.0f;
    turn.z = 0;
    ways = self->mWays;
    for (i = 0; i < kGroups; i++) {
        for (k = 0; k < kBits; k++) {
            way.z = 300.0f * Random01() + 1.0f;
            turn.x = Random() & 0xFFF;
            turn.y = Random() & 0x7FF;
            TransformMake(&lbl_7F493220, &turn);
            TransformDirections(&way, ways, 1);
            ways->w = 2.0f * PI * Random01();
            ways++;
        }
    }
    self->mHasFloor = 0;
    self->mSideX = kNoWall;
    self->mSideZ = kNoWall;
    grounds = MapsGrounds(gTextureSet);
    hasFloor = fn_7F106A30(grounds, place, 15, 0) & 1;
    if (hasFloor) {
        fn_7F106FC0(heights);
        self->mHasFloor = 1;
        self->mFloor = heights[0];
    }
    count = fn_7F1081A8(grounds, place, 1000, 15, 0, 1000);
    blast.y = 0;
    blast.z = 0;
    pitch = 0.0f;
    if (count) {
        fn_7F108634(walls, kinds);
        fn_7F108740(&way);
        if (walls[0].x0 - walls[0].x1 == 0.0f) {
            if (!IS_PAST(walls[0].z0, walls[0].z1, place->z)) {
                if (place->x < walls[0].x0) {
                    self->mSideX = kStayBelow;
                } else {
                    self->mSideX = kStayAbove;
                }
                self->mWallX = walls[0].x0;
            }
        } else if (count >= 2 && walls[1].x0 - walls[1].x1 == 0.0f) {
            if (!IS_PAST(walls[1].z0, walls[1].z1, place->z)) {
                if (place->x < walls[1].x0) {
                    self->mSideX = kStayBelow;
                } else {
                    self->mSideX = kStayAbove;
                }
                self->mWallX = walls[1].x0;
            }
        }
        if (walls[0].z0 - walls[0].z1 == 0.0f) {
            if (!IS_PAST(walls[0].x0, walls[0].x1, place->x)) {
                if (place->z < walls[0].z0) {
                    self->mSideZ = kStayBelow;
                } else {
                    self->mSideZ = kStayAbove;
                }
                self->mWallZ = walls[0].z0;
            }
        } else if (count >= 2 && walls[1].z0 - walls[1].z1 == 0.0f) {
            if (!IS_PAST(walls[1].x0, walls[1].x1, place->x)) {
                if (place->z < walls[1].z0) {
                    self->mSideZ = kStayBelow;
                } else {
                    self->mSideZ = kStayAbove;
                }
                self->mWallZ = walls[1].z0;
            }
        }
        yaw = Atan2F(way.x, way.z);
        blast.y = (s32)(0.5f + 2048.0f * yaw / PI) & 0xFFF;
        pitch = PI / 2.0f;
        if (hasFloor) {
            height = place->y - heights[0];
            if (height > 0.0f) {
                pitch += asinf(0.001f * height);
            }
        }
    }
    blast.x = (s32)(0.5f + 1024.0f * pitch / PI) & 0xFFF;
    self->mLife = kLife;
    fn_7F1C7B2C(0, 0x200, 10, place);
    NewBlastSmoke(place, &blast);
    self->mNumber = sNumber;
    self->mCount = lbl_8057EFF0;
    if (lbl_8057EFF0 == 1) {
        GameStatusSet(0x10);
    }
    self->mShake = 7;
    self->mShake2 = 15;
    for (i = 0; i < 4; i++) {
        way.x = 0.0f;
        way.y = 0.5f * (150.0f * Random01()) + 75.0f;
        way.z = 0.0f;
        turn.x = Random() & 0x7FF;
        turn.y = Random() & 0xFFF;
        turn.z = 0;
        TransformMake(&lbl_7F493220, &turn);
        TransformDirections(&way, &way, 1);
        NewSmokeTrail(place, &way, 20);
    }
    return 0;
}

void* NewBigExplosion(Vec4* place, s32 r4) {
    BigExplosion* self = ActorNew(6, kActorNoLowMemory, sizeof(BigExplosion), 0);

    if (self != NULL) {
        self->mPlace = *place;
        lbl_8057EFF0++;
        sNumber++;
        ActorSetFuncs(self, (ActorFunc)BigExplosionUpdate, (ActorFunc)BigExplosionEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BigExplosionInit(self, place, r4) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
