#include "Game/CaterpillarTrack.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

enum { kPairs = 16, kPiecePoints = 2 * kPairs };

/* All pairs move on by one. The first pair of each strip is the last one of the strip before it. */
static void CaterpillarTrackAdd(CaterpillarTrack* self, Vec4* at) {
    Vec4 up = {0.0f, 1.0f, 0.0f, 0.0f};
    Vec4 side;
    Vec4 way;
    s32 buffer;
    Vec4* points;
    PrimVertex* vertices;
    s32 i, n, full, alpha;

    PSVEC4Subtract(&self->mLast, at, &way);
    fn_7F1156FC(&side, &way, &up);
    VecNormalize(&side, &side);
    PSVEC4Scale(&side, &side, 250.0f);
    buffer = self->mPrim->mBuffer;
    points = self->mPrim->mPoints[buffer];
    vertices = self->mPrim->mVertices[buffer];
    if (self->mUsed < self->mMost) {
        self->mUsed++;
        if (self->mUsed % kPairs == 0 && self->mUsed < self->mMost) {
            self->mUsed++;
        }
    }
    full = self->mFull * self->mMost;
    for (i = self->mUsed; i > 1; i--) {
        n = i * 2 - 1;
        *(Vec4*)&points[n] = *(Vec4*)&points[n - 2];
        vertices[n].a = vertices[n - 2].a;
        *(Vec4*)&points[n - 1] = *(Vec4*)&points[n - 3];
        vertices[n - 1].a = vertices[n - 3].a;
        if (i == 2) {
            vertices[n].a = self->mAlpha;
            vertices[n - 1].a = self->mAlpha;
        }
        if (i == self->mUsed) {
            vertices[n].a = 0;
            vertices[n - 1].a = 0;
        }
        if (full < self->mMost && i > full) {
            alpha = self->mAlpha * (self->mMost - i) / (self->mMost - full);
            vertices[n].a = alpha;
            vertices[n - 1].a = alpha;
        }
        if (i % kPairs == 0 && i + 1 <= self->mMost) {
            *(Vec4*)&points[n + 2] = *(Vec4*)&points[n];
            vertices[n + 2].a = vertices[n].a;
            *(Vec4*)&points[n + 1] = *(Vec4*)&points[n - 1];
            vertices[n + 1].a = vertices[n - 1].a;
        }
    }
    PSVEC4Add(at, &side, &points[0]);
    points[0].w = 1.0f;
    PSVEC4Subtract(at, &side, &points[1]);
    points[1].w = 1.0f;
    self->mLast = *at;
    self->mIsChanged = 1;
}

void CaterpillarTrackUpdate(CaterpillarTrack* self) {
    s32 buffer;
    Vec4 place;
    Vec4 way;
    Vec4 step;
    Vec4 next;
    f32 length;

    if (!self->mIsOn) {
        return;
    }
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    if (self->mIsChanged) {
        memcpy(self->mPrim->mPoints[buffer], self->mPrim->mPoints[1 - buffer], self->mPieces * (kPiecePoints * sizeof(Vec4)));
        memcpy(self->mPrim->mVertices[buffer], self->mPrim->mVertices[1 - buffer], self->mPieces * (kPiecePoints * sizeof(PrimVertex)));
        self->mIsChanged = 0;
    }
    if (self->mSmoke != NULL) {
        DriftSmokeTurnOn(self->mSmoke, 0);
    }
    place.x = self->mMatrix.mRow[3].x;
    place.y = self->mMatrix.mRow[3].y;
    place.z = self->mMatrix.mRow[3].z;
    PSVEC4Subtract(&place, &self->mLast, &way);
    length = PSVECDotProduct(&way, &way);
    if (length > 200.0f * 200.0f) {
        length = sqrtf(length);
        VecNormalize(&way, &step);
        PSVEC4Scale(&step, &step, 200.0f);
        do {
            PSVEC4Add(&self->mLast, &step, &next);
            next.w = 1.0f;
            CaterpillarTrackAdd(self, &next);
            length -= 200.0f;
        } while (length > 200.0f);
        if (self->mSmoke != NULL && self->mSmokes) {
            DriftSmokeTurnOn(self->mSmoke, 1);
        }
    }
}

