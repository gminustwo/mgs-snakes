#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/gcn_dgd.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/Camera.h"
#include "Game/DriftingPuffs.h"
#include "Game/EffectTools.h"
#include "Game/SmokePlume.h"
#include "Game/Status.h"
#include "Game/WhiteFlash.h"
#include "Game/Wind.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Four large puffs of haze that the wind blows past the camera in a snow storm. One that leaves the box around the eye fades and starts
 * again somewhere else in it. */

enum { kPuffs = 4 };

typedef struct DriftingPuffs {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    s32 mScript;                    /* 0x34 */
    s32 mIsOn;                      /* 0x38 */
    s32 mMode;                      /* 0x3C  lbl_8057EFA8 in the last frame */
    s32 mUntilFlicker;              /* 0x40  frames, then they flicker */
    s32 mFlicker;                   /* 0x44  for so many */
    s32 mAlpha;                     /* 0x48 */
    u8 r, g, b;                     /* 0x4C */
    u8 mMostAlpha;                  /* 0x4F */
    Vec4 mMax;                      /* 0x50  the box, seen from the eye */
    Vec4 mMin;                      /* 0x60 */
    Vec4 mPlaces[kPuffs];           /* 0x70 */
    u8 xb0_[4];
    Prim* mPrim;                    /* 0xB4 */
} DriftingPuffs;
CHECK_SIZEOF(DriftingPuffs, 0xB8);

extern s32 lbl_8057EFA8;            /* 1: goggles or a scope change the picture (a guess); nobody sets it */
static Angles sWind;                /* 8057F450  goes after lbl_7F47ED38 */

static void DriftingPuffsUpdate(DriftingPuffs* self) {
    Message* message;
    s32 count;
    s32 i;
    s32 buffer;
    f32 most;
    f32 scaleX, scaleY;
    PrimSprite* vertex;
    Vec4* place;
    Vec4* point;
    Vec4 offset;
    Vec4 high;
    Vec4 low;
    Vec4 eye;
    Vec4 step;

    count = MessagesFor(self->mName, &message);
    for (message += count - 1; --count >= 0; message--) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsOn = 0;
            break;
        case 1:
            self->mIsOn = 1;
            break;
        case -1:
        case 2:
            ActorEnd(self);
            break;
        }
    }
    if ((SnakeStatus(0x4000, 0) && SnakeStatus(1, 0)) || lbl_8059F24C & 1) {
        self->mPrim->mFlags |= 3 * kPrimHidden;
        return;
    }
    if (!self->mIsOn) {
        self->mPrim->mFlags |= 3 * kPrimHidden;
        return;
    }
    self->mPrim->mFlags &= ~(3 * kPrimHidden);
    if (self->mMode == 0 && lbl_8057EFA8 == 1) {
        NewWhiteFlash(2, 0);
    }
    self->mMode = lbl_8057EFA8;
    step.x = 0.0f;
    step.z = 0.0f;
    if (0.5f * lbl_80575900 > 200.0f) {
        step.y = 0.5f * -lbl_80575900;
    } else {
        step.y = -200.0f;
    }
    fn_7F1C6D5C(&sWind, &lbl_7F47ED38, 0.999f - 0.04f * lbl_80575D68);
    TransformMake(&lbl_7F493220, &sWind);
    TransformPoints(&step, &step, 1);
    step.y *= 0.25f;
    PSVEC4Scale(&step, &step, lbl_80575D68);
    eye = ViewGet(0)->mEye;
    PSVEC4Add(&eye, &self->mMax, &high);
    PSVEC4Add(&eye, &self->mMin, &low);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    place = self->mPlaces;
    vertex = self->mPrim->mVertices[buffer];
    if (lbl_8057EFA8) {
        if (self->mFlicker > 0) {
            self->mFlicker--;
            self->mAlpha = 12.8f + 3.2f * Random01();
        } else {
            if (self->mUntilFlicker > 0) {
                self->mUntilFlicker--;
            } else {
                self->mUntilFlicker = (Random() & 0x7F) + 4;
                self->mFlicker = (Random() & 7) + 4;
            }
            self->mAlpha = 16;
        }
        for (i = 0; i < kPuffs; i++) {
            vertex->r = self->r;
            vertex->g = self->g;
            vertex->b = self->b;
            vertex->a = self->mAlpha;
            if (!BoxHolds(place, &high, &low)) {
                offset.x = offset.y = offset.z = 12000.0f * Random01();
                PSVEC4Add(&low, &offset, place);
            }
            PSVEC4Add(place, &step, place);
            place++;
            vertex++;
        }
    } else {
        if (lbl_805732DC) {
            most = self->mMostAlpha;
        } else {
            most = (s32)(32.0f * (0.5f - 0.5f * lbl_80575D68)) + 16;
        }
        for (i = 0; i < kPuffs; i++) {
            if (BoxHolds(place, &high, &low)) {
                vertex->a++;
                if (vertex->a > most) {
                    vertex->a = most;
                }
            } else if (vertex->a > 1) {
                vertex->a--;
            } else {
                offset.x = offset.y = offset.z = 12000.0f * Random01();
                PSVEC4Add(&low, &offset, place);
            }
            PSVEC4Add(place, &step, place);
            place++;
            vertex++;
        }
    }
    /* in the picture they are all equally near, at a size that goes by how far away they are */
    scaleX = 51.0f / gChannels[0].mZoom;
    scaleY = 51.0f / (1.1666666f * gChannels[0].mWidth / gChannels[0].mHeight) / gChannels[0].mZoom;
    TransformSet(&gChannels[0].mWorldToScreen);
    TransformPoints(self->mPlaces, self->mPrim->mPoints[buffer], kPuffs);
    point = self->mPrim->mPoints[buffer];
    vertex = self->mPrim->mVertices[buffer];
    for (i = 0; i < kPuffs; i++) {
        if (point->z >= point->w) {
            point->w = point->w > 0.0f ? point->w : -point->w;
            vertex->mHeight = vertex->mWidth = 360000.0f / point->w;
            point->z = -51.0f;
            point->x = scaleX * point->x / point->w;
            point->y = scaleY * point->y / point->w;
        } else {
            vertex->mWidth = 0;
            vertex->mHeight = 0;
            vertex->a = 0;
            *point = lbl_7F493220;
        }
        point++;
        vertex++;
    }
}

