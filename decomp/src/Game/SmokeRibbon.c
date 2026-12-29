#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The smoke behind a shell or a missile ("smoke_lp1"): two ribbons across each other along the last 128 places it was at. Each place drifts
   on backwards, slower and slower. At the end the smoke curls away and fades. */

enum { kPlaces = 128, kStrips = 4, kStripPlaces = kPlaces / kStrips };

typedef struct RibbonPlace {
    Matrix mMatrix;                 /* 0x00 */
    f32 mSpeed;                     /* 0x40  backwards */
    u8 x44_[4];
} RibbonPlace;
CHECK_SIZEOF(RibbonPlace, 0x48);

typedef struct SmokeRibbon {
    Actor mActor;                   /* 0x0000 */
    Prim* mPrims[2];                /* 0x0030  lying and standing */
    Matrix* mAt;                    /* 0x0038 */
    Matrix mLastAt;                 /* 0x003C  mAt points here once it ends */
    RibbonPlace mPlaces[kPlaces];   /* 0x007C */
    Angles mTurn;                   /* 0x247C */
    f32 mBack;                      /* 0x2484  how far behind mAt it begins */
    f32 mSpeed;                     /* 0x2488 */
    f32 mCurl;                      /* 0x248C  how fast it turns at the end */
    s32 mUncurls;                   /* 0x2490 */
    u8 x2494_[4];
    f32 mWidth;                     /* 0x2498 */
    f32 mAlpha;                     /* 0x249C  1 to 0 */
    s32 mEnds;                      /* 0x24A0 */
    s32 mCurlSide;                  /* 0x24A4  -2048 to 2047 */
    s32 mIsFull;                    /* 0x24A8  the ring has been filled once */
    s32 mNext;                      /* 0x24AC */
    s32 mName;                      /* 0x24B0  for messages, 0: none; always 0 here */
    s8* mState;                     /* 0x24B4  3: the end, 4: gone at once */
    Message* mMessages;             /* 0x24B8 */
    Vec4 mStart;                    /* 0x24BC */
} SmokeRibbon;
CHECK_SIZEOF(SmokeRibbon, 0x24CC);

static s32 SmokeRibbonIsStopped(SmokeRibbon* self) {
    Message* message;
    s32 count, i;

    count = MessagesFor(self->mName, &self->mMessages);
    message = self->mMessages;
    for (i = 0; i < count; i++, message++) {
        switch (message->mWords[0]) {
        case 0:
            return 1;
        }
    }
    return 0;
}

/* The two corners at a place, in both ribbons. */
#define CORNERS(flags)           \
    vertices1[0].mFlags = flags; \
    vertices1[0].a = alpha;      \
    vertices1[1].mFlags = flags; \
    vertices1[1].a = alpha;      \
    vertices1 += 2;              \
    vertices2[0].mFlags = flags; \
    vertices2[0].a = alpha;      \
    vertices2[1].mFlags = flags; \
    vertices2[1].a = alpha;      \
    vertices2 += 2

