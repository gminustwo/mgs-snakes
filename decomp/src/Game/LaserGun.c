#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Camera.h"
#include "Game/CameraWork.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/GunShots.h"
#include "Game/LaserGun.h"
#include "Game/Target.h"
#include "Game/Walls.h"
#include "Runtime/String.h"

/* A gun that somebody holds, with a laser sight: a red line up to the first wall or to whom it meets, and a dot there. A message to its
 * name makes it flash as it shoots. */

struct LaserGun {
    ActorListEnd mActor;            /* 0x000 */
    Object* mObject;                /* 0x020  mBody's */
    u8 x24_[0xC];
    Control mControl;               /* 0x030 */
    u8 x110_[0xB0];
    Body mBody;                     /* 0x1C0 */
    Matrix* mMuzzle;                /* 0x1EC  what the gun goes with: a part of its owner's */
    Matrix* mMuzzleToo;             /* 0x1F0  the same */
    Matrix* x1f4_;                  /* 0x1F4  two more parts */
    Matrix* x1f8_;
    Prim* mLine;                    /* 0x1FC */
    Prim* mDot;                     /* 0x200 */
    Vec4 mFrom;                     /* 0x204 */
    Vec4 mTo;                       /* 0x214 */
    Texture* mTexture;              /* 0x224  the line's */
    u8 x228_[8];
    Target mTarget;                 /* 0x230  the line again: whom it meets shortens it */
    s32 mSpeed;                     /* 0x2F0  1 or -1 (0): which way the picture runs along the line */
    s32 x2f4_;
    Matrix mMatrix;                 /* 0x2F8  its place, seen from mMuzzle */
    s32 x338_;
    s32 x33c_;
    s32 mModel;                     /* 0x340 */
    u8 x344_[8];
    f32 mShift;                     /* 0x34C  of the picture, 0 to 1 */
    f32 mLength;                    /* 0x350  0: too short to be seen */
    u8 x354_[0xC];
};
CHECK_OFFSETOF(LaserGun, mTarget, 0x230);
CHECK_OFFSETOF(LaserGun, mLength, 0x350);
CHECK_SIZEOF(LaserGun, 0x360);

enum { kLaserHidden = 0x3000 };     /* Prim.mFlags: kPrimHidden for both channels */

extern s32 lbl_80558E78;            /* which of two flashes it has */


static Vec4 sFlashAt = {-24.0f, -296.50183f, 75.0f, 1.0f};
static Vec4 sMuzzle = {20.0f, -538.0f, 57.0f, 0.0f};

static s32 LaserGunMakeLine(LaserGun* self);
static s32 LaserGunMakeDot(LaserGun* self);
static void LaserGunLook(LaserGun* self, Vec4* from, Vec4* to);
static void LaserGunMovePicture(LaserGun* self);
static void LaserGunPlace(LaserGun* self, Vec4* from, Vec4* to, s32 isBig);
static void LaserGunHit(Target* attack, Target* target, void* data);

static void LaserGunMessages(LaserGun* self) {
    Matrix matrix;
    Message* message;
    Vec4* at;
    s32 count;

    count = MessagesFor(0x1CEC7, &message);
    at = &matrix.mRow[3];
    while (count-- > 0) {
        switch (message->mWords[0]) {
        case 0:
            matrix = kIdentity;
            MatrixApply(self->mMuzzle, &sFlashAt, at);
            if (lbl_80558E78) {
                fn_7F260828(self->mMuzzle, 0);
            } else {
                fn_7F266168(self->mMuzzle, 0);
            }
            break;
        }
        message++;
    }
}

static void LaserGunEnd(LaserGun* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    PrimDelete(self->mLine);
    PrimDelete(self->mDot);
}

