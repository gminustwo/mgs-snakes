#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Situation.h"
#include "Game/TrailRipples.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

enum {
    kTrail = 30,
    kPortions = 2,                  /* the prims are gone through in two halves of kPortion ripples */
    kPortion = 32,
    kRipples = kPortions * kPortion,
    kCorners = 4,
    kPieces = 4,
    kEvery = 6                      /* which places of the trail make ripples */
};

#define PI 3.1415937f

typedef struct TrailRipples {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    u32 mControlName;               /* 0x34 */
    s32 mIsHidden;                  /* 0x38  nobody reads it */
    s32 mMinWait, mMaxWait;         /* 0x3C */
    f32 mSize;                      /* 0x44 */
    f32 mMaxSize;                   /* 0x48 */
    f32 mAbove, mBelow;             /* 0x4C  how far from the water ripples are still made */
    u16 mWait;                      /* 0x54 */
    s32 mFrame;                     /* 0x58 */
    s32 mNext;                      /* 0x5C  the ripple that is made next, the oldest one */
    s32 mFadeMask;                  /* 0x60 */
    Control* mControl;              /* 0x64 */
    Vec4* mOffset;                  /* 0x68  or NULL: then the trail never begins */
    Vec4 mTrail[kTrail];            /* 0x6C  where it was, the newest first */
    Vec4 mSteps[kRipples * kCorners];       /* 0x24C  what the corners move in a frame */
    Prim* mPrim;                    /* 0x124C */
    Prim* mDarker;                  /* 0x1250  the same, a little farther out */
} TrailRipples;
CHECK_OFFSETOF(TrailRipples, mSteps, 0x24C);
CHECK_SIZEOF(TrailRipples, 0x1254);

static void TrailRipplesAdd(TrailRipples* self, Vec4* place, Vec4* way, f32 size, s32 buffer) {
    Vec4 turned;
    Vec4 along;
    Vec4 side;
    Vec4 front;
    Vec4 back;
    Vec4 at;
    Prim* prim;
    Prim* darker;
    Vec4* point;
    Vec4* darkPoint;
    Vec4* step;
    PrimVertex* vertex;
    PrimVertex* darkVertex;
    f32 turn;
    s32 first;
    u8 alpha;

    at = *place;
    if (at.y < lbl_80556DEC - self->mBelow || at.y > lbl_80556DEC + self->mAbove) {
        return;
    }
    if (at.y < lbl_80556DEC) {
        PSVEC4Scale(way, &turned, (lbl_80556DEC - at.y) / self->mBelow);
    } else {
        PSVEC4Scale(way, &turned, (at.y - lbl_80556DEC) / self->mAbove);
    }
    if (size > self->mMaxSize) {
        size = self->mMaxSize;
    }
    prim = self->mPrim;
    darker = self->mDarker;
    turn = RandomBothWays();
    along.x = turned.x - turn * turned.z;
    along.y = 0.0f;
    along.z = turn * turned.x + turned.z;
    along.w = 1.0f;
    VecNormalize(&along, &along);
    PSVEC4Scale(&along, &along, 0.75f * size);
    side.x = 0.5f * -along.z;
    side.y = 0.0f;
    side.z = 0.5f * along.x;
    front.x = along.x + side.x;
    front.y = 0.0f;
    front.z = along.z + side.z;
    back.x = along.x - side.x;
    back.y = 0.0f;
    back.z = along.z - side.z;
    PSVEC4Scale(&side, &side, 0.25f);
    point = prim->mPoints[buffer];
    darkPoint = darker->mPoints[buffer];
    vertex = prim->mVertices[buffer];
    darkVertex = darker->mVertices[buffer];
    first = self->mNext * kCorners;
    self->mNext++;
    self->mNext = self->mNext < kRipples ? self->mNext : 0;
    step = self->mSteps;
    step += first;
    point += first;
    darkPoint += first;
    vertex += first;
    darkVertex += first;
    PSVEC4Scale(&front, &step[0], 0.06f);
    PSVEC4Scale(&front, &step[1], 0.1f);
    PSVEC4Scale(&back, &step[2], 0.06f);
    PSVEC4Scale(&back, &step[3], 0.1f);
    alpha = 32.0f * (0.5f + 0.5f * size / self->mMaxSize);
    vertex[0].a = alpha;
    vertex[1].a = alpha;
    vertex[2].a = alpha;
    vertex[3].a = alpha;
    darkVertex[0].a = alpha;
    darkVertex[1].a = alpha;
    darkVertex[2].a = alpha;
    darkVertex[3].a = alpha;
    along.x = at.x;
    along.y = lbl_80556DEC;
    along.z = at.z;
    PSVEC4Add(&along, &side, &point[0]);
    PSVEC4Add(&point[0], &front, &point[0]);
    darkPoint[0] = point[0];
    PSVEC4Add(&along, &side, &point[1]);
    PSVEC4Add(&point[1], &front, &point[1]);
    darkPoint[1] = point[1];
    PSVEC4Subtract(&along, &side, &point[2]);
    PSVEC4Add(&point[2], &back, &point[2]);
    darkPoint[2] = point[2];
    PSVEC4Subtract(&along, &side, &point[3]);
    PSVEC4Add(&point[3], &back, &point[3]);
    darkPoint[3] = point[3];
}

