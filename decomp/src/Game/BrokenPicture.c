#include "Engine/Actor.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/NameHash.h"
#include "Engine/Object.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Game/Effects.h"
#include "Sdk/GXVert.h"

/* The picture on the screen as if behind broken glass: it is drawn again on the pieces of a model, "brk_scr07_full", each moved a little by its
   normal. */

typedef struct BrokenPicture {
    Actor mActor;                   /* 0x00 */
    Object* mObject;                /* 0x30  only made and freed */
    DisplayLists mLists;            /* 0x34 */
    s32 x50_;                       /* 0x50  the parameters, not used */
    s32 x54_;                       /* 0x54 */
    u8 x58_[8];
    Model* mModel;                  /* 0x60 */
    u8 x64_[0x1C];
    DrawCall* mDraw;                /* 0x80 */
    u8 x84_[4];
} BrokenPicture;
CHECK_SIZEOF(BrokenPicture, 0x88);

enum { kWidth = 512, kHeight = 448, kEdge = 8 };        /* kEdge: sixteenths of a pixel */

static BrokenPicture* sPicture;     /* 8057F6E8 */

static void BrokenPictureMakeLists(BrokenPicture* self) {
    Model* model = self->mModel;
    ModelPart* part = model->mLevel->mParts;
    s32 mesh, strip, i;

    for (mesh = 0; mesh < part->mMeshCount; mesh++) {
        for (strip = 0; strip < part->mMeshes[mesh].mStripCount; strip++) {
            GXBegin(kGXTriangleStrip, 4, part->mMeshes[mesh].mStrips[strip].mPointCount);
            for (i = 0; i < part->mMeshes[mesh].mStrips[strip].mPointCount; i++) {
                s32 position = part->mMeshes[mesh].mStrips[strip].x0_[i];
                s32 normal = part->mMeshes[mesh].mStrips[strip].x8_[i];
                s16* at = (s16*)model->mPositions + 3 * position;
                u8* shift = (u8*)model->mNormals + 3 * normal;
                s32 x = at[0];
                s32 y = at[1];
                u32 shiftX = shift[0];
                u32 shiftY = shift[1];
                s32 atX = (x + 2560) * 16 / 10;
                s32 atY = (y * 2 + 2240) * 16 / 10;
                s32 u = 16.0f * (256.0f + x / 10.0f) + (s32)(256.0f * (shiftX / 256.0f));
                s32 v = 16.0f * (224.0f + (y * 2) / 10.0f) + (s32)(256.0f * (shiftY / 256.0f));

                if (u > kWidth * 16 - kEdge) {
                    u = kWidth * 16 - kEdge;
                }
                if (v > kHeight * 16 - kEdge) {
                    v = kHeight * 16 - kEdge;
                }
                if (u < kEdge) {
                    u = kEdge;
                }
                if (v < kEdge) {
                    v = kEdge;
                }
                u = (s16)(u * 4096 / (kWidth * 16));
                v = (s16)(v * 4096 / (kHeight * 16));
                GXPosition2s16(atX, atY);
                GXTexCoord2s16(u, v);
            }
            GXEnd();
        }
    }
}

static void BrokenPictureUpdate(BrokenPicture* self) {
}

static void BrokenPictureEnd(BrokenPicture* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
        fn_7F2EA3DC(&self->mLists);
    }
    if (self->mObject != NULL) {
        ObjectFree(self->mObject);
    }
    sPicture = NULL;
}

/* A DrawCallFunc. */
static void BrokenPictureDraw(void* data) {
    BrokenPicture* self = data;
    GXTexObj texture;
    u8* picture;

    if (self == NULL) {
        return;
    }
    GXSetBlendMode(2, 1, 0, 3);
    GXSetZMode(1, 3, 0);
    GXSetTexCopySrc(0, 0, kWidth, kHeight);
    picture = fn_8004C3D0();
    if (picture != NULL) {
        fn_8004B588(4, 1);
        GXSetTexCopyDst(kWidth, kHeight, kGXRgba8, 0);
        GXInitTexObj(&texture, picture, kWidth, kHeight, kGXRgba8, 0, 0, 0);
    } else {
        picture = fn_8004C6F0();
        fn_8004B784(4, 0);
        GXSetTexCopyDst(kWidth, kHeight, 4, 0);
        GXInitTexObj(&texture, picture, kWidth, kHeight, 4, 0, 0, 0);
    }
    GXCopyTex(picture, 0);
    GXInitTexObjLOD(&texture, 1, 1, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    GXPixModeSync();
    GXLoadTexObj(&texture, 0);
    fn_8004D870();
    fn_7F2EA6CC(&self->mLists);
    fn_8004D990();
}

static s32 BrokenPictureInit(BrokenPicture* self, s32 x54, s32 x50) {
    Model* model;
    DrawCall* draw;
    DisplayLists* before;

    self->x54_ = x54;
    self->x50_ = x50;
    model = self->mModel = ResourceGet(ResourceId(NameHash("brk_scr07_full"), 'k'));
    if (model == NULL) {
        return -1;
    }
    self->mObject = ObjectNew(model, 0x19, 0);
    if (self->mObject == NULL) {
        return -1;
    }
    draw = DrawCallNew(kDrawCallWorld, 4, 128);
    self->mDraw = draw;
    if (draw == NULL) {
        return -1;
    }
    DrawCallShow(draw);
    fn_7F2EA328(&self->mLists, 264);
    DrawCallSet(draw, BrokenPictureDraw, self);
    fn_7F2EA428(&self->mLists);
    before = fn_7F2EA4A0(&self->mLists);
    {
        GXColor color = {255, 255, 255, 255};

        GXSetTevColor(1, color);
    }
    BrokenPictureMakeLists(self);
    fn_7F2EA688(&self->mLists, before);
    return 0;
}

void* fn_7F21E1A0(s32 r3, s32 r4) {
    BrokenPicture* self;

    if (r3 < 0) {
        if (sPicture != NULL) {
            ActorEnd(sPicture);
        }
        sPicture = NULL;
        return NULL;
    }
    if (sPicture != NULL) {
        return NULL;
    }
    self = ActorNew(10, 0x2000, sizeof(BrokenPicture), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BrokenPictureUpdate, (ActorFunc)BrokenPictureEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BrokenPictureInit(self, r3, r4) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sPicture = self;
    }
    return self;
}