static void DriftingPuffsEnd(DriftingPuffs* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 DriftingPuffsMakePrim(DriftingPuffs* self, Prim* prim, Texture* texture) {
    PrimSprite* vertex;
    s32 i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    vertex = prim->mVertices[0];
    for (i = 0; i < kPuffs; i++) {
        vertex->u0 = 0;
        vertex->v0 = 0;
        vertex->u1 = 0x1000;
        vertex->v1 = 0x1000;
        vertex->mWidth = 0;
        vertex->mHeight = 0;
        if (lbl_805732DC) {
            vertex->r = self->r;
            vertex->g = self->g;
            vertex->b = self->b;
        } else {
            vertex->r = 0xBF;
            vertex->g = 0xBF;
            vertex->b = 0xBF;
        }
        vertex->a = 0;
        vertex++;
    }
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    MemClear(self->mPlaces, sizeof(self->mPlaces));
    MemClear(prim->mPoints[0], kPuffs * sizeof(Vec4));
    MemClear(prim->mPoints[1], kPuffs * sizeof(Vec4));
    return 1;
}

static s32 DriftingPuffsInit(DriftingPuffs* self) {
    Prim* prim;
    Texture* texture;

    self->mIsOn = 1;
    self->mMax.x = 6000.0f;
    self->mMax.y = 6000.0f;
    self->mMax.z = 6000.0f;
    self->mMin.x = -6000.0f;
    self->mMin.y = -6000.0f;
    self->mMin.z = -6000.0f;
    texture = TextureFind(0x396197);
    prim = self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimInView | kPrimSprites, 1, kPuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    if (DriftingPuffsMakePrim(self, prim, texture) == 0) {
        return -1;
    }
    prim->mFlags |= 14 * kPrimHidden;
    self->mMode = 0;
    return 0;
}

void* NewDriftingPuffs(s32 name, s32 script) {
    DriftingPuffs* self = ActorNew(6, kActorNoLowMemory, sizeof(DriftingPuffs), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DriftingPuffsUpdate, (ActorFunc)DriftingPuffsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->mScript = script;
        if (DriftingPuffsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* 0: on, 1: off, 2: another color, its four numbers are values[1] to [4] */
static s32 DriftingPuffsMessage(DriftingPuffs* self, s32 message, s32 value) {
    s32* values = (s32*)value;
    PrimSprite* vertex; PrimSprite* other;
    s32 most;
    s32 i;

    switch (message) {
    case 0:
        self->mIsOn = 1;
        break;
    case 1:
        self->mIsOn = 0;
        break;
    case 2:
        self->r = values[1];
        self->g = values[2];
        self->b = values[3];
        most = values[4] * 2;
        if (most > 255) {
            most = 255;
        }
        self->mMostAlpha = most;
        vertex = self->mPrim->mVertices[0];
        other = self->mPrim->mVertices[1];
        for (i = 0; i < kPuffs; i++) {
            vertex->r = other->r = self->r;
            vertex->g = other->g = self->g;
            vertex->b = other->b = self->b;
            vertex++;
            other++;
        }
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* fn_7F1F9194(s32 name, u32 color) {
    DriftingPuffs* self = ActorNew(6, kActorNoLowMemory, sizeof(DriftingPuffs), 0);
    s32 most;

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DriftingPuffsUpdate, (ActorFunc)DriftingPuffsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->r = color;
        self->g = color >> 8;
        self->b = color >> 16;
        most = color >> 24;
        most *= 2;
        if (most > 255) {
            most = 255;
        }
        self->mMostAlpha = most;
        if (DriftingPuffsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)DriftingPuffsMessage);
    }
    return self;
}