#define SPREAD(n)                               \
    point[n].x += step[n].x;                    \
    point[n].y = lbl_80556DEC;                  \
    point[n].z += step[n].z;                    \
    PSVEC4Add(&point[n], &way, &darkPoint[n])

static void TrailRipplesUpdate(void* data) {
    Vec4 way;
    s32 frame;
    Vec4* from;
    s32 buffer;
    Control* control;
    TrailRipples* self = data;
    s32 n;
    Prim* prim;
    Vec4* darkPoint;
    Vec4* to;
    Prim* darker;
    Vec4* point;
    Vec4* step;
    Vec4* points;
    Vec4* darkPoints;
    Vec4* oldPoints;
    PrimVertex* vertex;
    PrimVertex* vertices;
    PrimVertex* darkVertices;
    PrimVertex* oldVertices;
    s32 i;
    s32 k;
    f32 size;
    f32 speed;
    f32 angle;
    f32 length;

    control = self->mControl = ControlFind(self->mControlName);
    if (control == NULL) {
        ActorEnd(self);
        return;
    }
    if (control->mBody != NULL) {
        if ((control->mBody->mObject->mFlags & 0x1000) && (control->mBody->mObject->mFlags & 0x2000)) {
            BodyShadow* shadow = control->mBody->mShadow;

            if (shadow != NULL) {
                if ((shadow->mFlags & 0x100) && (shadow->mFlags & 0x200)) {
                    self->mIsHidden = 1;
                    self->mPrim->mFlags |= 0x3000;
                    self->mDarker->mFlags |= 0x3000;
                } else {
                    self->mIsHidden = 0;
                    self->mPrim->mFlags &= ~0x3000;
                    self->mDarker->mFlags &= ~0x3000;
                }
            } else {
                self->mIsHidden = 1;
                self->mPrim->mFlags |= 0x3000;
                self->mDarker->mFlags |= 0x3000;
            }
        } else {
            self->mIsHidden = 0;
            self->mPrim->mFlags &= ~0x3000;
            self->mDarker->mFlags &= ~0x3000;
        }
    }
    prim = self->mPrim;
    darker = self->mDarker;
    PrimUseTexture(prim, gTextureSet);
    PrimUseTexture(darker, gTextureSet);
    prim->mFlags &= ~0x3000;        /* so they are never hidden */
    darker->mFlags &= ~0x3000;
    prim->mBuffer ^= 1;
    darker->mBuffer ^= 1;
    buffer = prim->mBuffer;
    points = prim->mPoints[buffer];
    darkPoints = darker->mPoints[buffer];
    oldPoints = prim->mPoints[1 - buffer];
    vertices = prim->mVertices[buffer];
    darkVertices = darker->mVertices[buffer];
    oldVertices = prim->mVertices[1 - buffer];
    step = self->mSteps;
    frame = self->mFrame;
    for (i = 0; i < kPortions; i++) {
        memcpy(points, oldPoints, kPortion * kCorners * sizeof(Vec4));
        memcpy(vertices, oldVertices, kPortion * kCorners * sizeof(PrimVertex));
        point = points;
        darkPoint = darkPoints;
        vertex = vertices;
        for (k = 0; k < kPortion; k++) {
            if (vertex->a != 0) {
                if (!(frame & self->mFadeMask)) {
                    vertex[0].a--;
                    vertex[1].a--;
                    vertex[2].a--;
                    vertex[3].a--;
                    vertex += kCorners;
                } else {
                    vertex += kCorners;
                }
                PSVEC4Scale(step, &way, 2.0f);
                SPREAD(0);
                SPREAD(1);
                SPREAD(2);
                SPREAD(3);
                darkPoint += kCorners;
                point += kCorners;
                step += kCorners;
            } else {
                vertex += kCorners;
                step += kCorners;
                point[1] = point[0];
                point[2] = point[0];
                point[3] = point[0];
                darkPoint[0] = point[0];
                darkPoint[1] = point[0];
                darkPoint[2] = point[0];
                darkPoint[3] = point[0];
                point += kCorners;
                darkPoint += kCorners;
            }
            frame++;
        }
        memcpy(darkVertices, vertices, kPortion * kCorners * sizeof(PrimVertex));
        points += kPortion * kCorners;
        darkPoints += kPortion * kCorners;
        oldPoints += kPortion * kCorners;
        vertices += kPortion * kCorners;
        darkVertices += kPortion * kCorners;
        oldVertices += kPortion * kCorners;
    }
    if (self->mOffset != NULL) {
        PSVEC4Add(&control->mPosition, self->mOffset, &self->mTrail[0]);
    }
    self->mFrame++;
    from = &self->mTrail[kTrail - 2];
    to = &self->mTrail[kTrail - 1];
    for (n = 0; n < kTrail - 1; n++) {
        PSVEC4Subtract(from, to, &way);
        *to = *from;
        if (self->mWait == 0 && n % kEvery == 0) {
            speed = 6.0f * VecLength(&way);
            size = (0.3f + 0.7f * (n / 30.0f)) * speed;
            if (size < 10.0f) {
                angle = 2.0f * PI * Random01();
                way.x = sinf(angle);
                way.y = 0.0f;
                way.z = cosf(angle);
                TrailRipplesAdd(self, from, &way, 0.75f * self->mSize + 0.25f * (self->mSize * Random01()), buffer);
            } else {
                if (Random() >> 8 & 1) {
                    angle = 2.0f * PI * Random01();
                    length = 0.5f * (way.x > way.z ? way.x : way.z);
                    way.x = length * sinf(angle);
                    way.y = 0.0f;
                    way.z = length * cosf(angle);
                }
                TrailRipplesAdd(self, from, &way, self->mSize + size, buffer);
            }
        }
        from--;
        to--;
    }
    if (self->mWait == 0) {
        self->mWait = self->mMinWait + rand() % (self->mMaxWait - self->mMinWait + 1);
    } else {
        self->mWait--;
    }
}

