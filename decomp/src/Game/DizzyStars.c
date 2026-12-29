#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/DizzyStars.h"
#include "Game/JeepChase.h"
#include "Game/JeepSnake.h"
#include "Runtime/String.h"

enum { kStars = 3 };

struct DizzyStars;
typedef s32 (*DizzyStarsAct)(struct DizzyStars* self);      /* -1: they are gone */

typedef struct DizzyStars {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Matrix* mAt;                    /* 0x34  the head */
    Matrix mMatrix;                 /* 0x38  these two: for those that a script makes */
    s32 mMap;                       /* 0x78 */
    Vec4 mPoints[kStars];           /* 0x7C  around the middle */
    Vec4 mSpeeds[kStars];           /* 0xAC  of those that fly off */
    Vec4 mOffset;                   /* 0xDC  from the head to the middle */
    s32 mLife;                      /* 0xEC  only the messages make it less */
    s32* mMaps;                     /* 0xF0 */
    DizzyStarsAct mAct;             /* 0xF4 */
} DizzyStars;
CHECK_SIZEOF(DizzyStars, 0xF8);

enum { kLifeThree = 440, kLifeTwo = 140, kLifeOne = 40 };   /* with that much left the third, second, first one flies off */

static s32 DizzyStarsMessage(void* actor, s32 message, s32 value) {
    DizzyStars* self = actor;

    switch (message) {
    case 0:
        if (value == 0) {
            if (self->mLife > kLifeOne) {
                self->mLife = kLifeOne;
            }
        } else if (value == 1) {
            if (self->mLife > kLifeTwo) {
                self->mLife = kLifeTwo;
            }
        } else if (value == 2) {
            if (self->mLife > kLifeThree) {
                self->mLife = kLifeThree;
            }
        }
        break;
    default:
        return ActorDefaultMessage(actor, message, value);
    }
    return 0;
}

/* Where the middle is; the current matrix turns and goes there. */
static void DizzyStarsPlace(Vec4* to, Matrix* at, Vec4* offset) {
    Vec4 place;
    Vec4 way;
    Angles angles;

    if (JeepSnakeIsThere()) {
        at->mRow[3].x *= 2.0f;
        at->mRow[3].y *= 2.0f;
        at->mRow[3].z *= 2.0f;
    }
    way = *offset;
    TransformSet(at);
    TransformDirections(&way, &way, 1);
    place.x = way.x;
    place.y = 250.0f;
    place.z = way.z;
    PSVEC4Add(&place, &at->mRow[3], &place);
    angles.x = 0;
    angles.y = gFrames << 7;
    angles.z = 0;
    TransformMake(&place, &angles);
    *to = place;
}

static void DizzyStarsSpeed(Vec4* to, Vec4* from, Vec4* middle) {
    PSVEC4Subtract(from, middle, to);
    to->w = 0.0f;
    VecNormalize(to, to);
    to->x = 8.0f * to->x;
    to->y = 46.0f;
    to->z = 8.0f * to->z;
}

/* All three fly. */
static s32 DizzyStarsNone(DizzyStars* self) {
    Prim* prim = self->mPrim;
    Vec4* to = (Vec4*)gScratchpad;
    Vec4* points;
    PrimSprite* sprites;
    Vec4* speeds = self->mSpeeds;
    s32 i;
    Vec4 middle;
    u16 alphas[kStars];

    DizzyStarsPlace(&middle, self->mAt, &self->mOffset);
    sprites = prim->mVertices[prim->mBuffer];
    points = prim->mPoints[prim->mBuffer];
    for (i = 0; i < kStars; i++) {
        PSVEC4Add(points, speeds, to);
        speeds->y -= 3.0f;
        alphas[i] = sprites->a;
        if (alphas[i] >= 4) {
            alphas[i] -= 4;
        } else {
            alphas[i] = 0;
        }
        to++;
        speeds++;
        points++;
        sprites++;
    }
    prim->mBuffer ^= 1;
    memcpy(prim->mPoints[prim->mBuffer], gScratchpad, kStars * sizeof(Vec4));
    sprites = prim->mVertices[prim->mBuffer];
    sprites[0].a = alphas[0];
    sprites[1].a = alphas[1];
    sprites[2].a = alphas[2];
    return self->mLife < 0 ? -1 : 0;
}

