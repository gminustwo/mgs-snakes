#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Display.h"
#include "Engine/DrawCall.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/gcn_dgd.h"
#include "Game/Body.h"
#include "Game/CodecTools.h"
#include "Game/Control.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"

/* When the codec opens, the last picture of the game closes in on Snake's head and gets darker behind the codec's screen; when it is
 * closed, the same backwards. */

enum { kWidth = 512, kHeight = 448, kFrames = 10 };

enum { kZoomGoesIn, kZoomIn, kZoomGoesOut, kZoomOut };

/* Snake's parts (guesses) */
enum { kNeck = 11, kHead = 12 };

typedef struct CodecZoom {
    Actor mActor;                   /* 0x00 */
    s32 mIsBack;                    /* 0x30 */
    s32 mState;                     /* 0x34 */
    void* mMemory;                  /* 0x38  not used */
    u8 x3c_[4];
    void* mMemory2;                 /* 0x40  not used either */
    DrawCall* mDrawCall;            /* 0x44 */
    f32 mGoalLeft, mGoalRight, mGoalTop, mGoalBottom;       /* 0x48  the part of the picture around his head, */
    f32 mLeft, mRight, mTop, mBottom;                       /* 0x58  and the one that is shown now. In pixels of 256 x 224 */
    s32 mFrame;                     /* 0x68  0: the whole picture, kFrames: at the goal */
    s32 mAtOnce;                    /* 0x6C */
    void* mPicture;                 /* 0x70 */
    GXColor mColor;                 /* 0x74 */
} CodecZoom;
CHECK_SIZEOF(CodecZoom, 0x78);

static CodecZoom* sZoom;            /* 80573278  the only one */

static s32 ZoomAlloc(CodecZoom* self) {
    if ((self->mMemory = CodecAlloc(0x1C000)) == NULL) {
        return -1;
    }
    return 0;
}

/* From the matrix's result to pixels, 0 in the middle of the screen */
#define TO_PIXELS(v)                                                   \
    v.x = (f32)gChannels[0].mWidth * (-v.x / v.w) / 2.0f;              \
    v.y = (f32)gChannels[0].mHeight * (v.y / v.w) / 2.0f;              \
    v.z = 8384512.0f * (v.z / v.w) + 8388608.0f

static void ZoomFindGoal(CodecZoom* self) {
    f32 left, right, top, bottom, width, height, size;

    if (SnakeActorPtr != NULL) {
        f32 dx, dy, neckX, headX, neckY, headY;
        Object* object = SnakeActorPtr->mObject;
        Vec4 head, neck, headAt, neckAt;

        head.x = object->mParts[kHead].mMatrix.mRow[3].x;
        head.y = object->mParts[kHead].mMatrix.mRow[3].y;
        head.z = object->mParts[kHead].mMatrix.mRow[3].z;
        head.w = object->mParts[kHead].mMatrix.mRow[3].w;
        neck.x = object->mParts[kNeck].mMatrix.mRow[3].x;
        neck.y = object->mParts[kNeck].mMatrix.mRow[3].y;
        neck.z = object->mParts[kNeck].mMatrix.mRow[3].z;
        neck.w = object->mParts[kNeck].mMatrix.mRow[3].w;
        MatrixApply(&gChannels[0].mWorldToNear, &head, &headAt);
        MatrixApply(&gChannels[0].mWorldToNear, &neck, &neckAt);
        TO_PIXELS(headAt);
        TO_PIXELS(neckAt);
        neckX = neckAt.x;
        headX = headAt.x;
        dx = neckX > headX ? neckX - headX : headX - neckX;
        neckY = neckAt.y;
        headY = headAt.y;
        dy = neckY > headY ? neckY - headY : headY - neckY;
        if (dx < 32.0f && dy < 32.0f) {
            left = headX - 32.0f;
            right = 32.0f + headX;
            top = headY - 32.0f;
            bottom = 32.0f + headY;
        } else if (dy > dx) {
            left = headX - 1.25f * dy;
            right = headX + 1.25f * dy;
            top = headY - dy;
            bottom = headY + dy;
        } else {
            left = headX - dx;
            right = headX + dx;
            top = headY - 0.75f * dx;
            bottom = headY + 0.75f * dx;
        }
    } else {
        left = -32.0f;
        top = -32.0f;
        right = 32.0f;
        bottom = 32.0f;
    }
    left += 256.0f;
    top += 224.0f;
    right += 256.0f;
    bottom += 224.0f;
    if (right < 0.0f || left >= 512.0f || bottom < 0.0f || top >= 448.0f) {
        left = 224.0f;
        right = 288.0f;
        top = 208.0f;
        bottom = 240.0f;
    }
    if ((left < 0.0f && right >= 512.0f) || (top < 0.0f && bottom >= 448.0f)) {
        left = 224.0f;
        right = 288.0f;
        top = 208.0f;
        bottom = 240.0f;
    }
    if (left < 0.0f) {
        right -= left;
        left = 0.0f;
    }
    if (top < 0.0f) {
        bottom -= top;
        top = 0.0f;
    }
    if (right >= 512.0f) {
        left -= right - 508.0f;
        right = 508.0f;
    }
    if (bottom >= 448.0f) {
        top -= bottom - 444.0f;
        bottom = 444.0f;
    }
    width = right - left;
    height = bottom - top;
    if (width < 0.0f) {
        width = -width;
    }
    if (height < 0.0f) {
        height = -height;
    }
    size = width < height ? height : width;
    if (size >= 448.0f) {
        self->mGoalLeft = 0.0f;
        self->mGoalTop = 0.0f;
        self->mGoalRight = 512.0f;
        self->mGoalBottom = 448.0f;
    } else {
        f32 ratio = 512.0f / 448.0f;
        f32 halfWidth, halfHeight;
        f32 widest = height * ratio;
        f32 x;
        s32 isNarrow = width < widest;
        f32 y;

        if (isNarrow) {
            height = width / ratio;
        }
        if (!isNarrow) {
            width = widest;
        }
        x = (left + right) / 2.0f;
        halfWidth = width / 2.0f;
        y = (top + bottom) / 2.0f;
        halfHeight = height / 2.0f;
        self->mGoalLeft = x - halfWidth;
        self->mGoalRight = x + halfWidth;
        self->mGoalTop = y - halfHeight;
        self->mGoalBottom = y + halfHeight;
    }
    self->mGoalLeft *= 0.5f;
    self->mGoalTop *= 0.5f;
    self->mGoalRight *= 0.5f;
    self->mGoalBottom *= 0.5f;
    self->mGoalLeft += 0.5f;
    self->mGoalTop += 0.5f;
    self->mGoalRight -= 0.5f;
    self->mGoalBottom -= 0.5f;
}

