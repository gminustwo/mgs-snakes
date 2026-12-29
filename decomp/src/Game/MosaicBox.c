#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Display.h"
#include "Engine/DrawCall.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Engine/gcn_dgd.h"
#include "Game/Body.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/Ground.h"
#include "Game/MosaicBox.h"
#include "Sdk/DVD.h"
#include "Sdk/GXVert.h"

/* A square that hides something from the player as a mosaic: each of its fields shows one point of the picture. It stays at a place or at a
 * part of somebody. In scenes the disk for Japan does without. */

enum { kWidth = 512, kHeight = 448, kCorners = 4, kMosaicMatrix = 0x8000 };     /* the last one: a message, a new mMatrix */

typedef struct MosaicBox {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030 */
    s32 mMap;                       /* 0x034 */
    const Matrix* mAt;              /* 0x038  a part of somebody, or NULL */
    Matrix mMatrix;                 /* 0x03C  counts in its place in a scene */
    Vec4 mPosition;                 /* 0x07C */
    Vec4 mOffset;                   /* 0x08C  from mAt */
    s32 mCount;                     /* 0x09C  option "s", then 10 all the same. This and the next but one aren't used */
    s32 mSize;                      /* 0x0A0  from its middle to its sides */
    s32 xa4_, xa8_;                 /* 0x0A4  32 */
    s32 xac_;                       /* 0x0AC  1 */
    s32 mIsOnTop;                   /* 0x0B0  nothing hides it */
    DrawCall* mDraw;                /* 0x0B4 */
    u8 xb8_[0x10];
    Vec4 mCorners[kCorners];        /* 0x0C8  as it was made; they don't move with it */
    s32 mHidden;                    /* 0x108  a bit for each corner that a wall hides */
} MosaicBox;
CHECK_SIZEOF(MosaicBox, 0x10C);


static void MosaicBoxDraw(void* data);
static void MosaicBoxLook(MosaicBox* self);

static void MosaicBoxEnd(MosaicBox* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
}

/* The options: p its place, or m somebody, b which part and a how far from there; d its size, z 1: always in front, s isn't used */
static s32 MosaicBoxInit(MosaicBox* self, s32 name, s32 map) {
    s32 numbers[4];
    Vec4 position;
    Control* control;
    s32 part = 0;
    DrawCall* draw;
    s32 i, size;

    self->mAt = NULL;
    self->mName = name;
    self->mMap = map;
    self->mCount = 4;
    self->mSize = 150;
    self->xa8_ = 32;
    self->xa4_ = 32;
    self->mOffset.x = 0.0f;
    self->mOffset.y = 0.0f;
    self->mOffset.z = 0.0f;
    self->mOffset.w = 1.0f;
    self->mIsOnTop = 0;
    draw = DrawCallNewMiddle(0xE1, 4);
    self->mDraw = draw;
    if (draw == NULL) {
        return -1;
    }
    DrawCallShow(draw);
    DrawCallSet(draw, MosaicBoxDraw, self);
    self->mDraw->mFlags &= ~kDrawCallNotIn;
    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), numbers);
        IntsToVec4(numbers, &position);
    }
    if (ScriptFind('s') != NULL) {
        self->mCount = ScriptNextNumber();
    }
    if (ScriptFind('d') != NULL) {
        self->mSize = ScriptNextNumber();
    }
    if (ScriptFind('b') != NULL) {
        part = ScriptNextNumber();
    }
    if (ScriptFind('m') != NULL) {
        control = ControlFind(ScriptNextNumber());
        if (control != NULL && control->mBody != NULL && control->mBody->mObject != NULL) {
            self->mAt = &control->mBody->mObject->mParts[part].mMatrix;
        }
    }
    if (ScriptFind('a') != NULL) {
        ScriptInts(ScriptMore(), numbers);
        IntsToVec4(numbers, &self->mOffset);
        self->mOffset.w = 1.0f;
    }
    if (ScriptFind('z') != NULL) {
        self->mIsOnTop = ScriptNextNumber();
    }
    self->mPosition.x = position.x;
    self->mPosition.y = position.y;
    self->mPosition.z = position.z;
    self->mPosition.w = 1.0f;
    if (self->mAt != NULL) {
        self->mPosition.x = 0.0f;
        self->mPosition.y = 0.0f;
        self->mPosition.z = 0.0f;
        if (lbl_805732DC) {
            MatrixApply(&self->mMatrix, &self->mPosition, &self->mPosition);
        } else {
            MatrixApply(self->mAt, &self->mPosition, &self->mPosition);
        }
        self->mPosition.x += self->mOffset.x;
        self->mPosition.y += self->mOffset.y;
        self->mPosition.z += self->mOffset.z;
    }
    for (i = 0; i < kCorners; i++) {
        self->mCorners[i] = self->mPosition;
    }
    size = self->mSize;
    self->mCorners[0].x -= (f32)size;
    self->mCorners[0].z += (f32)size;
    self->mCorners[1].x += (f32)size;
    self->mCorners[1].z -= (f32)size;
    self->mCorners[2].x += (f32)size;
    self->mCorners[2].z += (f32)size;
    self->mCorners[3].x -= (f32)size;
    self->mCorners[3].z -= (f32)size;
    self->mCount = 10;
    self->xac_ = 1;
    return 0;
}

