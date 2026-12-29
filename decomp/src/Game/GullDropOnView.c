#include "Game/GullDrop.h"
#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/PadVibration.h"
#include "Game/PrimTools.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A gull's dropping that hit Snake's face while he looks through his own eyes (what it is is a guess): a round spot in front of the
   camera that spreads and runs down, and slides when he turns his head. Two fans of triangles, the second one stays where it hit. */

enum { kRim = 16, kFan = kRim * 2, kPoints = kFan + 2 };

typedef struct Offset {
    f32 x, y;
} Offset;

typedef struct GullDropOnView {
    Actor mActor;                   /* 0x000 */
    s32 mFrames;                    /* 0x030  as given, nobody looks at it */
    s32 mAlpha;                     /* 0x034 */
    s32 mSpotAlpha;                 /* 0x038 */
    f32 mX, mY;                     /* 0x03C  where it hit, at a distance of kNear */
    f32 mSlideX, mSlideY;           /* 0x044  how far its middle has moved, y down */
    f32 mPush;                      /* 0x04C  how much it slides with the head */
    f32 mRun;                       /* 0x050  how fast it runs down */
    f32 mSpread;                    /* 0x054 */
    Angles mCamera;                 /* 0x058  the camera's of the last frame */
    f32 mRadius[kPoints];           /* 0x060 */
    Offset mMoved[kPoints];         /* 0x0E8 */
    s32 mWaits[kPoints];            /* 0x1F8  frames before a point of the spot shows */
    Offset mSpotMoved[kPoints];     /* 0x280 */
    Prim* mPrim;                    /* 0x390 */
    Prim* mSpot;                    /* 0x394 */
} GullDropOnView;
CHECK_SIZEOF(GullDropOnView, 0x398);

static s32 sCount;                  /* 805816D8  how many there are */