static void TrailRipplesEnd(TrailRipples* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
    self->mDarker = fn_7F1C6BB4(self->mDarker);
}

#define CORNER(n, tu, tv, flags)    \
    vertex[n].u = tu;               \
    vertex[n].v = tv;               \
    vertex[n].q = 0x1000;           \
    vertex[n].mFlags = flags;       \
    vertex[n].r = 0x60;             \
    vertex[n].g = 0x60;             \
    vertex[n].b = 0x60;             \
    vertex[n].a = 0

static void TrailRipplesMakePrim(TrailRipples* self, Prim* prim, Texture* texture, s32 isDarker) {
    s32 i, k;
    Vec4* points;
    Vec4* points2;
    PrimVertex* vertices;
    PrimVertex* vertices2;
    Vec4* point;
    PrimVertex* vertex;

    PrimSetTexture(prim, texture);
    if (isDarker) {
        prim->mPriority = -3000;
        prim->mAlpha = 0x42;
    } else {
        prim->mPriority = 3000;
        prim->mAlpha = 0x48;
    }
    prim->mBuffer = 0;
    points = prim->mPoints[0];
    points2 = prim->mPoints[1];
    vertices = prim->mVertices[0];
    vertices2 = prim->mVertices[1];
    for (i = 0; i < kPortions; i++) {
        point = points;
        vertex = vertices;
        for (k = 0; k < kPortion; k++) {
            point[0] = lbl_7F493220;
            point[1] = lbl_7F493220;
            point[2] = lbl_7F493220;
            point[3] = lbl_7F493220;
            point += kCorners;
            CORNER(0, 0, 0, 0x8FFF);
            CORNER(1, 0x1000, 0, 0x8FFF);
            CORNER(2, 0, 0x1000, 0xFFF);
            CORNER(3, 0x1000, 0x1000, 0xFFF);
            vertex += kCorners;
        }
        memcpy(points2, points, kPortion * kCorners * sizeof(Vec4));
        memcpy(vertices2, vertices, kPortion * kCorners * sizeof(PrimVertex));
        points += kPortion * kCorners;
        points2 += kPortion * kCorners;
        vertices += kPortion * kCorners;
        vertices2 += kPortion * kCorners;
    }
}

static s32 TrailRipplesInit(TrailRipples* self) {
    Texture* texture = TextureFind(0xC4C645);
    Prim* prim;

    prim = self->mPrim = PrimNew(kPrimBlended | kPrimTextured | 0x10000 | kPrimStrip, kPieces, kRipples * kCorners / kPieces, 0);
    if (prim == NULL) {
        return -1;
    }
    TrailRipplesMakePrim(self, prim, texture, 0);
    prim = self->mDarker = PrimNew(kPrimBlended | kPrimTextured | 0x10000 | kPrimStrip, kPieces, kRipples * kCorners / kPieces, 0);
    if (prim == NULL) {
        return -1;
    }
    TrailRipplesMakePrim(self, prim, texture, 1);
    self->mFrame = 0;
    self->mNext = 0;
    self->mWait = self->mMinWait + rand() % (self->mMaxWait - self->mMinWait + 1);
    return 0;
}

void* NewTrailRipples(s32 name, u32 control, s32 minWait, s32 maxWait, f32 size, f32 maxSize, f32 above, f32 below, Vec4* offset,
                      s32 fadeMask) {
    TrailRipples* self = ActorNew(9, kActorNoLowMemory, sizeof(TrailRipples), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TrailRipplesUpdate, (ActorFunc)TrailRipplesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->mControlName = control;
        self->mMinWait = minWait;
        self->mMaxWait = maxWait;
        self->mSize = size;
        self->mMaxSize = maxSize;
        self->mAbove = above;
        self->mBelow = below;
        self->mOffset = offset;
        self->mFadeMask = fadeMask;
        if (TrailRipplesInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