static s32 MosaicBoxInitAt(MosaicBox* self, s32 name, s32 map, const Matrix* at, const Vec4* offset, s32 size) {
    DrawCall* draw;

    self->mAt = at;
    self->mName = name;
    self->mMap = map;
    self->mSize = size;
    self->xa8_ = 32;
    self->xa4_ = 32;
    self->mOffset.x = offset->x;
    self->mOffset.y = offset->y;
    self->mOffset.z = offset->z;
    self->mOffset.w = 1.0f;
    draw = DrawCallNewMiddle(0xE1, 4);
    self->mDraw = draw;
    if (draw == NULL) {
        return -1;
    }
    DrawCallShow(draw);
    DrawCallSet(draw, MosaicBoxDraw, self);
    self->mDraw->mFlags &= ~kDrawCallNotIn;
    self->mIsOnTop = 0;
    self->mPosition.x = 0.0f;
    self->mPosition.y = 0.0f;
    self->mPosition.z = 0.0f;
    self->mPosition.w = 1.0f;
    if (lbl_805732DC) {
        MatrixApply(&self->mMatrix, &self->mPosition, &self->mPosition);
    } else {
        MatrixApply(self->mAt, &self->mPosition, &self->mPosition);
    }
    self->mPosition.x += self->mOffset.x;
    self->mPosition.y += self->mOffset.y;
    self->mPosition.z += self->mOffset.z;
    self->mCount = 10;
    self->xac_ = 1;
    return 0;
}

static void MosaicBoxUpdate(MosaicBox* self) {
    if (self->mAt != NULL) {
        self->mPosition.x = 0.0f;
        self->mPosition.y = 0.0f;
        self->mPosition.z = 0.0f;
        self->mPosition.w = 1.0f;
        if (lbl_805732DC) {
            MatrixApply(&self->mMatrix, &self->mPosition, &self->mPosition);
        } else {
            MatrixApply(self->mAt, &self->mPosition, &self->mPosition);
        }
        self->mPosition.x += self->mOffset.x;
        self->mPosition.y += self->mOffset.y;
        self->mPosition.z += self->mOffset.z;
    }
    if (lbl_805732DC == 0) {
        MosaicBoxLook(self);
    }
}

static s32 MosaicBoxMessage(void* actor, s32 message, s32 value) {
    MosaicBox* self = actor;

    switch (message) {
    case kMosaicMatrix:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(actor, message, value);
    }
    return 0;
}