static void SmokeRibbonUpdate(SmokeRibbon* self) {
    Vec4 way, side, up;
    RibbonPlace* place;
    s32 i, k, buffer2, n, buffer1;
    Vec4* points1;
    Vec4* points2;
    PrimVertex* vertices1;
    PrimVertex* vertices2;
    RibbonPlace* places;
    s32 alpha;

    self->mPrims[0]->mBuffer ^= 1;
    self->mPrims[1]->mBuffer ^= 1;
    buffer1 = self->mPrims[0]->mBuffer;
    buffer2 = self->mPrims[1]->mBuffer;
    if (!self->mEnds) {
        if (self->mName == 0) {
            if (*self->mState == 3 && !self->mEnds) {
                self->mEnds = 1;
                self->mLastAt = *self->mAt;
                self->mAt = &self->mLastAt;
            } else if (*self->mState == 4) {
                self->mAlpha = 0.0f;
            }
        } else if (SmokeRibbonIsStopped(self) && !self->mEnds) {
            self->mEnds = 1;
            self->mLastAt = *self->mAt;
            self->mAt = &self->mLastAt;
        }
    }
    if (self->mEnds) {
        self->mAlpha -= 0.015f;
        if (self->mAlpha < 0.0f) {
            self->mAlpha = 0.0f;
        }
    }
    places = self->mPlaces;
    if (self->mNext == 0) {
        places[self->mNext].mMatrix = places[kPlaces - 1].mMatrix;
        places[self->mNext].mSpeed = places[kPlaces - 1].mSpeed;
        self->mNext++;
    } else if (self->mNext % kStripPlaces == 0) {
        s32 last = self->mNext - 1;

        places[self->mNext].mMatrix = places[last].mMatrix;
        places[self->mNext].mSpeed = places[kPlaces - 1].mSpeed;
        self->mNext++;
    }
    if (self->mEnds) {
        self->mTurn.x += (s32)(136.0f * self->mCurl);
        self->mTurn.y = self->mTurn.y + self->mCurlSide / 30 * self->mCurl;
        places[self->mNext].mSpeed = self->mSpeed;
        if (self->mTurn.x > 0x400) {
            self->mUncurls = 1;
        }
        if (!self->mUncurls) {
            if (self->mCurl < 1.0f) {
                self->mCurl += 0.2f;
            } else {
                self->mCurl = 1.0f;
            }
        } else {
            self->mCurl *= 0.95f;
        }
        self->mSpeed *= 0.9f;
        self->mWidth *= 1.02f;
    } else {
        self->mTurn.z += 0xCC;
        if (self->mTurn.z > 0x1000) {
            self->mTurn.z -= 0x1000;
        }
        places[self->mNext].mSpeed = self->mSpeed;
    }
    TransformSet(self->mAt);
    TransformTurn(&self->mTurn);
    TransformGet2(&places[self->mNext].mMatrix);
    PSVEC4Scale(&places[self->mNext].mMatrix.mRow[2], &way, self->mBack);
    PSVEC4Subtract(&places[self->mNext].mMatrix.mRow[3], &way, &places[self->mNext].mMatrix.mRow[3]);
    points1 = self->mPrims[0]->mPoints[buffer1];
    points2 = self->mPrims[1]->mPoints[buffer2];
    vertices1 = self->mPrims[0]->mVertices[buffer1];
    vertices2 = self->mPrims[1]->mVertices[buffer2];
    place = self->mPlaces;
    if (self->mAlpha > 0.0f) {
        for (i = 0; i < kStrips; i++) {
            for (k = 0; k < kStripPlaces; k++) {
                n = k + i * kStripPlaces;
                if (i != 0 && k == 0) {
                    /* a strip begins where the one before ended */
                    points1[0] = points1[-2];
                    points1[1] = points1[-1];
                    points1 += 2;
                    points2[0] = points2[-2];
                    points2[1] = points2[-1];
                    points2 += 2;
                } else {
                    way.x = self->mWidth;
                    way.y = 0.0f;
                    way.z = 0.0f;
                    way.w = 1.0f;
                    TransformSet(&place->mMatrix);
                    TransformDirections(&way, &side, 1);
                    PSVEC4Add(&place->mMatrix.mRow[3], &side, &points1[0]);
                    PSVEC4Subtract(&place->mMatrix.mRow[3], &side, &points1[1]);
                    points1 += 2;
                    way.x = 0.0f;
                    way.y = self->mWidth;
                    way.z = 0.0f;
                    way.w = 1.0f;
                    TransformSet(&place->mMatrix);
                    TransformDirections(&way, &up, 1);
                    PSVEC4Add(&place->mMatrix.mRow[3], &up, &points2[0]);
                    PSVEC4Subtract(&place->mMatrix.mRow[3], &up, &points2[1]);
                    points2 += 2;
                }
                PSVEC4Scale(&place->mMatrix.mRow[2], &way, place->mSpeed);
                PSVEC4Subtract(&place->mMatrix.mRow[3], &way, &place->mMatrix.mRow[3]);
                place->mSpeed *= 0.02f * RandomBothWays() + 0.9f;
                place++;
                if (!self->mIsFull) {
                    if (self->mNext != 0 && n <= self->mNext) {
                        alpha = self->mAlpha * (32.0f * n / self->mNext);
                    } else {
                        alpha = 0;
                    }
                } else {
                    s32 age = self->mNext - n;

                    if (age < 0) {
                        age += kPlaces;
                    }
                    alpha = 32.0f * ((kPlaces - age) / 128.0f) * self->mAlpha;
                }
                alpha = alpha * 2 > 0xFF ? 0xFF : alpha * 2;
                /* the ribbon is cut between the newest place and the oldest */
                if (self->mNext == kPlaces - 2) {
                    if (n == kPlaces - 1 || n == 0 || n == 1) {
                        CORNERS(0x8FFF);
                    } else {
                        CORNERS(0xFFF);
                    }
                } else if (self->mNext == kPlaces - 1) {
                    if (n == 0 || n == 1) {
                        CORNERS(0x8FFF);
                    } else {
                        CORNERS(0xFFF);
                    }
                } else if (self->mNext % kStripPlaces == kStripPlaces - 1) {
                    if (n == self->mNext + 1 || n == self->mNext + 2) {
                        CORNERS(0x8FFF);
                    } else {
                        CORNERS(0xFFF);
                    }
                } else {
                    if (n == self->mNext + 1) {
                        CORNERS(0x8FFF);
                    } else {
                        CORNERS(0xFFF);
                    }
                }
            }
        }
    }
    if (++self->mNext >= kPlaces) {
        self->mIsFull = 1;
        self->mNext = 0;
    }
    if (self->mAlpha <= 0.0f) {
        ActorEnd(self);
    }
}