static void LaserGunUpdate(LaserGun* self) {
    Matrix matrix;
    Vec4 offset;
    Vec4 back, from, ahead;
    Vec4 place;
    Vec4 seenBack, seenFrom, seenAhead;
    Vec4 unused;                    /* the game makes this copy, too, and nobody reads it */
    s32 count;
    ObjectPart* part;
    Matrix* at;

    LaserGunMessages(self);
    PSMTX44Concat(&self->mMatrix, self->mMuzzle, &self->mObject->mMatrix);
    part = self->mObject->mParts;
    count = self->mObject->mModel->mSkeleton;
    while (--count >= 0) {
        part->mMatrix = self->mObject->mMatrix;
        offset.x = part->mModel->x20_.x;
        offset.y = part->mModel->x20_.y;
        offset.z = part->mModel->x20_.z;
        offset.w = 0.0f;
        MatrixApply(&self->mObject->mMatrix, &offset, &offset);
        PSVEC4Add(&part->mMatrix.mRow[3], &offset, &part->mMatrix.mRow[3]);
        part++;
    }
    fn_7F04291C(&self->mBody);
    from = sMuzzle;
    back = sMuzzle;
    back.y += 620.0f;
    ahead = sMuzzle;
    ahead.y -= 79900.0f;
    at = self->mBody.mObject->mParent;
    unused = sMuzzle;
    PSMTX44Copy(at, &matrix);
    MatrixGetPlace(at, &place);
    TransformSet(&matrix);
    self->mLine->mFlags |= kLaserHidden;
    self->mDot->mFlags |= kLaserHidden;
    self->mLine->mBuffer ^= 1;
    self->mDot->mBuffer ^= 1;
    TransformPoints(&from, &seenFrom, 1);
    TransformPoints(&back, &seenBack, 1);
    TransformPoints(&ahead, &seenAhead, 1);
    LaserGunLook(self, &seenBack, &seenAhead);
    self->mFrom = seenFrom;
    self->mLine->mFlags &= ~kPrimHidden;
    self->mDot->mFlags &= ~kPrimHidden;
    LaserGunPlace(self, &seenFrom, &seenAhead, 0);
    LaserGunMovePicture(self);
    TargetSetLine(&self->mTarget, &seenBack, &self->mTo, gTextureSet);
    self->mTarget.mFlags = 0x5050010;
    TargetAdd(&self->mTarget);
}

static void LaserGunMakeTarget(LaserGun* self) {
    Target* target = &self->mTarget;

    TargetInit(target, 0x5050010, 0, 1, &lbl_7F493220, &lbl_7F493220);
    TargetSetKind(target, 0x40000000000ULL);
    TargetSetFunc(target, LaserGunHit, self);
}

static s32 LaserGunInit(LaserGun* self, Matrix* muzzle, Matrix* r5, Matrix* r6, s32 r7, s32 r8, s32 r9, s32 model) {
    Body* body = &self->mBody;

    fn_7F04272C(body, model, 0x22);
    self->mObject = body->mObject;
    fn_7F022FB4(&self->mControl, 0, 0, 0);
    fn_7F042B6C(body, &self->mControl.mStep);
    fn_7F042C94(body, 0, 1, 0, 0xFFFFF, 0);
    fn_7F023E5C(&self->mControl, body);
    self->mSpeed = 1;
    self->mTexture = TextureFind(0x67A570);
    LaserGunMakeLine(self);
    LaserGunMakeDot(self);
    LaserGunMakeTarget(self);
    self->x1f8_ = muzzle;
    self->mMuzzleToo = r5;
    self->x1f4_ = r6;
    self->x2f4_ = r7;
    self->x338_ = r8;
    self->x33c_ = r9;
    self->mMatrix = kIdentity;
    self->mMuzzle = r5;
    self->mModel = model;
    return 0;
}

