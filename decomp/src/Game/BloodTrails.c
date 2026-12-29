#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Blood.h"
#include "Game/BloodTrails.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/MarkList.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Walls.h"

/* Blood that hit a wall or the ground: a trail of eight splashes, each smaller than the one before, that appear one after the other.
   There are 63 trails for everybody. Each splash of a trail is in another prim, and has the same number there. */

enum { kSplashes = 8, kTrails = 64, kPictures = 5 };    /* the last trail is no trail: see BloodTrailsUpdate */

typedef struct BloodTrails {
    Actor mActor;                   /* 0x000 */
    s32 x30_;
    s32 mCheck;                     /* 0x034  frames in which splashes inside the boxes of Game/MarkList.c are taken away */
    s32 mNow;                       /* 0x038  the trail that was made last */
    s32 mNext;                      /* 0x03C  the oldest one, which fades */
    Vec4 mCorners[kSplashes][4];    /* 0x040  of the last one */
    f32 mAlpha[kTrails];            /* 0x240 */
    Prim* mPrims[kSplashes];        /* 0x340 */
} BloodTrails;
CHECK_SIZEOF(BloodTrails, 0x360);

#define kPi 3.1415937f

static BloodTrails* sTrails;        /* 8057EFC8 */
static s32 sSeed;                   /* 8057EFCC */
static s32 sHasSeed;                /* 8057EFD0  1: random numbers come from sSeed. Nobody sets it any more */
s32 gIsCleaning;
static s32 sWait;                   /* 8057EFD8  frames until there may be another trail, 64 at first */

/* Given to the list of marks. */
static void BloodTrailsCheck(void* data) {
    BloodTrails* self = data;

    if (!GameStatus(0x10000000)) {
        self->mCheck = 124;
        sWait = 0;
    }
}

static void BloodTrailsClean(BloodTrails* self, s32 buffer) {
    s32 i, k;
    s32 isInside;
    Vec4* first;
    Vec4* point;

    self->mCheck--;
    for (i = 0; i < kSplashes; i++) {
        point = self->mPrims[i]->mPoints[buffer];
        for (k = 0; k < kTrails; k++) {
            first = point;
            isInside = 0;
            if (MarkBoxAt(point++) >= 0) {
                isInside = 1;
                point += 3;
            } else if (MarkBoxAt(point++) >= 0) {
                isInside = 1;
                point += 2;
            } else if (MarkBoxAt(point++) >= 0) {
                isInside = 1;
                point += 1;
            } else if (MarkBoxAt(point++) >= 0) {
                isInside = 1;
            }
            if (isInside) {
                Vec4 at = *first;

                first[1] = at;
                first[2] = at;
                first[3] = at;
            }
        }
    }
}

static void BloodTrailsStep(BloodTrails* self) {
    self->mNow++;
    if (self->mNow >= kTrails - 1) {
        self->mNow = 0;
    }
    self->mNext = self->mNow + 1;
    if (self->mNext >= kTrails - 1) {
        self->mNext = 0;
    }
    self->mAlpha[self->mNow] = 128.0f;
}

