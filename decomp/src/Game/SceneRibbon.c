#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/Camera.h"
#include "Game/SceneThings.h"
#include "Game/StreakMath.h"
#include "Runtime/String.h"

/* A line of light in a cutscene: a strip that starts at a place, goes along its matrix's z, turns its flat side to the camera and fades
 * towards its far end. */

enum { kCorners = 8 };

typedef struct SceneRibbon {
    Actor mActor;                   /* 0x00 */
    f32 a, b, g, r;                 /* 0x30  0 to 255 */
    f32 mWidth;                     /* 0x40 */
    f32 mLength;                    /* 0x44 */
    const Matrix* mFrom;            /* 0x48  where it was at the start */
    Vec4 mHead;                     /* 0x4C */
    Vec4 mTail;                     /* 0x5C */
    Matrix mAt;                     /* 0x6C */
    Prim* mPrim;                    /* 0xAC */
    Vec4 mMiddle;                   /* 0xB0  only used within a function */
    u8 xc0_[0x40];
} SceneRibbon;
CHECK_SIZEOF(SceneRibbon, 0x100);

typedef struct TexCoord {
    f32 u, v;
} TexCoord;

static TexCoord sCorners[kCorners] = {
    {0.0f, 0.0f}, {0.0f, 1.0f}, {0.5f, 0.0f}, {0.5f, 1.0f}, {0.5f, 0.0f}, {0.5f, 1.0f}, {0.5f, 0.0f}, {0.5f, 1.0f}
};

static void SceneRibbonColor(SceneRibbon* self) {
    PrimVertex* vertex = self->mPrim->mVertices[0];
    s32 i;

    for (i = 0; i < kCorners; i++, vertex++) {
        vertex->r = self->r;
        vertex->g = self->g;
        vertex->b = self->b;
        if (i < 6) {
            vertex->a = self->a;
        } else {
            vertex->a = 0;
        }
    }
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], kCorners * sizeof(PrimVertex));
}

static void SceneRibbonUpdate(SceneRibbon* self) {
    Vec4 side, other;
    Vec4* points;
    Vec4* head;
    Vec4* tail;
    Camera* camera;
    f32 wider = 0.0f;

    camera = ViewCamera(0);
    self->mPrim->mBuffer ^= 1;
    points = self->mPrim->mPoints[self->mPrim->mBuffer];
    head = &self->mHead;
    tail = &self->mTail;
    self->mHead = self->mAt.mRow[3];
    PSVEC4Add(&self->mAt.mRow[3], &self->mAt.mRow[2], tail);
    VecTowards(tail, tail, head, self->mLength);
    tail->w = head->w = 1.0f;
    VecAcross(&side, head, tail, &camera->mEye, self->mWidth + wider);
    PSVECScale(&side, &other, -1.0f);
    PSVEC4Add(head, &side, &points[0]);
    PSVEC4Add(head, &other, &points[1]);
    VecMix(&self->mMiddle, head, tail, 0.05f);
    PSVEC4Add(&self->mMiddle, &side, &points[2]);
    PSVEC4Add(&self->mMiddle, &other, &points[3]);
    VecMix(&self->mMiddle, head, tail, 0.5f);
    PSVEC4Add(&self->mMiddle, &side, &points[4]);
    PSVEC4Add(&self->mMiddle, &other, &points[5]);
    PSVEC4Add(tail, &side, &points[6]);
    PSVEC4Add(tail, &other, &points[7]);
}

static void SceneRibbonEnd(SceneRibbon* self) {
    PrimDelete(self->mPrim);
}

static s32 SceneRibbonMessage(SceneRibbon* self, s32 message, s32* value) {
    switch (message) {
    case 0:
        self->mPrim->mHidden &= ~(3 * kPrimHidden);
        break;
    case 1:
        self->mPrim->mHidden |= 3 * kPrimHidden;
        break;
    case 2:
        self->r = value[1];
        self->g = value[2];
        self->b = value[3];
        self->a = value[4];
        self->mWidth = value[5];
        self->mLength = value[6];
        SceneRibbonColor(self);
        break;
    case 0x8000:
        PSMTX44Copy((Matrix*)value, &self->mAt);
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)value);
    }
    return 0;
}

static s32 SceneRibbonInit(SceneRibbon* self, const Matrix* at) {
    Texture* texture;
    Prim* prim;
    s32 i;
    Vec4* point;
    PrimVertex* vertex;

    if (at == NULL) {
        return -1;
    }
    self->mFrom = at;
    PSMTX44Copy(self->mFrom, &self->mAt);
    self->a = self->b = self->g = self->r = 128.0f;
    self->mWidth = 3.0f;
    self->mLength = 1000.0f;
    texture = TextureFind(0x6676D0);
    prim = self->mPrim = PrimNew(0x4B0002, 1, kCorners, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim = self->mPrim;
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    self->mHead = lbl_7F493220;
    self->mTail = lbl_7F493220;
    for (i = 0; i < kCorners; i++) {
        *point++ = lbl_7F493220;
        vertex->u = (s32)(4096.0f * sCorners[i].u);
        vertex->v = (s32)(4096.0f * sCorners[i].v);
        vertex->q = 0x1000;
        if (i < 2) {
            vertex->mFlags = 0x8FFF;
        } else {
            vertex->mFlags = 0xFFF;
        }
        vertex->r = self->r;
        vertex->g = self->g;
        vertex->b = self->b;
        if (i < 6) {
            vertex->a = self->a;
        } else {
            vertex->a = 0;
        }
        vertex++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kCorners * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kCorners * sizeof(PrimVertex));
    self->mPrim->mHidden |= 3 * kPrimHidden;
    ActorSetMessage(self, (ActorMessageFunc)SceneRibbonMessage);
    return 1;
}

void* NewSceneRibbon(const Matrix* at) {
    SceneRibbon* self = ActorNew(9, kActorNoLowMemory, sizeof(SceneRibbon), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneRibbonUpdate, (ActorFunc)SceneRibbonEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneRibbonInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