/* The first one still goes round. */
static s32 DizzyStarsOne(DizzyStars* self) {
    Prim* prim = self->mPrim;
    Vec4* to = (Vec4*)gScratchpad;
    Vec4* points;
    Vec4* speeds;
    PrimSprite* sprites;
    s32 i;
    Vec4 middle;
    u16 alphas[kStars];

    DizzyStarsPlace(&middle, self->mAt, &self->mOffset);
    TransformPoints(self->mPoints, (Vec4*)gScratchpad, 1);
    sprites = prim->mVertices[prim->mBuffer];
    points = prim->mPoints[prim->mBuffer];
    sprites++;
    points++;
    to++;
    speeds = &self->mSpeeds[1];
    for (i = 1; i < kStars; i++) {
        PSVEC4Add(points, speeds, to);
        speeds->y -= 3.0f;
        alphas[i] = sprites->a;
        if (alphas[i] >= 4) {
            alphas[i] -= 4;
        } else {
            alphas[i] = 0;
        }
        to++;
        speeds++;
        points++;
        sprites++;
    }
    prim->mBuffer ^= 1;
    memcpy(prim->mPoints[prim->mBuffer], gScratchpad, kStars * sizeof(Vec4));
    sprites = prim->mVertices[prim->mBuffer];
    sprites[1].a = alphas[1];
    sprites[2].a = alphas[2];
    if (self->mLife <= kLifeOne) {
        DizzyStarsSpeed(&self->mSpeeds[0], (Vec4*)gScratchpad, &middle);
        self->mAct = DizzyStarsNone;
    }
    return 0;
}

/* Two go round, the second one on its way to the other side of the first. */
static s32 DizzyStarsTwo(DizzyStars* self) {
    Prim* prim = self->mPrim;
    Vec4* points = self->mPoints;
    Vec4* to = (Vec4*)gScratchpad;
    Vec4 middle;
    Vec4 star;
    Angles angles;
    u32 alpha;

    star.x = 100.0f;
    star.y = 0.0f;
    star.z = 0.0f;
    angles.x = 0;
    angles.y = 0x556 + (kLifeThree - self->mLife) * 50;
    if (angles.y > 0x800) {
        angles.y = 0x800;
    }
    angles.z = 0;
    TransformMake(&lbl_7F493220, &angles);
    TransformPoints(&star, &points[1], 1);
    DizzyStarsPlace(&middle, self->mAt, &self->mOffset);
    TransformPoints(points, to, 2);
    PSVEC4Add(&prim->mPoints[prim->mBuffer][2], &self->mSpeeds[2], &to[2]);
    self->mSpeeds[2].y -= 3.0f;
    alpha = ((PrimSprite*)prim->mVertices[prim->mBuffer])[2].a;
    if (alpha >= 4) {
        alpha -= 4;
    } else {
        alpha = 0;
    }
    prim->mBuffer ^= 1;
    memcpy(prim->mPoints[prim->mBuffer], gScratchpad, kStars * sizeof(Vec4));
    ((PrimSprite*)prim->mVertices[prim->mBuffer])->a = alpha;       /* the first one's: a mistake of the game's */
    if (self->mLife <= kLifeTwo) {
        DizzyStarsSpeed(&self->mSpeeds[1], (Vec4*)gScratchpad + 1, &middle);
        self->mAct = DizzyStarsOne;
    }
    return 0;
}

static s32 DizzyStarsThree(DizzyStars* self) {
    Prim* prim = self->mPrim;
    Vec4* to = (Vec4*)gScratchpad;
    Vec4 middle;

    prim->mBuffer ^= 1;
    DizzyStarsPlace(&middle, self->mAt, &self->mOffset);
    TransformPoints(self->mPoints, to, kStars);
    memcpy(prim->mPoints[prim->mBuffer], gScratchpad, kStars * sizeof(Vec4));
    if (self->mLife <= kLifeThree) {
        DizzyStarsSpeed(&self->mSpeeds[2], &to[2], &middle);
        self->mAct = DizzyStarsTwo;
    }
    return 0;
}

static void DizzyStarsUpdate(DizzyStars* self) {
    PrimUseTexture(self->mPrim, *self->mMaps);
    if (self->mAt == NULL) {
        ActorSendToOwner(self, 0xFF02, (s32)self);
        ActorEnd(self);
    } else if (self->mAct(self) == -1) {
        ActorSendToOwner(self, 0xFF02, (s32)self);
        ActorEnd(self);
    }
}