static void GullDropOnViewUpdate(GullDropOnView* self) {
    Vec4 way = {0.0f, 0.0f, 1.0f, 1.0f};
    Angles angles;
    Angles turn;
    s32 direction;
    PrimVertex* spotVertex;
    Vec4* point;
    f32* radius;
    Offset* moved;
    s32 buffer;
    s32 i;
    PrimVertex* vertex;
    Prim* spot;
    Prim* prim;
    Vec4* points;
    s32 k;
    PrimVertex* vertices;
    s32 angle;
    Offset* spotMoved;
    Vec4* spotPoint;
    Vec4* spotPoints;
    s32 spotAngle;
    PrimVertex* spotVertices;
    f32 s, c, along, down;
    f32 slide;

    prim = self->mPrim;
    if (SnakeStatus(3, 0) == 0) {
        prim->mHidden |= 0x3000;
        ActorEnd(self);
        return;
    }
    prim->mHidden &= ~0x3000;
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    buffer = prim->mBuffer;
    angles.x = fn_7F173E40(&gChannels[kChannelMain].mCamera);
    angles.y = fn_7F173D6C(&gChannels[kChannelMain].mCamera);
    angles.z = 0;
    turn.x = angles.x - self->mCamera.x;
    turn.y = angles.y - self->mCamera.y;
    turn.z = angles.z - self->mCamera.z;
    self->mRun *= 0.98f;
    self->mPush *= 0.98f;
    self->mSpread *= 0.8f;
    TransformMake(&lbl_7F493220, &turn);
    TransformPoints(&way, &way, 1);
    slide = Atan2F(-way.x, way.y);
    PSVEC4Scale(&way, &way, 2.0f * self->mPush);
    self->mSlideX += 0.45f * (way.x * self->mPush);
    self->mSlideY += 0.45f * (-way.y * self->mPush) + 0.4f * self->mRun;
    direction = (s32)(2048.0f * slide / 3.1415927f) & 0xFFF;
    point = prim->mPoints[buffer];
    vertex = prim->mVertices[buffer];
    points = point;
    vertices = vertex;
    radius = self->mRadius;
    moved = self->mMoved;
    for (i = 0; i < kFan; i++) {
        angle = i / 2 % kRim * 4096 / kRim;
        s = fn_7F22F6C4(angle);
        c = fn_7F22F6C4(angle + 0x400);
        along = 0.8f * (AngleBetween(direction, angle) / 2048.0f) + 0.2f;
        down = 0.8f * (AngleBetween(0x800, angle) / 2048.0f) + 0.2f;
        *radius += self->mSpread;
        if (i % 2 == 0) {
            point->x = self->mX + self->mSlideX;
            point->y = self->mY - self->mSlideY;
            point->z = -51.0f;
            moved++;
        } else {
            moved->x += self->mPush * (way.x * along);
            point->x = moved->x + (s * *radius + self->mX);
            moved->y += self->mPush * (-way.y * along) + self->mRun * down;
            point->y = c * *radius + self->mY - moved->y;
            point->z = -51.0f;
            moved++;
        }
        vertex->a = self->mAlpha * (2.0f / gChannels[kChannelMain].mZoom);
        radius++;
        point++;
        vertex++;
    }
    point[0] = points[0];
    point[1] = points[1];
    vertex[0] = vertices[0];
    vertex[1] = vertices[1];

    spot = self->mSpot;
    PrimUseTexture(spot, gTextureSet);
    spot->mBuffer ^= 1;
    buffer = spot->mBuffer;
    spot->mHidden &= ~0x3000;
    for (k = 0; k < kFan; k++) {
        if (self->mWaits[k] > 0) {
            self->mWaits[k]--;
        }
    }
    spotPoint = spot->mPoints[buffer];
    spotVertex = spot->mVertices[buffer];
    spotPoints = spotPoint;
    spotVertices = spotVertex;
    spotMoved = self->mSpotMoved;
    for (k = 0; k < kFan; k++) {
        spotAngle = k / 2 % kRim * 4096 / kRim;
        s = fn_7F22F6C4(spotAngle);
        c = fn_7F22F6C4(spotAngle + 0x400);
        down = 0.8f * (AngleBetween(0x800, spotAngle) / 2048.0f) + 0.2f;
        if (k % 2 == 0) {
            spotPoint->x = self->mX;
            spotPoint->y = self->mY;
            spotPoint->z = -51.0f;
            spotMoved++;
        } else {
            spotPoint->x = spotMoved->x + (12.0f * s + self->mX);
            spotMoved->y += 0.5f * (self->mRun * down);
            spotPoint->y = 12.0f * c + self->mY - spotMoved->y;
            spotPoint->z = -51.0f;
            spotMoved++;
        }
        spotPoint++;
        if (self->mWaits[k] > 0 || k % 2 == 0) {
            spotVertex->a = 0;
        } else {
            spotVertex->a = self->mSpotAlpha * (2.0f / gChannels[kChannelMain].mZoom);
        }
        spotVertex++;
    }
    spotPoint[0] = spotPoints[0];
    spotPoint[1] = spotPoints[1];
    spotVertex[0] = spotVertices[0];
    spotVertex[1] = spotVertices[1];
    self->mCamera = angles;
}

static void GullDropOnViewEnd(GullDropOnView* self) {
    self->mPrim = PrimEnd(self->mPrim);
    self->mSpot = PrimEnd(self->mSpot);
    sCount--;
}

/* isSpot: its middle can't be seen */
static s32 GullDropOnViewMakePrim(Prim* prim, Texture* texture, s32 isSpot) {
    s32 i;
    u8 r, g, b, a;
    Vec4* points0;
    Vec4* points1;
    PrimVertex* vertices0;
    PrimVertex* vertices1;
    s32 turn;
    s32 angle;
    f32 s, c;
    const Vec4* zero;

    if (isSpot == 0) {
        r = 0x8B;
        g = 0x96;
        b = 0x73;
        a = 0x80;
    } else {
        r = 0x8B;
        g = 0x96;
        b = 0x73;
        a = 0x80;
    }
    PrimSetTexture(prim, texture);
    points0 = prim->mPoints[0];
    points1 = prim->mPoints[1];
    vertices0 = prim->mVertices[0];
    vertices1 = prim->mVertices[1];
    zero = &lbl_7F493220;
    turn = rand() % 4096;
    for (i = 0; i < kPoints; i++) {
        angle = turn + i / 2 % kRim * 4096 / kRim;
        angle %= 4096;
        s = fn_7F22F6C4(angle);
        c = fn_7F22F6C4(angle + 0x400);
        if (i % 2 == 0) {
            vertices0->u = vertices1->u = 0x800;
            vertices0->v = vertices1->v = 0x800;
        } else {
            vertices0->u = vertices1->u = 4096.0f * (0.5f * s + 0.5f);
            vertices0->v = vertices1->v = 4096.0f * (0.5f * c + 0.5f);
        }
        vertices0->q = vertices1->q = 0x1000;
        vertices0->mFlags = vertices1->mFlags = 0xFFF;
        vertices0->r = vertices1->r = r;
        vertices0->g = vertices1->g = g;
        vertices0->b = vertices1->b = b;
        if (isSpot == 1) {
            if (i % 2 == 0) {
                vertices0->a = vertices1->a = 0;
            } else {
                vertices0->a = vertices1->a = a;
            }
        } else {
            vertices0->a = vertices1->a = a;
        }
        *points0 = *zero;
        *points1 = *zero;
        vertices0++;
        vertices1++;
        points0++;
        points1++;
    }
    return 1;
}