void* NewMosaicBox(s32 name, s32 map) {
    MosaicBox* self = ActorNew(9, 0x1000, sizeof(MosaicBox), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MosaicBoxUpdate, (ActorFunc)MosaicBoxEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (MosaicBoxInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* fn_7F2D957C(s32 name, s32 map, const Matrix* at, const Vec4* offset, s32 size) {
    MosaicBox* self = ActorNew(9, 0x1000, sizeof(MosaicBox), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MosaicBoxUpdate, (ActorFunc)MosaicBoxEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (MosaicBoxInitAt(self, name, map, at, offset, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
        if (lbl_805732DC) {
            ActorSetMessage(self, MosaicBoxMessage);
        }
    }
    return self;
}

static void MosaicBoxDraw(void* data) {
    s32 row, column, count, i;
    MosaicBox* self = data;
    Camera* camera = ViewGet(0);
    Vec4 corners[kCorners];
    Matrix matrix;
    s32 uv[kCorners][2];
    s32 shiftX, shiftY;
    GXColor color = {255, 0, 0, 255};
    u8 plainSamples[12][2] = {{6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}};
    u8 plainRows[7] = {8, 8, 10, 12, 10, 8, 8};
    u8 samples[12][2] = {{0, 0}, {11, 0}, {0, 11}, {0, 0}, {11, 0}, {11, 11}, {0, 0}, {0, 11}, {11, 11}, {11, 0}, {0, 11}, {11, 11}};
    u8 rows[7] = {32, 0, 0, 0, 0, 0, 32};
    f32 projection[7];
    GXTexObj texture;
    Vec4 way;
    Vec4 at;
    s32 isNear = 0;
    s32 compare = 3;
    void* picture;
    f32 distance;
    f32 size, other;
    f32 w, x, y;
    s32 cornerX, cornerY;

    if (lbl_805732DC && fn_8004DB8C()->mGame[3] == 'J') {
        return;
    }
    if (self == NULL) {
        return;
    }
    corners[0] = self->mPosition;
    corners[1] = camera->mEye;
    PSVEC4Subtract(&corners[0], &corners[1], &way);
    distance = VecLength(&way);
    distance -= 0.2f * distance;
    if (distance < 200.0f) {
        isNear = 1;
        distance = 52.0f;
    }
    if (self->mIsOnTop) {
        compare = 7;
    }
    MTX44Transpose(&gChannels[0].mProjection, &matrix);
    GXSetProjection((f32(*)[4])&matrix, 0);
    GXGetProjectionv(projection);
    GXSetTevColorIn(0, 15, 15, 15, 8);
    GXSetTevAlphaIn(0, 7, 7, 7, 1);
    picture = fn_8004C6F0();
    fn_8004B784(4, 2);
    GXSetCopyFilter(1, samples, 1, rows);
    GXSetTexCopySrc(0, 0, kWidth, kHeight);
    GXSetTexCopyDst(kWidth / 2, kHeight / 2, kGXRgba8, 1);
    GXCopyTex(picture, 0);
    GXPixModeSync();
    GXSetCopyFilter(0, plainSamples, 1, plainRows);
    GXSetZMode(1, compare, 0);
    GXInitTexObj(&texture, picture, kWidth / 2, kHeight / 2, kGXRgba8, 0, 0, 0);
    GXLoadTexObj(&texture, 0);
    GXSetTevColor(1, color);
    MatrixApply(&gChannels[0].mWorldToScreen, &self->mPosition, &at);
    w = AbsF(at.w);
    at.x /= w;
    at.y /= w;
    x = AbsF(at.x);
    y = AbsF(at.y);
    if (!isNear) {
        if (at.z < at.w || x > 4.0f || y > 4.0f) {
            return;
        }
    }
    for (i = 0; i < kCorners; i++) {
        corners[i] = self->mPosition;
    }
    corners[0].x -= (f32)self->mSize;
    corners[0].z += (f32)self->mSize;
    corners[1].x += (f32)self->mSize;
    corners[1].z -= (f32)self->mSize;
    corners[2].x += (f32)self->mSize;
    corners[2].z += (f32)self->mSize;
    corners[3].x -= (f32)self->mSize;
    corners[3].z -= (f32)self->mSize;
    for (i = 0; i < kCorners; i++) {
        MatrixApply(&gChannels[0].mWorldToScreen, &corners[i], &corners[i]);
        w = AbsF(corners[i].w);
        corners[i].x /= w;
        corners[i].y /= w;
        corners[i].z /= w;
    }
    PSVEC4Subtract(&corners[0], &corners[1], &way);
    size = VecLength(&way);
    PSVEC4Subtract(&corners[2], &corners[3], &way);
    other = VecLength(&way);
    if (other > size) {
        size = other;
    }
    count = 10.0f * (1.0f - distance / 10000.0f);
    if (count < 2) {
        count = 2;
    }
    if (count > 10) {
        count = 10;
    }
    fn_8004DA88(&shiftX, &shiftY);
    size /= (f32)count;
    x = (f32)count / 2.0f * size;
    corners[0].x = at.x - x;
    corners[0].y = at.y - x;
    at = corners[3] = corners[2] = corners[1] = corners[0];
    cornerX = 0;
    if (shiftX >= 1) {
        cornerX = 1;
    }
    cornerY = 0;
    if (shiftY < 0) {
        cornerY = 2;
    }
    for (row = 0; row < count; row++) {
        for (column = 0; column < count; column++) {
            s32 u, v;

            corners[1].x = corners[0].x + size;
            corners[1].y = corners[0].y;
            corners[2].x = corners[0].x + size;
            corners[2].y = corners[0].y + size;
            corners[3].x = corners[0].x;
            corners[3].y = corners[0].y + size;
            u = 256.0f * corners[cornerX].x + 256.0f;
            v = 224.0f * -corners[cornerY].y + 224.0f;
            u += shiftX;
            v += shiftY;
            for (i = 0; i < kCorners; i++) {
                uv[i][0] = (u16)((u << 12) / kWidth);
                uv[i][1] = (u16)((v << 12) / kHeight);
            }
            GXBegin(kGXQuads, 3, 4);
            GXPosition3s16(distance * (corners[0].x / projection[1]), distance * (corners[0].y / projection[3]), -distance);
            GXPosition2s16(uv[0][0], uv[0][1]);
            GXPosition3s16(distance * (corners[1].x / projection[1]), distance * (corners[1].y / projection[3]), -distance);
            GXPosition2s16(uv[1][0], uv[1][1]);
            GXPosition3s16(distance * (corners[2].x / projection[1]), distance * (corners[2].y / projection[3]), -distance);
            GXPosition2s16(uv[2][0], uv[2][1]);
            GXPosition3s16(distance * (corners[3].x / projection[1]), distance * (corners[3].y / projection[3]), -distance);
            GXPosition2s16(uv[3][0], uv[3][1]);
            GXEnd();
            corners[0].x += size;
        }
        corners[0].x = at.x;
        corners[0].y += size;
    }
    GXSetZMode(1, 3, 1);
}

/* Not drawn while walls hide all of its corners */
static void MosaicBoxLook(MosaicBox* self) {
    s32 i;
    Camera* camera = ViewGet(0);

    self->mDraw->mFlags &= ~kDrawCallNotIn;
    self->mHidden = 0;
    for (i = 0; i < kCorners; i++) {
        if (fn_7F10B744(gCurrentMap, &self->mCorners[i], &camera->mEye, 4, 0x44, 0x44)) {
            self->mHidden |= 1 << i;
        }
    }
    if (self->mHidden == 0xF) {
        self->mDraw->mFlags |= kDrawCallNotIn;
    }
}