static void ZoomNothing(CodecZoom* self) {
}

static void ZoomDraw(CodecZoom* self);

static s32 ZoomMakeDrawCall(CodecZoom* self) {
    DrawCall* call;
    void* memory;

    self->mFrame = 0;
    self->mLeft = 0.5f;
    self->mTop = 0.5f;
    self->mRight = 255.5f;
    self->mBottom = 223.5f;
    memory = CodecAlloc(0x74);
    call = self->mDrawCall = DrawCallNew(kDrawCallAlways | kDrawCallLast, 4, 0);
    call->mFlags &= ~(kDrawCallNotIn << 4);
    DrawCallShow(call);
    DrawCallSet(call, (DrawCallFunc)ZoomDraw, self);
    self->mMemory2 = memory;
    ZoomNothing(self);
    return 0;
}

static void ZoomStart(CodecZoom* self) {
    ZoomFindGoal(self);
    ZoomMakeDrawCall(self);
}

/* A corner: its place in sixteenths of a pixel, and what is there of the picture (4096: all of it). */
#define CORNER(x, y, left, top)                                        \
    GXPosition2s16(x, y);                                              \
    GXTexCoord2s16((s32)(4096.0f * (2.0f * (left / 512.0f))), (s32)(4096.0f * (2.0f * (top / 448.0f))))

/* A DrawCallFunc */
static void ZoomDraw(CodecZoom* self) {
    if (self != NULL && self->mColor.a > 0.0) {
        GXTexObj texture;

        GXSetZMode(1, 3, 0);
        GXInitTexObj(&texture, self->mPicture, kWidth, kHeight, 4, 0, 0, 0);
        fn_7F2EAFE0();
        GXLoadTexObj(&texture, 0);
        GXSetTevColor(1, self->mColor);
        GXBegin(kGXQuads, 4, 4);
        CORNER(0, 0, self->mLeft, self->mTop);
        CORNER(kWidth * 16, 0, self->mRight, self->mTop);
        CORNER(kWidth * 16, kHeight * 16, self->mRight, self->mBottom);
        CORNER(0, kHeight * 16, self->mLeft, self->mBottom);
        GXEnd();
        GXSetZMode(1, 3, 1);
    }
}

