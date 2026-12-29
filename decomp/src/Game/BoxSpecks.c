#include "Engine/Actor.h"
#include "Engine/Object.h"
#include "Engine/Prim.h"
#include "Game/BoxSpecks.h"
#include "Game/Status.h"
#include "Game/WhiteFlash.h"

/* Small specks that dance in a box around something: made for the cardboard box that Snake wears. */

enum { kSpecks = 32, kSpeckRows = 2, kSpeckSize = 80, kNotShown = 0x3000 };

typedef struct BoxSpecks {
    Actor mActor;                   /* 0x00 */
    u8 x30_[8];
    s32* mFlags;                    /* 0x38  of somebody else; 2: not shown */
    s32 mMode;                      /* 0x3C  0: not with Snake's status bit 51, 1: only with it */
    Matrix* mPlace;                 /* 0x40 */
    Vec4 mBox;                      /* 0x44  from the middle to the sides; w: how far z is moved */
    Prim* mPrim;                    /* 0x54 */
} BoxSpecks;
CHECK_SIZEOF(BoxSpecks, 0x58);


static void BoxSpecksUpdate(BoxSpecks* self) {
    s32 row, i;
    Vec4* point;

    if (lbl_80575D60 || *self->mFlags & 2
        || self->mMode == 0 && SnakeStatus(0x8000000000000LL, 0)
        || self->mMode == 1 && !SnakeStatus(0x8000000000000LL, 0)
        || SnakeStatus(1, 0)) {
        self->mPrim->mHidden |= kNotShown;
        return;
    }
    self->mPrim->mHidden &= ~kNotShown;
    self->mPrim->mBuffer ^= 1;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    for (row = 0; row < kSpeckRows; row++) {
        for (i = 0; i < kSpecks; i++) {
            point->x = self->mBox.x * RandomBothWays();
            point->y = self->mBox.y + 100.0f * Random01();
            point->z = self->mBox.z * RandomBothWays() - self->mBox.w;
            point++;
        }
    }
}

static void BoxSpecksEnd(BoxSpecks* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void BoxSpecksMakeSprites(Prim* prim, Texture* texture) {
    PrimSprite* sprite0;
    PrimSprite* sprite1;
    s32 row, i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    sprite0 = prim->mVertices[0];
    sprite1 = prim->mVertices[1];
    for (row = 0; row < kSpeckRows; row++) {
        for (i = 0; i < kSpecks; i++) {
            sprite0->u0 = sprite1->u0 = 0;
            sprite0->v0 = sprite1->v0 = 0;
            sprite0->u1 = sprite1->u1 = 0x1000;
            sprite0->v1 = sprite1->v1 = 0x1000;
            sprite0->mWidth = sprite1->mWidth = kSpeckSize;
            sprite0->mHeight = sprite1->mHeight = kSpeckSize;
            sprite0->r = sprite1->r = 80;
            sprite0->g = sprite1->g = 80;
            sprite0->b = sprite1->b = 80;
            sprite0->a = sprite1->a = 50;
            sprite1++;
            sprite0++;
        }
    }
}

static s32 BoxSpecksInit(BoxSpecks* self) {
    Texture* texture;
    Prim* prim;

    texture = TextureFind(0x75FFA1);
    prim = self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSprites, kSpeckRows, kSpecks, 0);
    if (prim == NULL) {
        return -1;
    }
    BoxSpecksMakeSprites(prim, texture);
    prim->mHidden &= ~kNotShown;
    prim->mParent = self->mPlace;
    return 0;
}

void* NewBoxSpecks(Matrix* place, s32* flags, s32 mode, f32 width, f32 height, f32 depth, f32 back) {
    BoxSpecks* self = ActorNew(9, kActorNoLowMemory, sizeof(BoxSpecks), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BoxSpecksUpdate, (ActorFunc)BoxSpecksEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPlace = place;
        self->mBox.x = 80.0f + 0.5f * width;
        self->mBox.y = 200.0f + 0.5f * depth;
        self->mBox.z = 80.0f + 0.5f * height;
        self->mBox.w = back;
        self->mFlags = flags;
        self->mMode = mode;
        if (BoxSpecksInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