static void BloodTrailsUpdate(BloodTrails* self) {
    Vec4 far;
    Vec4* point2;
    Vec4* from;
    Vec4* point;
    Prim** prim;
    PrimVertex* vertex;
    PrimVertex* vertex2;
    s32 i;
    s32 k;
    s32 buffer;
    s32 count;
    s32 alpha;
    f32* alphas;

    for (i = 0; i < kSplashes; i++) {
        self->mPrims[i]->mGroups = 0x7FFFFFFF;
        self->mPrims[i]->mBuffer ^= 1;
    }
    buffer = self->mPrims[0]->mBuffer;
    if (self->mCheck) {
        gIsCleaning = 1;
        BloodTrailsClean(self, buffer);
    } else {
        gIsCleaning = 0;
    }
    /* the last four points lie 100 m away in the direction of the camera's z (a guess: for the order in which the prims are drawn) */
    PSVEC4Scale(&gChannels[kChannelMain].mCamera.mRow[2], &far, 100000.0f);
    prim = self->mPrims;
    for (i = 0; i < kSplashes; i++, prim++) {
        point = (*prim)->mPoints[buffer];
        point += (kTrails - 1) * 4;
        for (k = 0; k < 4; k++) {
            *point++ = far;
        }
    }
    count = 64 - sWait;
    if (self->mCheck <= 0 && count != 64) {
        if (count < 4) {
            count = 4;
        }
        if (count > kSplashes) {
            count = kSplashes;
        }
        from = self->mCorners[0];
        alphas = self->mAlpha;
        alphas += self->mNow;
        alpha = *alphas;
        for (i = 0; i < count; i++) {
            point = self->mPrims[i]->mPoints[buffer];
            vertex = self->mPrims[i]->mVertices[buffer];
            point2 = self->mPrims[i]->mPoints[1 - buffer];
            vertex2 = self->mPrims[i]->mVertices[1 - buffer];
            point += self->mNow * 4;
            vertex += self->mNow * 4;
            point2 += self->mNow * 4;
            vertex2 += self->mNow * 4;
            point[0] = *from;
            point2[0] = *from++;
            point[1] = *from;
            point2[1] = *from++;
            point[2] = *from;
            point2[2] = *from++;
            point[3] = *from;
            point2[3] = *from++;
            vertex[0].a = alpha;
            vertex[1].a = alpha;
            vertex[2].a = alpha;
            vertex[3].a = alpha;
            vertex2[0].a = alpha;
            vertex2[1].a = alpha;
            vertex2[2].a = alpha;
            vertex2[3].a = alpha;
            self->mPrims[i]->mFlags &= ~0x3000;
        }
    }
    alphas = self->mAlpha;
    alphas += self->mNext;
    alpha = *alphas;
    for (i = 0; i < kSplashes; i++) {
        vertex = self->mPrims[i]->mVertices[buffer];
        vertex += self->mNext * 4;
        vertex[0].a = alpha;
        vertex[1].a = alpha;
        vertex[2].a = alpha;
        vertex[3].a = alpha;
    }
    *alphas -= 2.0f;
    if (*alphas < 0.0f) {
        *alphas = 0.0f;
    }
    if (sWait > 0) {
        sWait--;
    }
}

/* sTrails stays set: nothing may leave blood after this. */
static void BloodTrailsEnd(BloodTrails* self) {
    s32 i;

    MarkRemove(self);
    for (i = 0; i < kSplashes; i++) {
        self->mPrims[i] = fn_7F1C6BB4(self->mPrims[i]);
    }
}

/* The angles of a wall for blood that comes that way. */
static void WallAngles(ControlWall* wall, Angles* to, Vec4* way) {
    Vec4 normal;
    Vec4 from;
    f32 yaw;

    to->x = 0;
    to->z = 0;
    normal.x = wall->z1 - wall->z0;
    normal.y = 0.0f;
    normal.z = wall->x1 - wall->x0;
    normal.w = 0.0f;
    VecNormalize(&normal, &normal);
    VecNormalize(way, &from);
    from.x = -from.x;
    if (PSVECDotProduct(&from, &normal) < 0.0f) {
        yaw = Atan2F(normal.z, normal.x);
    } else {
        yaw = kPi + Atan2F(normal.z, normal.x);
    }
    to->y = (s32)(0.5f + 2048.0f * yaw / kPi) & 0xFFF;
}

static void FloorNormalAngles(ControlWall* floor, Angles* to) {
    Vec4 normal;

    normal.x = floor->mNormalX;
    normal.y = floor->mNormalY;
    normal.z = floor->mNormalZ;
    fn_7F1C6BF4(&normal, &lbl_7F493220, to);
}

/* Two opposite corners and the ways from each to the other two. */
static void WallSides(Vec4* corners, Vec4* sides, ControlWall* wall) {
    corners[0].x = wall->x0;
    corners[0].y = wall->y0;
    corners[0].z = wall->z0;
    corners[0].w = 1.0f;
    corners[1].x = wall->x1;
    corners[1].y = wall->y1 + wall->mNormalZ;
    corners[1].z = wall->z1;
    corners[1].w = 1.0f;
    sides[0].x = 0.0f;
    sides[0].y = wall->mNormalX;
    sides[0].z = 0.0f;
    sides[0].w = 0.0f;
    sides[1].x = wall->x1 - wall->x0;
    sides[1].y = wall->y1 - wall->y0;
    sides[1].z = wall->z1 - wall->z0;
    sides[1].w = 0.0f;
    sides[2].x = wall->x0 - wall->x1;
    sides[2].y = wall->y0 + wall->mNormalX - (wall->y1 + wall->mNormalZ);
    sides[2].z = wall->z0 - wall->z1;
    sides[2].w = 0.0f;
    sides[3].x = 0.0f;
    sides[3].y = -wall->mNormalZ;
    sides[3].z = 0.0f;
    sides[3].w = 0.0f;
}