/* the pad's two motors: 3 for 8 frames */
static const u8 sVibration[] = {3, 8, 0, 0};
static const u8 sVibration2[] = {3, 8, 0, 0};

static s32 GullDropOnViewInit(GullDropOnView* self, Vec4* at, s32 frames) {
    Texture* texture;
    s32 i;
    f32* radius;
    f32 upScale, acrossScale;
    Prim* prim;
    Offset* moved;
    Channel* channel;
    Vec4 screen;

    self->mFrames = frames;
    self->mAlpha = 0x80;
    self->mSpotAlpha = 0x80;
    channel = &gChannels[kChannelMain];
    MatrixApply(&channel->mWorldToScreen, at, &screen);
    if (screen.w != 0.0f) {
        screen.x /= screen.w;
        screen.y /= screen.w;
        screen.z /= screen.w;
    }
    acrossScale = 51.0f / gChannels[kChannelMain].mZoom;
    upScale = 51.0f / (1.1666666f * gChannels[kChannelMain].mWidth / gChannels[kChannelMain].mHeight) / gChannels[kChannelMain].mZoom;
    self->mX = screen.x * acrossScale;
    self->mY = screen.y * upScale;
    self->mSlideX = 0.0f;
    self->mSlideY = 0.0f;
    self->mRun = 0.2f;
    self->mPush = 1.8f * SqrtAbs((channel->mCamera.mRow[2].x + channel->mCamera.mRow[2].x)           /* sic */
                                 * (channel->mCamera.mRow[2].z + channel->mCamera.mRow[2].z));
    self->mSpread = 0.1f;
    self->mCamera.x = fn_7F173E40(&gChannels[kChannelMain].mCamera);
    self->mCamera.y = fn_7F173D6C(&gChannels[kChannelMain].mCamera);
    self->mCamera.z = 0;
    radius = self->mRadius;
    moved = self->mMoved;
    for (i = 0; i < kPoints; i++) {
        *radius = 0.3f * RandomBothWays() + 8.0f;
        radius++;
        moved->x = 0.0f;
        moved->y = 0.0f;
        moved++;
    }
    texture = TextureFind(0x87A2F4);
    prim = self->mPrim = PrimNew(0xB0402, 1, kPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mHidden |= 0x3000;
    if (GullDropOnViewMakePrim(prim, texture, 0) == 0) {
        return -1;
    }
    prim->mAlpha = 0x44;
    prim->mPriority = 20000;
    texture = TextureFind(0x97A2F4);
    prim = self->mSpot = PrimNew(0xB0402, 1, kPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mHidden |= 0x3000;
    if (GullDropOnViewMakePrim(prim, texture, 1) == 0) {
        return -1;
    }
    for (i = 0; i < kPoints; i++) {
        self->mWaits[i] = i % 3 * (rand() % 4 + 2);
    }
    moved = self->mSpotMoved;
    for (i = 0; i < kPoints; i++) {
        moved->x = 0.0f;
        moved->y = 0.0f;
        moved++;
    }
    prim->mAlpha = 0x44;
    prim->mPriority = 10000;
    SoundPlayAt(0x32D, at, 0);
    NewPadVibration(sVibration, 1);
    NewPadVibration(sVibration2, 2);
    return 0;
}

void* NewGullDropOnView(Vec4* at, s32 frames) {
    GullDropOnView* self;

    if (sCount > 8) {
        return NULL;
    }
    self = ActorNew(9, kActorNoLowMemory, sizeof(GullDropOnView), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GullDropOnViewUpdate, (ActorFunc)GullDropOnViewEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GullDropOnViewInit(self, at, frames) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    sCount++;
    return self;
}
