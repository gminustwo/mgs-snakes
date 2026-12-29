#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/Matrix.h"
#include "Engine/Channel.h"
#include "Engine/Message.h"
#include "Engine/ObjectDraw.h"
#include "Game/BlurPlane.h"
#include "Sdk/GXVert.h"

/* Blurs what is far away: a soft copy of the picture is drawn into it at some distance from the camera. Messages move that. */

enum { kWidth = 512, kHeight = 448 };

enum {                              /* the messages */
    kBlurHide = 0, kBlurShow = 1, kBlurMove = 2, kBlurNothing = 3,
    kBlurTimeIn1000 = 0x80          /* added: its time is in thousandths of a second */
};

typedef struct BlurPlane {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    s32 mMap;                       /* 0x34 */
    s32 mIsHidden;                  /* 0x38 */
    s32 x3c_;                       /* 0x3C  2 */
    f32 mDistance;                  /* 0x40  the picture is drawn there */
    f32 mOther;                     /* 0x44  the same number again in the message */
    f32 mDistanceNow;               /* 0x48  these two follow, though nobody looks at them */
    f32 mOtherNow;                  /* 0x4C */
    s32 mTime;                      /* 0x50  5 less every frame */
    s32 mStays;                     /* 0x54  a guess: they don't follow */
    DrawCall* mDraw;                /* 0x58 */
    GXColor mColor;                 /* 0x5C  white, alpha: how strong it is */
} BlurPlane;
CHECK_SIZEOF(BlurPlane, 0x60);

static void BlurPlaneDraw(void* data);

static f32 BlurDistance(f32 distance) {
    return distance;
}

static void BlurPlaneUpdate(BlurPlane* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    if (count == 0) {
        if (self->mIsHidden) {
            ActorWait(self, self->mName);
            return;
        }
    } else {
        while (count > 0) {
            switch (message->mWords[0]) {
            case kBlurHide:
                self->mIsHidden = 1;
                break;
            case kBlurShow:
                self->mIsHidden = 0;
                break;
            case kBlurMove:
            case kBlurMove | kBlurTimeIn1000:
                self->mTime = message->mWords[1];
                self->mStays = message->mWords[2];
                self->mDistance = BlurDistance(message->mWords[3]);
                self->mOther = BlurDistance(message->mWords[4]);
                self->mIsHidden = 0;
                self->mColor.a = message->mWords[5];
                if (message->mWords[0] >= kBlurTimeIn1000) {
                    self->mTime = message->mWords[1] * 300 / 1000;
                }
                break;
            case kBlurNothing:
                break;
            }
            message++;
            count--;
        }
    }
    if (self->mTime > 0) {
        switch (self->mStays) {
        case 0: {
            f32 part = 5.0f / self->mTime;

            self->mDistanceNow += part * (self->mDistance - self->mDistanceNow);
            self->mOtherNow += part * (self->mOther - self->mOtherNow);
            break;
        }
        }
        self->mTime -= 5;
        if (self->mTime < 0) {
            self->mTime = 0;
        }
    } else {
        self->mDistanceNow = self->mDistance;
        self->mOtherNow = self->mOther;
    }
    if (self->mIsHidden) {
        self->mDraw->mFlags |= kDrawCallNotIn;
    } else {
        self->mDraw->mFlags &= ~kDrawCallNotIn;
    }
}

static void BlurPlaneEnd(BlurPlane* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
}

static s32 BlurPlaneShow(BlurPlane* self, s32 name, s32 map) {
    DrawCall* draw;

    self->mName = name;
    self->mMap = map;
    self->mTime = 0;
    self->mStays = 0;
    self->mDistanceNow = self->mDistance;
    self->mOtherNow = self->mOther;
    draw = DrawCallNewMiddle(0xE1, 4);
    self->mDraw = draw;
    if (draw == NULL) {
        return -1;
    }
    DrawCallShow(draw);
    DrawCallSet(draw, BlurPlaneDraw, self);
    if (self->mIsHidden) {
        self->mDraw->mFlags |= kDrawCallNotIn;
    } else {
        self->mDraw->mFlags &= ~kDrawCallNotIn;
    }
    self->mColor.r = 255;
    self->mColor.g = 255;
    self->mColor.b = 255;
    self->mColor.a = 180;
    return 0;
}

static s32 BlurPlaneInit(BlurPlane* self, s32 name, s32 x3c, s32 distance, s32 other) {
    self->mIsHidden = 0;
    self->x3c_ = x3c;
    self->mDistance = BlurDistance(distance);
    self->mOther = BlurDistance(other);
    return BlurPlaneShow(self, name, gCurrentMap);
}

void* fn_7F2D7E0C(s32 name, s32 x3c, s32 distance, s32 other) {
    BlurPlane* self = ActorNew(8, 0x2000, sizeof(BlurPlane), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BlurPlaneUpdate, (ActorFunc)BlurPlaneEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BlurPlaneInit(self, name, x3c, distance, other) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

static void BlurPlaneDraw(void* data) {
    BlurPlane* self = data;
    Matrix matrix;
    u8 plainSamples[12][2] = {{6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}};
    u8 plainRows[7] = {8, 8, 10, 12, 10, 8, 8};
    u8 samples[12][2] = {{0, 0}, {11, 0}, {0, 11}, {0, 0}, {11, 0}, {11, 11}, {0, 0}, {0, 11}, {11, 11}, {11, 0}, {0, 11}, {11, 11}};
    u8 rows[7] = {32, 0, 0, 0, 0, 0, 32};
    f32 projection[7];
    GXTexObj texture;
    void* picture;
    f32 distance;

    if (self != NULL) {
        GXSetDither(1);
        MTX44Transpose(&gChannels[0].mProjection, &matrix);
        GXSetProjection((f32(*)[4])&matrix, 0);
        GXGetProjectionv(projection);
        GXSetTevAlphaIn(0, 7, 7, 7, 1);
        GXSetTevColorIn(0, 15, 15, 15, 8);
        picture = fn_8004C6F0();
        fn_8004B784(4, 2);
        GXSetCopyFilter(1, samples, 1, rows);
        GXSetTexCopySrc(0, 0, kWidth, kHeight);
        GXSetTexCopyDst(kWidth / 2, kHeight / 2, kGXRgba8, 1);
        GXCopyTex(picture, 0);
        GXPixModeSync();
        GXSetCopyFilter(0, plainSamples, 1, plainRows);
        GXSetZMode(1, 7, 0);
        GXInitTexObj(&texture, picture, kWidth / 2, kHeight / 2, kGXRgba8, 0, 0, 0);
        GXLoadTexObj(&texture, 0);
        GXSetTevColor(1, self->mColor);
        distance = self->mDistance;
        fn_8004D870();
        GXBegin(kGXQuads, 3, 4);
        GXPosition3s16(1.0f / projection[1] * distance, 1.0f / projection[3] * distance, -distance);
        GXPosition2s16(0x1000, 0);
        GXPosition3s16(-1.0f / projection[1] * distance, 1.0f / projection[3] * distance, -distance);
        GXPosition2s16(0, 0);
        GXPosition3s16(-1.0f / projection[1] * distance, -1.0f / projection[3] * distance, -distance);
        GXPosition2s16(0, 0x1000);
        GXPosition3s16(1.0f / projection[1] * distance, -1.0f / projection[3] * distance, -distance);
        GXPosition2s16(0x1000, 0x1000);
        GXEnd();
        fn_8004D990();
        GXSetZMode(1, 3, 1);
    }
}