static void FloorSides(Vec4* corners, Vec4* sides, ControlWall* floor) {
    corners[0].x = floor->x0;
    corners[0].y = floor->y0;
    corners[0].z = floor->z0;
    corners[0].w = 1.0f;
    corners[1].x = floor->x2;
    corners[1].y = floor->y2;
    corners[1].z = floor->z2;
    corners[1].w = 1.0f;
    sides[0].x = floor->x1 - floor->x0;
    sides[0].y = floor->y1 - floor->y0;
    sides[0].z = floor->z1 - floor->z0;
    sides[0].w = 0.0f;
    sides[1].x = floor->x3 - floor->x0;
    sides[1].y = floor->y3 - floor->y0;
    sides[1].z = floor->z3 - floor->z0;
    sides[1].w = 0.0f;
    sides[2].x = floor->x1 - floor->x2;
    sides[2].y = floor->y1 - floor->y2;
    sides[2].z = floor->z1 - floor->z2;
    sides[2].w = 0.0f;
    sides[3].x = floor->x3 - floor->x2;
    sides[3].y = floor->y3 - floor->y2;
    sides[3].z = floor->z3 - floor->z2;
    sides[3].w = 0.0f;
}

static f32 SideOfLine(const Vec4* normal, const Vec4* from, const Vec4* to, const Vec4* at);
static void PlaneNormal(Vec4* to, const Vec4* a, const Vec4* b, const Vec4* c);

/* 1: all four points are inside a face, given by WallSides. */
static s32 PointsOnFace(Vec4* points, Vec4* corners, Vec4* sides) {
    Vec4 face[4];
    Vec4 normal;
    s32 i;
    f32 a, b, c;

    PSVEC4Add(&sides[0], &corners[0], &face[0]);
    face[1] = corners[0];
    face[2] = corners[1];
    PSVEC4Add(&sides[1], &corners[0], &face[3]);
    PlaneNormal(&normal, &face[0], &face[1], &face[2]);
    for (i = 4; --i >= 0; points++) {
        a = SideOfLine(&normal, &face[0], &face[1], points);
        b = SideOfLine(&normal, &face[1], &face[2], points);
        c = SideOfLine(&normal, &face[2], &face[0], points);
        if (a > 0.0f && b > 0.0f && c > 0.0f || a < 0.0f && b < 0.0f && c < 0.0f) {
            continue;
        }
        a = SideOfLine(&normal, &face[1], &face[2], points);
        b = SideOfLine(&normal, &face[2], &face[3], points);
        c = SideOfLine(&normal, &face[3], &face[1], points);
        if (a > 0.0f && b > 0.0f && c > 0.0f || a < 0.0f && b < 0.0f && c < 0.0f) {
            continue;
        }
        return 0;
    }
    return 1;
}

static f32 SideOfLine(const Vec4* normal, const Vec4* from, const Vec4* to, const Vec4* at) {
    Vec4 line;
    Vec4 way;

    PSVEC4Subtract(to, from, &line);
    PSVEC4Subtract(at, from, &way);
    fn_7F1156FC(&line, &line, &way);
    return PSVECDotProduct(&line, normal);
}

static void PlaneNormal(Vec4* to, const Vec4* a, const Vec4* b, const Vec4* c) {
    Vec4 way1;
    Vec4 way2;

    PSVEC4Subtract(b, a, &way1);
    PSVEC4Subtract(c, a, &way2);
    fn_7F1156FC(to, &way1, &way2);
    VecNormalize(to, to);
}

static f32 VecSize(const Vec4* v);

/* Whether a line leaves the first floor somewhere else than where it comes onto the second one, by more than 100: there is a gap between
   them. corners and sides: FloorSides of both. */