static void SmokeRibbonEnd(SmokeRibbon* self) {
    if (self->mPrims[0] != NULL) {
        self->mPrims[0] = fn_7F1C6BB4(self->mPrims[0]);
    }
    if (self->mPrims[1] != NULL) {
        self->mPrims[1] = fn_7F1C6BB4(self->mPrims[1]);
    }
}

static s32 SmokeRibbonMakePrims(SmokeRibbon* self) {
    Texture* texture;
    s32 i, k;
    Vec4* point;
    PrimVertex* vertex;
    RibbonPlace* place;
    Prim* second;
    Prim* first;

    texture = TextureFind(NameHash("smoke_lp1_alp"));
    first = self->mPrims[0] = PrimNew(0x4B0002, kStrips, kStripPlaces * 2, 0);
    if (first == NULL) {
        return 0;
    }
    first->mPriority = 0;
    PrimSetTexture(first, texture);
    first->mAlpha = 0x48;
    second = self->mPrims[1] = PrimNew(0x4B0002, kStrips, kStripPlaces * 2, 0);
    if (second == NULL) {
        return 0;
    }
    second->mPriority = 0;
    PrimSetTexture(second, texture);
    second->mAlpha = 0x48;
    point = first->mPoints[0];
    vertex = first->mVertices[0];
    place = self->mPlaces;
    for (i = 0; i < kStrips; i++) {
        for (k = 0; k < kStripPlaces * 2; k++) {
            *point = self->mAt->mRow[3];
            point++;
            if (k % 2) {
                vertex->u = 0;
            } else {
                vertex->u = 0x1000;
            }
            vertex->v = (s32)(4096.0f * (1.0f / 128.0f * (k / 2 + i * kStripPlaces)));
            vertex->q = 0x1000;
            vertex->mFlags = 0xFFF;
            vertex->g = vertex->r = vertex->b = 0x80;
            vertex->a = 0;
            vertex++;
            if (k % 2) {
                place->mMatrix = *self->mAt;
                place++;
            }
        }
    }
    memcpy(first->mPoints[1], first->mPoints[0], kPlaces * 2 * sizeof(Vec4));
    memcpy(second->mPoints[0], first->mPoints[0], kPlaces * 2 * sizeof(Vec4));
    memcpy(second->mPoints[1], first->mPoints[0], kPlaces * 2 * sizeof(Vec4));
    memcpy(first->mVertices[1], first->mVertices[0], kPlaces * 2 * sizeof(PrimVertex));
    memcpy(second->mVertices[0], first->mVertices[0], kPlaces * 2 * sizeof(PrimVertex));
    memcpy(second->mVertices[1], first->mVertices[0], kPlaces * 2 * sizeof(PrimVertex));
    first->mFlags |= 0xE000;
    second->mFlags |= 0xE000;
    return 1;
}

static s32 SmokeRibbonInit(SmokeRibbon* self, Matrix* at, s32 back, s32 width, s32 speed) {
    self->mAt = at;
    self->mStart = self->mAt->mRow[3];
    self->mAlpha = 1.0f;
    self->mEnds = 0;
    self->mIsFull = 0;
    self->mTurn.x = 0;
    self->mTurn.y = 0;
    self->mTurn.z = 0;
    self->mCurl = -0.4f;
    self->mCurlSide = (Random() & 0xFFF) - 0x800;
    self->mBack = back;
    self->mSpeed = speed;
    self->mWidth = width;
    self->mUncurls = 0;
    return SmokeRibbonMakePrims(self) ? 0 : -1;
}

void* fn_7F183A90(void* at, u8* state, s32 back, s32 width, s32 speed) {
    SmokeRibbon* self = ActorNew(9, kActorNoLowMemory, sizeof(SmokeRibbon), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeRibbonUpdate, (ActorFunc)SmokeRibbonEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = 0;
        self->mState = (s8*)state;
        if (SmokeRibbonInit(self, at, back, width, speed) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