void CaterpillarTrackEnd(CaterpillarTrack* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 CaterpillarTrackSetUp(CaterpillarTrack* self, Prim* prim, Texture* texture, u32 color) {
    Vec4 place = {0.0f, 0.0f, 0.0f, 1.0f};
    s32 r = color & 0xFF;
    s32 g = color >> 8 & 0xFF;
    s32 b = color >> 16 & 0xFF;
    Vec4* point;
    PrimVertex* vertex;
    s32 i, k, n;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x42;
    place = self->mLast;
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    n = 0;
    for (i = 0; i < self->mPieces; i++) {
        for (k = 0; k < kPiecePoints; k++) {
            *point = *(Vec4*)&place;
            vertex->r = r;
            vertex->g = g;
            vertex->b = b;
            vertex->a = 0;
            vertex->q = 0x1000;
            if (k < 2) {
                vertex->mFlags = 0x8FFF;
            } else {
                vertex->mFlags = 0xFFF;
            }
            vertex->u = (s32)(4096.0f * (n / 2));
            vertex->v = (s32)(4096.0f * (n % 2));
            n++;
            point++;
            vertex++;
        }
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], self->mPieces * (kPiecePoints * sizeof(Vec4)));
    memcpy(prim->mVertices[1], prim->mVertices[0], self->mPieces * (kPiecePoints * sizeof(PrimVertex)));
    return 1;
}

static void CaterpillarTrackBegin(CaterpillarTrack* self) {
    Vec4 place;
    Vec4* point;
    s32 i;

    place.x = self->mMatrix.mRow[3].x;
    place.y = self->mMatrix.mRow[3].y;
    place.z = self->mMatrix.mRow[3].z;
    self->mLast = place;
    point = self->mPrim->mPoints[0];
    for (i = 0; i < self->mPieces * kPiecePoints; i++) {
        *point++ = place;
    }
    memcpy(self->mPrim->mPoints[1], self->mPrim->mPoints[0], self->mPieces * (kPiecePoints * sizeof(Vec4)));
    self->mUsed = 1;
}

static void CaterpillarTrackClear(CaterpillarTrack* self) {
    s32 i;
    PrimVertex* vertex = self->mPrim->mVertices[0];

    for (i = 0; i < self->mPieces * kPiecePoints; i++) {
        vertex->a = 0;
        vertex++;
    }
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], self->mPieces * (kPiecePoints * sizeof(PrimVertex)));
}

static s32 CaterpillarTrackInit(CaterpillarTrack* self, u32 color) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(kPrimStrip | 0x10000 | kPrimTextured | kPrimFog | kPrimBlended, self->mPieces, kPiecePoints, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("caterpillar_orbit00"));
    CaterpillarTrackSetUp(self, prim, texture, color);
    return 0;
}

s32 CaterpillarTrackMessage(void* p, s32 message, s32 value) {
    CaterpillarTrack* self = p;

    switch (message) {
    case 0:
        CaterpillarTrackBegin(self);
        self->mIsOn = 1;
        break;
    case 1:
        self->mIsOn = 0;
        break;
    case 2:
        self->mIsOn = 0;
        CaterpillarTrackClear(self);
        break;
    case 3:
        if (self->mSmoke == NULL) {
            s32* words = (s32*)value;

            self->mSmoke = NewDriftSmoke(words[1], words[2],
                                         (words[6] & 0xFF) << 24 | (words[5] & 0xFF) << 16 | (words[4] & 0xFF) << 8 | (words[3] & 0xFF));
            if (self->mSmoke != NULL) {
                ActorLink(self, self->mSmoke);
            }
        }
        self->mSmokes = 1;
        break;
    case 4:
        self->mSmokes = 0;
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        self->mMatrix.mRow[3].y += self->mHeight;
        if (self->mSmoke != NULL) {
            DriftSmokePlace(self->mSmoke, &self->mMatrix);
        }
        break;
    default:
        return ActorDefaultMessage(p, message, value);
    }
    return 0;
}

CaterpillarTrack* NewCaterpillarTrack(Matrix* at, s32 pieces, u32 color, f32 height, f32 fading) {
    CaterpillarTrack* self;

    if (pieces < 1) {
        pieces = 1;
    } else if (pieces > 64) {
        pieces = 64;
    }
    if (fading < 0.0f) {
        fading = 0.0f;
    } else if (fading > 1.0f) {
        fading = 1.0f;
    }
    fading = 1.0 - fading;
    self = ActorNew(9, kActorNoLowMemory, sizeof(CaterpillarTrack), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CaterpillarTrackUpdate, (ActorFunc)CaterpillarTrackEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMatrix = *at;
        self->mLast.x = at->mRow[3].x;
        self->mLast.y = at->mRow[3].y;
        self->mLast.z = at->mRow[3].z;
        self->mPieces = pieces;
        self->mMost = pieces * kPairs;
        self->mUsed = 1;
        self->mAlpha = color >> 24;
        self->mIsChanged = 0;
        self->mHeight = height;
        self->mFull = fading;
        self->mIsOn = 0;
        if (CaterpillarTrackInit(self, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, CaterpillarTrackMessage);
    }
    return self;
}