static s32 FloorsApart(Vec4* from, Vec4* to, Vec4* corners, Vec4* sides) {
    Vec4 points[4];
    Vec4 edges[4];
    Vec4 hits[2];
    Vec4 way;
    s32 i;
    s32 isMissed;
    f32 a, b;
    f32 along;

    PSVEC4Subtract(to, from, &way);
    VecSize(&way);
    points[0] = corners[0];
    PSVEC4Add(&sides[0], &corners[0], &points[1]);
    points[2] = corners[1];
    PSVEC4Add(&sides[1], &corners[0], &points[3]);
    PSVEC4Subtract(&points[1], &points[0], &edges[0]);
    PSVEC4Subtract(&points[2], &points[1], &edges[1]);
    PSVEC4Subtract(&points[3], &points[2], &edges[2]);
    PSVEC4Subtract(&points[0], &points[3], &edges[3]);
    for (i = 0, isMissed = 1; i < 4; i++) {
        Vec4 toPoint;
        Vec4 back;
        Vec4 edge;
        Vec4 off;
        Vec4 across;

        PSVEC4Subtract(&points[i], from, &toPoint);
        PSVEC4Subtract(from, &points[i], &back);
        VecNormalize(&edges[i], &edge);
        a = PSVECDotProduct(&back, &edge);
        b = PSVECDotProduct(&way, &edge);
        PSVEC4Scale(&edge, &off, a);
        PSVEC4Add(&toPoint, &off, &off);
        PSVEC4Scale(&edge, &across, b);
        PSVEC4Subtract(&way, &across, &across);
        a = VecSize(&across);
        if (0.0f == a) {
            a = 1e-7f;
        }
        b = VecSize(&off) / a;
        if (0.0f <= b && b < 1.0f) {
            PSVEC4Scale(&way, &hits[0], b);
            PSVEC4Add(&hits[0], from, &hits[0]);
            isMissed = 0;
            break;
        }
    }
    if (isMissed) {
        return 0;
    }
    PSVEC4Subtract(from, to, &way);
    VecSize(&way);
    points[0] = corners[2];
    PSVEC4Add(&sides[4], &corners[2], &points[1]);
    points[2] = corners[3];
    PSVEC4Add(&sides[5], &corners[2], &points[3]);
    PSVEC4Subtract(&points[1], &points[0], &edges[0]);
    PSVEC4Subtract(&points[2], &points[1], &edges[1]);
    PSVEC4Subtract(&points[3], &points[2], &edges[2]);
    PSVEC4Subtract(&points[0], &points[3], &edges[3]);
    for (i = 0, isMissed = 1; i < 4; i++) {
        Vec4 toPoint;
        Vec4 back;
        Vec4 edge;
        Vec4 off;
        Vec4 across;

        PSVEC4Subtract(&points[i], to, &toPoint);
        PSVEC4Subtract(to, &points[i], &back);
        VecNormalize(&edges[i], &edge);
        a = PSVECDotProduct(&back, &edge);
        along = PSVECDotProduct(&way, &edge);
        b = along;
        PSVEC4Scale(&edge, &off, a);
        PSVEC4Add(&toPoint, &off, &off);
        PSVEC4Scale(&edge, &across, b);
        PSVEC4Subtract(&way, &across, &across);
        a = VecSize(&across);
        b = VecSize(&off) / a;
        if (0.0f <= b && b < 1.0f) {
            PSVEC4Scale(&way, &hits[1], b);
            PSVEC4Add(&hits[1], to, &hits[1]);
            isMissed = 0;
            break;
        }
    }
    if (isMissed) {
        return 1;
    }
    PSVEC4Subtract(&hits[0], &hits[1], &way);
    return !(VecSize(&way) < 100.0f);
}

static f32 VecSize(const Vec4* v) {
    return PSVECMag(v);
}

/* Changes places so that the first has the greater x, y and z. */
static void SortVectors(Vec4* a, Vec4* b) {
    f32 kept;

    if (a->x < b->x) {
        kept = a->x;
        a->x = b->x;
        b->x = kept;
    }
    if (a->y < b->y) {
        kept = a->y;
        a->y = b->y;
        b->y = kept;
    }
    if (a->z < b->z) {
        kept = a->z;
        a->z = b->z;
        b->z = kept;
    }
}