static void DizzyStarsEnd(DizzyStars* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static s32 DizzyStarsFill(DizzyStars* self, Texture* texture) {
    Vec4* points;
    PrimSprite* sprites;
    Vec4* place = self->mPoints;
    s32 i;
    Vec4 star;
    Angles angles;

    star.x = 100.0f;
    star.y = 0.0f;
    star.z = 0.0f;
    angles.x = 0;
    angles.y = 0;
    angles.z = 0;
    for (i = 0; i < kStars; i++) {
        TransformMake(&lbl_7F493220, &angles);
        TransformPoints(&star, place, 1);
        angles.y += 4096 / kStars;
        place++;
    }
    points = self->mPrim->mPoints[0];
    sprites = self->mPrim->mVertices[0];
    DizzyStarsPlace(&star, self->mAt, &self->mOffset);
    TransformPoints(self->mPoints, points, kStars);
    for (i = 0; i < kStars; i++) {
        sprites->u0 = 0;
        sprites->v0 = 0;
        sprites->u1 = 0x1000;
        sprites->v1 = 0x1000;
        sprites->mWidth = 25;
        sprites->mHeight = 25;
        sprites->r = 200;
        sprites->g = 200;
        sprites->b = 64;
        sprites->a = 128;
        sprites++;
    }
    return 1;
}

static s32 DizzyStarsInit(DizzyStars* self, s32* maps) {
    Texture* texture;
    Prim* prim;

    if (self->mAt == NULL) {
        return -1;
    }
    prim = self->mPrim = PrimNew(0xA0004, 1, kStars, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0xC49F77);
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    self->mMaps = maps;
    DizzyStarsFill(self, texture);
    memcpy(prim->mPoints[1], prim->mPoints[0], kStars * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kStars * sizeof(PrimSprite));
    self->mAct = DizzyStarsThree;
    ActorSetMessage(self, DizzyStarsMessage);
    if (JeepSnakeIsThere()) {
        Vec4 half = {0.5f, 0.5f, 0.5f, 1.0f};
        Matrix matrix;

        MatrixTranspose(&self->mPrim->mMatrix, &matrix);
        fn_7F09199C(&matrix, &half);
        MatrixTurned(&matrix, &self->mPrim->mMatrix);
    }
    return 0;
}

void* NewDizzyStars(Matrix* at, s32* maps) {
    DizzyStars* self = ActorNew(6, kActorNoLowMemory, sizeof(DizzyStars), 0);

    if (self != NULL) {
        self->mAt = at;
        self->mLife = 1800;
        self->mOffset.x = 0.0f;
        self->mOffset.y = 100.0f;
        self->mOffset.z = 300.0f;
        ActorSetFuncs(self, (ActorFunc)DizzyStarsUpdate, (ActorFunc)DizzyStarsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (DizzyStarsInit(self, maps) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewDizzyStarsAbove(Matrix* at, s32* maps) {
    DizzyStars* self = ActorNew(6, kActorNoLowMemory, sizeof(DizzyStars), 0);

    if (self != NULL) {
        self->mAt = at;
        self->mLife = 1800;
        self->mOffset.x = 0.0f;
        self->mOffset.y = 100.0f;
        self->mOffset.z = 0.0f;
        ActorSetFuncs(self, (ActorFunc)DizzyStarsUpdate, (ActorFunc)DizzyStarsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (DizzyStarsInit(self, maps) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewDizzyStarsAt(s32 name, s32 map) {
    DizzyStars* self;
    Matrix matrix;
    s32 place[3];
    Vec4 at;

    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), place);
        IntsToVec4(place, &at);         /* reads a fourth number that isn't there; at.w isn't used */
    }
    PSMTX44Identity(&matrix);
    matrix.mRow[3].x = at.x;
    matrix.mRow[3].y = at.y;
    matrix.mRow[3].z = at.z;
    self = NewDizzyStars(&matrix, &map);
    if (self != NULL) {
        PSMTX44Copy(&matrix, &self->mMatrix);
        self->mAt = &self->mMatrix;
        self->mMap = map;
        self->mMaps = &self->mMap;
    }
    return self;
}