LaserGun* NewLaserGun(Matrix* r3, Matrix* muzzle, Matrix* r5, s32 r6, s32 r7, s32 r8, s32 model) {
    LaserGun* self = ActorNew(6, 0x2000, sizeof(LaserGun), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LaserGunUpdate, (ActorFunc)LaserGunEnd);
        if (LaserGunInit(self, r3, muzzle, r5, r6, r7, r8, model) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

static s32 LaserGunMakeLine(LaserGun* self) {
    Prim* prim;
    PrimVertex* vertices;
    s32 i;

    prim = self->mLine = PrimNew(0x130001, 1, 2, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, self->mTexture);
    prim->mAlpha = 0x48;
    vertices = prim->mVertices[0];
    for (i = 0; i < 2; i++) {
        if (i == 0) {
            vertices[i].u = 0;
            vertices[i].v = 0;
        } else {
            vertices[i].u = 0x1000;
            vertices[i].v = 0;
        }
        vertices[i].r = 0x80;
        vertices[i].g = 0x20;
        vertices[i].b = 0x20;
        vertices[i].a = 0x40;
        vertices[i].q = 0x1000;
        if (i == 0) {
            vertices[i].mFlags = 0x8FFF;
        } else {
            vertices[i].mFlags = 0xFFF;
        }
    }
    memcpy(prim->mVertices[1], prim->mVertices[0], 2 * sizeof(PrimVertex));
    PSMTX44Copy(&kIdentityMatrix, &prim->mMatrix);
    prim->mFlags |= kLaserHidden;
    self->mShift = 0.0f;
    self->mSpeed = 1;
    return 0;
}

static s32 LaserGunMakeDot(LaserGun* self) {
    Prim* prim;
    Texture* texture;
    PrimSprite* sprite;
    s32 i, k;

    texture = TextureFind(0x6676D0);
    prim = self->mDot = PrimNew(0xE0004, 2, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    sprite = prim->mVertices[0];
    for (i = 0; i < 2; i++) {
        for (k = 0; k < 1; k++) {        /* the points of a piece */
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->r = 0x80;
            sprite->g = 0x40;
            sprite->b = 0x40;
            sprite->a = 0x80;
            sprite++;
        }
    }
    memcpy(prim->mVertices[1], prim->mVertices[0], 2 * sizeof(PrimSprite));
    PSMTX44Copy(&kIdentityMatrix, &prim->mMatrix);
    prim->mFlags |= kLaserHidden;
    return 0;
}

static void LaserGunLook(LaserGun* self, Vec4* from, Vec4* to) {
    Vec4 way;
    Prim* dot = self->mDot;
    PrimPiece* piece = dot->mPieces[dot->mBuffer];

    if (fn_7F10B744(self->mControl.mMap, from, to, 0xF, 0x44, 0x44)) {
        fn_7F10B7A4(&way);
        fn_7F10B7C4(&self->mTo);
        piece[1].mFlags &= ~kPrimHidden;
    } else {
        PSVEC4Subtract(to, from, &way);
        self->mTo = *to;
        piece[1].mFlags |= kPrimHidden;
    }
    self->mLength = VecLength(&way);
    if (self->mLength < 610.0f) {
        self->mLength = 0.0f;
    }
}

static void LaserGunMovePicture(LaserGun* self) {
    PrimVertex* vertices = self->mLine->mVertices[self->mLine->mBuffer];
    f32 shift = 4096.0f * self->mShift;

    vertices[0].v = shift;
    vertices[1].v = shift;
    self->mShift += 0.00390625f * self->mSpeed;
    if (self->mShift >= 1.0f) {
        self->mShift = 0.0f;
        self->mSpeed = rand() % 2 + 1;
    }
}

/* isBig: the dot, seen through Snake's eyes */
static void LaserGunPlace(LaserGun* self, Vec4* from, Vec4* to, s32 isBig) {
    Vec4 end;
    Vec4 way;
    Vec4* points;
    PrimSprite* sprites;

    if (self->mLength == 0.0f) {
        self->mLine->mFlags |= kLaserHidden;
        self->mDot->mFlags |= kLaserHidden;
        return;
    }
    PSVEC4Subtract(&self->mTo, from, &way);
    if (VecLength(&way) > 5.0f) {
        VecSetLength(&way, &way, 0.0f, VecLength(&way) - 5.0f);
    }
    PSVEC4Add(from, &way, &end);
    points = self->mLine->mPoints[self->mLine->mBuffer];
    points[0] = *from;
    points[1] = end;
    points = self->mDot->mPoints[self->mDot->mBuffer];
    sprites = self->mDot->mVertices[self->mDot->mBuffer];
    points[0] = *from;
    points[1] = end;
    sprites[0].mWidth = sprites[0].mHeight = 4;
    sprites[1].mWidth = sprites[1].mHeight = 4.0f + self->mLength / (isBig ? 50.0f : 800.0f);
}

static void LaserGunHit(Target* attack, Target* target, void* data) {
    Vec4 way;
    Vec4 middle;
    LaserGun* self = data;
    s32 isBig = 0;

    TargetMiddle(&middle, target);
    if (fn_7F10B744(gShownGrounds, &attack->x80_, &middle, 0xF, 0x44, 0x44)) {
        TargetForgetKind(attack, target);
        return;
    }
    PSVEC4Subtract(&attack->x80_, &attack->mPosition, &way);
    self->mLength = VecLength(&way);
    self->mTo = attack->x80_;
    if (self->mLength < 610.0f) {
        self->mLine->mFlags |= kLaserHidden;
        self->mDot->mFlags |= kLaserHidden;
        return;
    }
    self->mDot->mFlags &= ~kPrimHidden;
    if (FirstPersonFlag[0] == 1 && !(gCameraWork->mViews[0].mFlags & kViewBlends)) {
        isBig = 1;
        if (target != lbl_80580B44) {
            isBig = 0;
        }
    }
    LaserGunPlace(self, &self->mFrom, &attack->mOffset, isBig);
}

void LaserGunShow(LaserGun* self, s32 on) {
    if (on) {
        self->mDot->mFlags &= ~kPrimHidden;
        self->mLine->mFlags &= ~kPrimHidden;
    } else {
        self->mLine->mFlags |= kLaserHidden;
        self->mDot->mFlags |= kLaserHidden;
    }
}

void LaserGunAttach(LaserGun* self, Body* owner) {
    fn_7F042B74(&self->mBody, owner, 6);
}