/* 1: the floor is large enough. to: its middle corners, each moved 35 outward (nobody looks at them) */
static s32 FloorIsLarge(Vec4* to, ControlWall* floor) {
    Vec4 points[4];
    s32 i;
    f32 x, z;

    points[0].x = floor->x0;
    points[0].y = floor->y0;
    points[0].z = floor->z0;
    points[1].x = floor->x1;
    points[1].y = floor->y1;
    points[1].z = floor->z1;
    points[2].x = floor->x2;
    points[2].y = floor->y2;
    points[2].z = floor->z2;
    points[3].x = floor->x3;
    points[3].y = floor->y3;
    points[3].z = floor->z3;
    for (i = 0; i < 3; i++) {
        SortVectors(&points[i], &points[i + 1]);
    }
    for (i = 0; i < 2; i++) {
        SortVectors(&points[i], &points[i + 1]);
    }
    for (i = 0; i < 1; i++) {
        SortVectors(&points[i], &points[i + 1]);
    }
    x = points[1].x - points[2].x;
    z = points[1].z - points[2].z;
    if ((x < z ? x : z) < 510.0f) {
        return 0;
    }
    to[0].x = 35.0f + points[1].x;
    to[0].y = 35.0f + points[1].y;
    to[0].z = 35.0f + points[1].z;
    to[1].x = points[2].x - 35.0f;
    to[1].y = points[2].y - 35.0f;
    to[1].z = points[2].z - 35.0f;
    return 1;
}

/* The same for a wall. */
static s32 WallIsLarge(ControlWall* to, ControlWall* wall) {
    f32 x, z;
    f32 height;

    x = wall->x0 - wall->x1;
    z = wall->z0 - wall->z1;
    if (x < 0.0f) {
        to->x0 = 35.0f + wall->x0;
        to->x1 = wall->x1 - 35.0f;
        x *= -1.0f;
    } else {
        to->x1 = wall->x0 - 35.0f;
        to->x0 = 35.0f + wall->x1;
    }
    if (z < 0.0f) {
        to->z0 = 35.0f + wall->z0;
        to->z1 = wall->z1 - 35.0f;
        z *= -1.0f;
    } else {
        to->z1 = wall->z0 - 35.0f;
        to->z0 = 35.0f + wall->z1;
    }
    if ((x > z ? x : z) < 510.0f) {
        return 0;
    }
    z = wall->mNormalZ;
    x = wall->mNormalX;
    height = x > z ? z : x;
    if (height < 510.0f) {
        return 0;
    }
    to->mNormalZ = to->mNormalX = height - 70.0f;
    to->y0 = 35.0f + wall->y0;
    to->y1 = 35.0f + wall->y1;
    return 1;
}

/* A place on a wall, 15 back to where the blood came from. */
static void MoveOff(Vec4* at, Vec4* way, Vec4* back) {
    VecNormalize(way, back);
    back->x *= -15.0f;
    back->y *= -15.0f;
    back->z *= -15.0f;
    PSVEC4Add(at, back, at);
}


