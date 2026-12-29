#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Runtime/String.h"

/* A trail of footprints on the ground that fades from its beginning. How many are gone is kept with the play (GameState.mFootprintsGone):
   whoever comes back finds the rest. */

enum { kSteps = 33, kPrints = 128, kPieces = 8 };

/* A print's four points. Their w is free: PrintsFade counts there. */
typedef struct Print {
    Vec4 mCorners[4];               /* w of the second: how strong it is, up to 255; of the third: frames until it fades */
} Print;

typedef struct Footprints {
    Actor mActor;                   /* 0x00 */
    u8 x30_[0xC];
    s32 mName;                      /* 0x3C */
    s32 mWhere;                     /* 0x40 */
    s32 mNext;                      /* 0x44  the print that is made next */
    Prim* mPrim;                    /* 0x48 */
    Vec4 mPlace;                    /* 0x4C  0, 0, 0, 1 */
    s32 mFrames;                    /* 0x5C  how long the next one stays */
    s32 mFirstFrames;               /* 0x60 */
    s32 mMoreFrames;                /* 0x64  so much longer each */
} Footprints;
CHECK_SIZEOF(Footprints, 0x68);

static void FootprintsMessages(Footprints* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    while (count-- > 0) {
        switch (message->mWords[0]) {
        case 1:
            ActorEnd(self);
            break;
        }
    }
}

static Vec4 sFoot[4] = {{84.0f, 180.0f, 0.0f, 1.0f}, {-84.0f, 180.0f, 0.0f, 1.0f}, {84.0f, -180.0f, 0.0f, 1.0f}, {-84.0f, -180.0f, 0.0f, 1.0f}};
static Vec4 sOtherFoot[4] = {{-84.0f, 180.0f, 0.0f, 1.0f}, {84.0f, 180.0f, 0.0f, 1.0f}, {-84.0f, -180.0f, 0.0f, 1.0f}, {84.0f, -180.0f, 0.0f, 1.0f}};

static void PrintPlace(Footprints* self, Vec4* corners, Vec4* at, Angles* angles, s16 yaw, s32 foot) {
    Angles turn;

    turn.x = 0;
    turn.y = 0;
    turn.z = yaw;
    TransformMake(&self->mPlace, &turn);
    if (foot == 1) {
        TransformPoints(sFoot, corners, 4);
    } else {
        TransformPoints(sOtherFoot, corners, 4);
    }
    TransformMake(at, angles);
    TransformPoints(corners, corners, 4);
    corners[0].w = 1.0f;
    corners[1].w = 255.0f;
    corners[2].w = self->mFrames;
}

/* 1: some are left */
static s32 PrintsFade(Footprints* self, s32 buffer) {
    Vec4* points = self->mPrim->mPoints[buffer];
    PrimVertex* vertices = self->mPrim->mVertices[buffer];
    Vec4* pointsBefore = self->mPrim->mPoints[1 - buffer];
    PrimVertex* verticesBefore = self->mPrim->mVertices[1 - buffer];
    s32 i;
    PrimVertex* vertex;
    s32 gone, alpha;
    Vec4* strength;
    Vec4* frames;

    memcpy(points, pointsBefore, kPrints * 4 * sizeof(Vec4));
    memcpy(vertices, verticesBefore, kPrints * 4 * sizeof(PrimVertex));
    gState->mFootprintsGone = 0;
    gone = 0;
    vertex = vertices;
    strength = &points[1];
    frames = &points[2];
    for (i = 0; i < kPrints - 1; i++) {
        if (strength->w > 0.0f) {
            if (frames->w > 0.0) {
                frames->w -= 1.0f;
                alpha = strength->w;
            } else {
                strength->w -= 0.25f;
                alpha = strength->w;
            }
        } else {
            strength->w = 0.0f;
            alpha = 0;
            gone++;
        }
        if (i < kSteps && strength->w <= 100.0f) {
            gState->mFootprintsGone++;
        }
        vertex[0].a = alpha;
        vertex[1].a = alpha;
        vertex[2].a = alpha;
        vertex[3].a = alpha;
        vertex += 4;
        strength += 4;
        frames += 4;
    }
    if (gone != kPrints - 1) {
        return 1;
    }
    return 0;
}

static void FootprintsUpdate(Footprints* self) {
    s32 buffer;

    FootprintsMessages(self);
    self->mPrim->mFlags &= ~0x3000;
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    PrimUseTexture(self->mPrim, gTextureSet);
    PrintsFade(self, buffer);
}