static void ZoomUpdate(CodecZoom* self) {
    s32 frame;

    if (self->mState == kZoomIn || self->mState == kZoomOut) {
        ZoomNothing(self);
        return;
    }
    if (self->mIsBack == 0) {
        if (self->mState == kZoomGoesIn) {
            f32 red = 25.5f, green = 12.8f, alpha = 6.4f;

            self->mColor.r -= (s32)red;
            self->mColor.g -= (s32)green;
            self->mColor.b -= (s32)green;
            self->mColor.a -= (s32)alpha;
            self->mFrame++;
        }
        if (self->mFrame >= kFrames) {
            self->mColor.r = 0;
            self->mColor.a = 192;
            self->mFrame = kFrames;
            self->mState = kZoomIn;
        }
    } else {
        if (self->mState == kZoomGoesOut) {
            f32 red = 25.5f, green = 12.8f, alpha = 6.4f;

            self->mColor.r += (s32)red;
            self->mColor.g += (s32)green;
            self->mColor.b += (s32)green;
            self->mColor.a += (s32)alpha;
            self->mFrame--;
        }
        if (self->mFrame <= 0) {
            self->mColor.r = 255;
            self->mColor.g = 255;
            self->mColor.b = 255;
            self->mColor.a = 255;
            self->mFrame = 0;
            self->mState = kZoomOut;
        }
    }
    frame = self->mFrame;
    self->mLeft = self->mGoalLeft * frame / 10.0f;
    self->mTop = self->mGoalTop * frame / 10.0f;
    self->mRight = 256.0f - frame * (256.0f - self->mGoalRight) / 10.0f;
    self->mBottom = 224.0f - frame * (224.0f - self->mGoalBottom) / 10.0f;
    if (self->mLeft < 0.0f) {
        self->mLeft = 0.0f;
    }
    if (self->mLeft >= 512.0f) {
        self->mLeft = 511.0f;
    }
    if (self->mRight < 0.0f) {
        self->mRight = 0.0f;
    }
    if (self->mRight >= 512.0f) {
        self->mRight = 511.0f;
    }
    if (self->mTop < 0.0f) {
        self->mTop = 0.0f;
    }
    if (self->mTop >= 448.0f) {
        self->mTop = 447.0f;
    }
    if (self->mBottom < 0.0f) {
        self->mBottom = 0.0f;
    }
    if (self->mBottom >= 448.0f) {
        self->mBottom = 447.0f;
    }
    ZoomNothing(self);
}

static void ZoomEnd(CodecZoom* self) {
    if (self == sZoom) {
        sZoom = NULL;
    }
    DrawCallHide(self->mDrawCall);
    DrawCallFree(self->mDrawCall);
    CodecFreeLater(self->mMemory2);
    CodecFreeLater(self->mMemory);
    fn_8004B850(4, 0);
}

static s32 ZoomMessage(CodecZoom* self, s32 message, s32 value) {
    return ActorDefaultMessage(self, message, value);
}


static s32 ZoomInit(CodecZoom* self, s32 isBack, s32 atOnce) {
    GXColor white = {255, 255, 255, 255};

    self->mAtOnce = atOnce;
    self->mIsBack = isBack;
    ZoomAlloc(self);
    ZoomStart(self);
    if (isBack == 0) {
        self->mFrame = 0;
        if (atOnce != 0) {
            self->mFrame = kFrames;
        }
        self->mState = kZoomGoesIn;
    } else {
        self->mFrame = kFrames;
        self->mState = kZoomGoesOut;
    }
    ActorSetMessage(self, (ActorMessageFunc)ZoomMessage);
    fn_8004B7D8(4, 6);
    fn_8004B850(4, 1);
    self->mPicture = fn_8004C8F0();
    self->mColor = white;
    return 0;
}

CodecZoom* NewCodecZoom(s32 isBack, s32 atOnce) {
    CodecZoom* self = CodecActorNew(1, sizeof(CodecZoom), 0xF0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)ZoomUpdate, (ActorFunc)ZoomEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (ZoomInit(self, isBack, atOnce) != 0) {
        ActorEnd(self);
        return NULL;
    }
    if (sZoom != NULL) {
        ActorEnd(sZoom);
    }
    sZoom = self;
    return self;
}

s32 CodecZoomBack(CodecZoom* self, s32 atOnce) {
    if (self == NULL) {
        self = sZoom;
    }
    if (self == NULL) {
        return -1;
    }
    self->mIsBack = 1;
    self->mState = kZoomGoesOut;
    self->mFrame = kFrames + 2;
    if (atOnce != 0) {
        self->mFrame = 0;
    }
    return 0;
}

s32 CodecZoomIsIn(void) {
    if (sZoom == NULL) {
        return 1;
    }
    return sZoom->mState == kZoomIn;
}

s32 CodecZoomIsOut(void) {
    if (sZoom == NULL) {
        return 1;
    }
    return sZoom->mState == kZoomOut;
}