static s32 BloodTrailsOnWall(Vec4* at, Angles* angles, ControlWall* wall, f32 size, const Vec4* start) {
    ControlWall inner;
    Vec4 turned[4];
    Vec4 flat[4];
    s32 i;
    Vec4 corners[2];
    Vec4 moved;
    Vec4 step;
    Angles turn;
    Angles roll;
    Vec4* point;
    Vec4 sides[4];
    s16 swing;
    s16 side;
    f32 off;

    if (!WallIsLarge(&inner, wall)) {
        return 0;
    }
    if (sHasSeed) {
        side = RandomNext(&sSeed) & 1 ? 1 : -1;
    } else {
        side = Random() & 1 ? 1 : -1;
    }
    step.x = 0.0f;
    step.y = 0.0f;
    step.z = 0.0f;
    step.w = 1.0f;
    turn.x = sHasSeed ? (s16)(RandomNext(&sSeed) & 0xFFF) : (s16)(Random() & 0xFFF);
    swing = 0;
    turn.y = 0;
    turn.z = 0;
    roll.y = 0;
    roll.z = 0;
    point = sTrails->mCorners[0];
    flat[0].x = 15.0f;
    flat[1].x = 15.0f;
    flat[2].x = 15.0f;
    flat[3].x = 15.0f;
    flat[0].w = 1.0f;
    flat[1].w = 1.0f;
    flat[2].w = 1.0f;
    flat[3].w = 1.0f;
    WallSides(corners, sides, wall);
    for (i = kSplashes; i > 0; i--) {
        roll.x = sHasSeed ? (s16)(RandomNext(&sSeed) & 0xFFF) : (s16)(Random() & 0xFFF);
        off = sHasSeed ? i * (size * (64.0f * RandomNext01(&sSeed) + 64.0f)) + 128.0f : i * (size * (64.0f * Random01() + 64.0f)) + 128.0f;
        flat[0].y = off;
        flat[0].z = -off;
        flat[1].y = off;
        flat[1].z = off;
        flat[2].y = -off;
        flat[2].z = -off;
        flat[3].y = -off;
        flat[3].z = off;
        TransformMake(&lbl_7F493220, &turn);
        TransformPoints(&step, &moved, 1);
        TransformMake(&moved, &roll);
        TransformPoints(flat, turned, 4);
        TransformMake(at, angles);
        TransformPoints(turned, point, 4);
        PSVEC4Add(&moved, at, &moved);
        if (PointsOnFace(point, corners, sides)) {
            if (fn_7F10B744(gShownGrounds, start, &moved, 0x4F, 0, 0)) {
                point[0] = *at;
                point[1] = *at;
                point[2] = *at;
                point[3] = *at;
                turn.x += 0x400;
            }
        } else {
            point[0] = *at;
            point[1] = *at;
            point[2] = *at;
            point[3] = *at;
        }
        step.y += off * size;
        if (i == 4) {
            side *= -1;
            step.y *= 0.8f;
        }
        swing = sHasSeed ? (s16)(swing + side * ((s16)((RandomNext(&sSeed) & 0x3F) + 0x20) * 8 / 8))
                         : (s16)(swing + side * ((s16)((Random() & 0x3F) + 0x20) * 8 / 8));
        turn.x += swing;
        point += 4;
    }
    return 1;
}