static s32 FootprintsPlace(Footprints* self) {
    s32 buffer = self->mPrim->mBuffer;
    Vec4 places[kSteps] = {
        {-1355.52f, -21895.0f, 26792.61f, 1.0f},
        {-1956.34f, -21895.0f, 26837.99f, 1.0f},
        {-2554.54f, -21895.0f, 26775.0f, 1.0f},
        {-3178.89f, -21895.0f, 26811.11f, 1.0f},
        {-3357.41f, -21895.0f, 26252.63f, 1.0f},
        {-3450.0f, -21895.0f, 25660.01f, 1.0f},
        {-3438.75f, -21895.0f, 25056.76f, 1.0f},
        {-3165.77f, -21895.0f, 24643.28f, 1.0f},
        {-2561.1f, -21895.0f, 24641.15f, 1.0f},
        {-2088.16f, -21895.0f, 24377.13f, 1.0f},
        {-1768.8f, -21895.0f, 23934.02f, 1.0f},
        {-1181.36f, -21895.0f, 23807.55f, 1.0f},
        {-577.81f, -21895.0f, 23831.0f, 1.0f},
        {49.51f, -21895.0f, 23771.6f, 1.0f},
        {164.31f, -21895.0f, 24371.47f, 1.0f},
        {688.15f, -21895.0f, 24580.06f, 1.0f},
        {1284.57f, -21895.0f, 24675.11f, 1.0f},
        {1885.78f, -21895.0f, 24635.41f, 1.0f},
        {2483.21f, -21895.0f, 24725.62f, 1.0f},
        {3084.08f, -21895.0f, 24687.96f, 1.0f},
        {3525.0f, -21895.0f, 24472.25f, 1.0f},
        {3525.0f, -21895.0f, 23869.18f, 1.0f},
        {3525.0f, -21895.0f, 23274.93f, 1.0f},
        {3290.6f, -21895.0f, 22875.0f, 1.0f},
        {2696.89f, -21895.0f, 22811.83f, 1.0f},
        {2095.44f, -21895.0f, 22843.5f, 1.0f},
        {1575.18f, -21895.0f, 22664.75f, 1.0f},
        {1449.38f, -21895.0f, 22225.0f, 1.0f},
        {1493.44f, -21895.0f, 21476.27f, 1.0f},
        {1406.58f, -21895.0f, 20880.01f, 1.0f},
        {1450.42f, -21895.0f, 20277.27f, 1.0f},
        {1365.1f, -21895.0f, 19680.98f, 1.0f},
        {1407.25f, -21895.0f, 19078.68f, 1.0f},
    };
    s32 feet[kSteps] = {1, 2, 1, 2, 1, 2, 1, 2, 1, 2, 1, 2, 1, 2, 1, 2, 1, 2, 1, 2, 1, 2, 1, 2, 1, 2, 1, 2, 1, 2, 1, 2, 1};
    s32 yaws[kSteps] = {2890, 3189, 2887, 2889, 1941, 2229, 1921, 1254, 917, 2001, 968, 1207, 902, 542, 39, 1121, 835,
                        1135, 833, 1141, 1801, 2140, 1832, 3145, 2875, 3179, 2026, 2210, 1911, 2210, 1910, 2211, 1902};
    Angles flat = {0xC01, 0, 0, 0};
    s32 i;

    if (gState->mFootprintsGone == 0) {
        self->mFrames = self->mFirstFrames;
    } else {
        self->mFrames = 0;
    }
    for (i = 0; i < kSteps; i++) {
        if (i > gState->mFootprintsGone) {
            PrintPlace(self, &self->mPrim->mPoints[buffer][self->mNext * 4], &places[i], &flat, yaws[i], feet[i]);
            self->mNext++;
            if (self->mNext >= kPrints - 1) {
                self->mNext = 0;
            }
            self->mFrames += self->mMoreFrames;
        }
    }
    return 1;
}

static void FootprintsEnd(Footprints* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

#define POINT(point, uu, vv, flags) \
    point.u = uu;                   \
    point.v = vv;                   \
    point.q = 0x1000;               \
    point.mFlags = flags;           \
    point.r = 4;                    \
    point.g = 9;                    \
    point.b = 0x22;                 \
    point.a = 0xFF

static s32 FootprintsMakePrim(Footprints* self, Prim* prim, Texture* texture) {
    Vec4* points;
    PrimVertex* vertices;
    s32 i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    points = prim->mPoints[0];
    vertices = prim->mVertices[0];
    for (i = 0; i < kPieces; i++) {
        for (k = 0; k < kPrints / kPieces; k++) {
            points[0] = lbl_7F493220;
            points[1] = lbl_7F493220;
            points[2] = lbl_7F493220;
            points[3] = lbl_7F493220;
            POINT(vertices[0], 0, 0x1000, 0x8FFF);
            POINT(vertices[1], 0x1000, 0x1000, 0x8FFF);
            POINT(vertices[2], 0, 0, 0xFFF);
            POINT(vertices[3], 0x1000, 0, 0xFFF);
            points += 4;
            vertices += 4;
        }
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPrints * 4 * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPrints * 4 * sizeof(PrimVertex));
    return 1;
}

static s32 FootprintsInit(Footprints* self, s32 name, s32 where) {
    Texture* texture;
    Prim* prim;
    char* at;

    texture = TextureFind(0x45CB2E);
    prim = self->mPrim = PrimNew(kPrimStrip | kPrimBlended | kPrimTextured | 0x10000, kPieces, kPrints / kPieces * 4, 0);
    FootprintsMakePrim(self, prim, texture);
    at = ScriptFind('o');
    if (at != NULL) {
        self->mFirstFrames = ScriptValue(at);
    } else {
        self->mFirstFrames = 0;
    }
    at = ScriptFind('i');
    if (at != NULL) {
        self->mMoreFrames = ScriptValue(at);
    } else {
        self->mMoreFrames = 0;
    }
    at = ScriptFind('r');
    if (at != NULL) {
        gState->mFootprintsGone = ScriptValue(at);
    }
    self->mName = name;
    self->mWhere = where;
    self->mNext = 0;
    self->mPlace = lbl_7F493220;
    self->mFrames = 0;
    FootprintsPlace(self);
    return 0;
}

void* NewFootprints(s32 name, s32 where) {
    Footprints* self = ActorNew(6, kActorNoLowMemory, sizeof(Footprints), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FootprintsUpdate, (ActorFunc)FootprintsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (FootprintsInit(self, name, where) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