static s32 BloodTrailsOnFloor(Vec4* at, Angles* angles, ControlWall* floor, f32 size, const Vec4* start) {
    ControlWall found[2];
    Vec4 sides[8];
    Vec4 turned[4];
    Vec4 moved;
    Vec4 flat[4];
    s32 other;
    s32 j;
    ControlWall floors[4];
    Vec4 inner[2];
    s32 i;
    Vec4 step;
    Angles turn;
    Angles roll;
    f32 heights[2];
    s32 kinds[2];
    Vec4* point;
    s16 swing;
    s32 k;
    s16 side;
    f32 off;
    Vec4 corners[4];
    s32 isGood;

    if (!FloorIsLarge(inner, floor)) {
        return 0;
    }
    if (sHasSeed) {
        side = RandomNext(&sSeed);
    } else {
        side = Random() & 1 ? 1 : -1;
    }
    step.x = 0.0f;
    step.y = 0.0f;
    step.z = 0.0f;
    step.z = 1.0f;                  /* w was meant (a guess), as in BloodTrailsOnWall */
    turn.x = 0;
    turn.y = 0;
    if (sHasSeed) {
        turn.z = RandomNext(&sSeed);
    } else {
        turn.z = Random() & 0xFFF;
    }
    swing = 0;
    roll.x = 0;
    roll.y = 0;
    point = sTrails->mCorners[0];
    flat[0].z = 0.0f;
    flat[1].z = 0.0f;
    flat[2].z = 0.0f;
    flat[3].z = 0.0f;
    flat[0].w = 1.0f;
    flat[1].w = 1.0f;
    flat[2].w = 1.0f;
    flat[3].w = 1.0f;
    FloorSides(corners, sides, floor);
    for (i = kSplashes; i > 0; i--) {
        isGood = 1;
        if (sHasSeed) {
            roll.z = RandomNext(&sSeed);
        } else {
            roll.z = Random() & 0xFFF;
        }
        off = sHasSeed ? 0.8f * (i * (size * (64.0f * RandomNext01(&sSeed) + 64.0f)) + 128.0f)
                       : 0.8f * (i * (size * (64.0f * Random01() + 64.0f)) + 128.0f);
        flat[0].x = -off;
        flat[0].y = off;
        flat[1].x = off;
        flat[1].y = off;
        flat[2].x = -off;
        flat[2].y = -off;
        flat[3].x = off;
        flat[3].y = -off;
        TransformMake(&lbl_7F493220, &turn);
        TransformPoints(&step, &moved, 1);
        TransformMake(&moved, &roll);
        TransformPoints(flat, turned, 4);
        TransformMake(at, angles);
        TransformPoints(turned, point, 4);
        for (k = 0; k < 4; k++) {
            moved = point[k];
            if (fn_7F10B744(gShownGrounds, start, &moved, 0x4F, 4, 4)) {
                isGood = 0;
                break;
            }
            moved.y += 10.0f;
            if (fn_7F106A30(gShownGrounds, &moved, 0x41, 0x840) & 1) {
                fn_7F106DDC(found, kinds);
                if (!(kinds[0] & 0x21000)) {
                    fn_7F106FC0(heights);
                    if (!(AbsF(heights[0] - moved.y) < 55.0f)) {
                        isGood = 0;
                        break;
                    }
                } else {
                    isGood = 0;
                    break;
                }
            } else {
                isGood = 0;
                break;
            }
            floors[k] = found[0];
        }
        if (isGood) {
            for (j = 0; j < 4; j++) {
                s32 next[4] = {1, 3, 0, 2};

                FloorSides(&corners[0], &sides[0], &floors[j]);
                other = next[j];
                FloorSides(&corners[2], &sides[4], &floors[other]);
                if (FloorsApart(&point[i], &point[other], corners, sides)) {    /* point[j] was meant (a guess) */
                    isGood = 0;
                    break;
                }
            }
        }
        if (!isGood) {
            point[0] = *at;
            point[1] = *at;
            point[2] = *at;
            point[3] = *at;
        }
        step.x += off * size;
        if (i == 4) {
            side *= -1;
            step.x *= 0.8f;
        }
        swing = sHasSeed ? (s16)(swing + side * ((s16)((RandomNext(&sSeed) & 0x3F) + 0x20) * 8 / 8))
                         : (s16)(swing + side * ((s16)((Random() & 0x3F) + 0x20) * 8 / 8));
        turn.z += swing;
        point += 4;
    }
    return 1;
}

static Vec4 sReach = {0.0f, 0.0f, 2000.0f, 0.0f};

void fn_7F1E8728(const Vec4* at, Angles* angles, s32 map) {
    ControlWall wall;
    Vec4 to;
    Vec4 hit;
    Vec4 way;
    Vec4 back;
    Angles look;
    Angles turn;
    BloodTrails* self;
    s32 i;
    s16 side;
    f32 length;
    f32 size;

    sHasSeed = 0;
    if (gState->mFlags & 8) {
        return;
    }
    if (sTrails == NULL) {
        if (fn_7F1E8E44(0, 0) == NULL) {
            return;
        }
    }
    self = sTrails;
    if (self->mCheck > 0) {
        return;
    }
    if (sWait > 0) {
        return;
    }
    sWait = 64;
    side = Random() & 1 ? 64 : -64;
    turn.x = angles->x - 0x100;
    turn.y = angles->y;
    turn.z = angles->z;
    for (i = 0; i < 3; i++) {
        TransformMake((Vec4*)at, &turn);
        TransformPoints(&sReach, &to, 1);
        turn.x += 0x100;
        turn.y = angles->x + (i - 1) * side;        /* angles->y was meant (a guess) */
        if (fn_7F10B744(gShownGrounds, at, &to, 0x4F, 0x40, 0x840)) {
            fn_7F10B784(&wall, NULL);
            fn_7F10B7C4(&hit);
            SoundPlayAt(0x1C6, &hit, 0);
            fn_7F10B7A4(&way);
            length = VecLength(&way);
            if (length < 1200.0f) {
                length = 1200.0f;
            }
            if (length > 3200.0f) {
                length = 3200.0f;
            }
            size = 1.0f - length / 3200.0f;
            if (wall.mIsFloor) {
                if (!(wall.mFlags & 0x21000) && !(way.y > 0.0f)) {
                    MoveOff(&hit, &way, &back);
                    FloorNormalAngles(&wall, &look);
                    if (BloodTrailsOnFloor(&hit, &look, &wall, size, at)) {
                        BloodTrailsStep(self);
                        return;
                    }
                }
            } else {
                if (!(wall.mFlags & 0x2000)) {
                    MoveOff(&hit, &way, &back);
                    WallAngles(&wall, &look, &back);
                    if (BloodTrailsOnWall(&hit, &look, &wall, size, at)) {
                        BloodTrailsStep(self);
                        return;
                    }
                }
            }
        }
    }
}

#define POINT(n)            \
    point[n].x = 0.0f;      \
    point[n].y = 0.0f;      \
    point[n].z = 0.0f;      \
    point2[n] = point[n]

#define VERTEX(n, tu, tv, flags)                    \
    vertex[n].u = vertex2[n].u = tu;                \
    vertex[n].v = vertex2[n].v = tv;                \
    vertex[n].q = vertex2[n].q = 0x1000;            \
    vertex[n].mFlags = vertex2[n].mFlags = flags;   \
    vertex[n].r = vertex2[n].r = 16;                \
    vertex[n].g = vertex2[n].g = 0;                 \
    vertex[n].b = vertex2[n].b = 0;                 \
    vertex[n].a = vertex2[n].a = 0

static s32 BloodTrailsMakePrim(BloodTrails* self, Prim* prim, Texture* texture) {
    Vec4* point;
    Vec4* point2;
    PrimVertex* vertex;
    PrimVertex* vertex2;
    s32 i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    prim->mPriority = -60000;
    point = prim->mPoints[0];
    point2 = prim->mPoints[1];
    for (i = 0; i < 8; i++) {
        for (k = 0; k < 8; k++) {
            POINT(0);
            POINT(1);
            POINT(2);
            POINT(3);
            point += 4;
            point2 += 4;
        }
    }
    vertex = prim->mVertices[0];
    vertex2 = prim->mVertices[1];
    for (i = 0; i < 8; i++) {
        for (k = 0; k < 8; k++) {
            VERTEX(0, 0, 0, 0x8FFF);
            VERTEX(1, 0x1000, 0, 0x8FFF);
            VERTEX(2, 0, 0x1000, 0);
            VERTEX(3, 0x1000, 0x1000, 0x20);
            vertex += 4;
            vertex2 += 4;
        }
    }
    return 1;
}

static s32 BloodTrailsInit(BloodTrails* self) {
    Texture* textures[kPictures];
    Prim* prim;
    Vec4* corner;
    s32 i, k;

    gIsCleaning = 0;
    self->mCheck = 0;
    textures[0] = TextureFind(0xA76C93);
    textures[1] = TextureFind(0xB76C93);
    textures[2] = TextureFind(0xC76C93);
    textures[3] = TextureFind(0xD76C93);
    textures[4] = TextureFind(0xE76C93);
    for (i = 0; i < kSplashes; i++) {
        prim = self->mPrims[i] = PrimNew(0x20F0003, 8, 32, 0);
        if (prim == NULL) {
            return -1;
        }
        BloodTrailsMakePrim(self, prim, textures[i % kPictures]);
        prim->mFlags |= 0x3000;
        corner = self->mCorners[0];
        for (k = 0; k < kSplashes; k++) {
            *corner++ = lbl_7F493220;
            *corner++ = lbl_7F493220;
            *corner++ = lbl_7F493220;
            *corner++ = lbl_7F493220;
        }
    }
    for (k = 0; k < kTrails; k++) {
        self->mAlpha[k] = 0.0f;
    }
    self->mNow = 0;
    self->mNext = self->mNow + 1;
    MarkAdd(BloodTrailsCheck, self);
    return 0;
}

void* fn_7F1E8E44(s32 name, s32 script) {
    BloodTrails* self = ActorNew(6, kActorNoLowMemory, sizeof(BloodTrails), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodTrailsUpdate, (ActorFunc)BloodTrailsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BloodTrailsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sTrails = self;
        self->mNow = 0;
    }
    return self;
}
