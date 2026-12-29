#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/gcn_dgd.h"
#include "Game/MantisBoss.h"
#include "Game/Monitor.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"

/* What a bad monitor adds to its picture: every fourth line dark, a line that runs down and a broad band behind it. */

typedef struct MonitorLines {
    Actor mActor;                   /* 0x00 */
    DrawCall* mDraw;                /* 0x30 */
    MantisPicture* mLine;           /* 0x34 */
    MantisPicture* mBand;           /* 0x38 */
    s32 mAlpha;                     /* 0x3C */
    s32 mIsOn;                      /* 0x40 */
} MonitorLines;
CHECK_SIZEOF(MonitorLines, 0x44);

enum { kPictureHidden = 0x8000 };

/* pixels to sixteenths of them */
#define SCREEN_Y(y) ((y) * (448 * 16) / 448)

static void MonitorLinesDraw(void* data) {
    MonitorLines* self = data;
    s32 i, y;

    GXSetZMode(1, 3, 0);
    fn_7F2EA944();
    GXSetTevColor(1, (GXColor){0, 0, 0, self->mAlpha});
    y = 0;
    GXBegin(kGXLines, 4, 224);
    for (i = 0; i < 112; i++, y += 4) {
        GXPosition2s16(0, SCREEN_Y((s16)y));
        GXTexCoord2u16(0, 0);
        GXPosition2s16(512 * 16, SCREEN_Y((s16)y));
        GXTexCoord2u16(0, 0);
    }
    GXEnd();
    GXSetZMode(1, 3, 1);
}

static s32 MonitorLinesMessage(void* actor, s32 message, s32 value) {
    MonitorLines* self = actor;

    switch (message) {
    case 0:
        self->mDraw->mFlags &= ~kDrawCallNotIn;
        break;
    case 1:
        self->mDraw->mFlags |= kDrawCallNotIn;
        break;
    case 2:
        self->mIsOn = ((s32*)value)[1];
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static f32 sLineY;
static f32 sBandY = -64.0f;

static void MonitorLinesUpdate(void* actor) {
    MonitorLines* self = actor;
    Pair from, to;
    Pair at;

    if (gPause == 0 && self->mIsOn) {
        if (sLineY >= 0.0f && sLineY < 448.0f) {
            from.x = 0.0f;
            from.y = sLineY;
            to.x = 512.0f;
            to.y = sLineY;
            fn_7F2E1B1C(self->mLine, &from, &to);
            sLineY += 1.5;
        } else {
            sLineY = 0.0f;
        }
        if (sBandY >= -64.0f && sBandY < 448.0f) {
            at.x = 0.0f;
            at.y = sBandY;
            fn_7F2E1CD4(self->mBand, &at);
            sBandY += 1.0;
        } else {
            sBandY = -64.0f;
        }
    }
    if (self->mDraw->mFlags & kDrawCallNotIn) {
        self->mLine->mFlags |= kPictureHidden;
        self->mBand->mFlags |= kPictureHidden;
    } else if (!self->mIsOn) {
        self->mLine->mFlags |= kPictureHidden;
        self->mBand->mFlags |= kPictureHidden;
    } else {
        self->mLine->mFlags &= ~kPictureHidden;
        self->mBand->mFlags &= ~kPictureHidden;
    }
}

static void MonitorLinesEnd(void* actor) {
    MonitorLines* self = actor;

    if (self->mLine != NULL) {
        fn_7F2E18D4(self->mLine);
    }
    if (self->mBand != NULL) {
        fn_7F2E18D4(self->mBand);
    }
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
}

static s32 MonitorLinesInit(MonitorLines* self, s32 kind, s32 isOn) {
    self->mIsOn = isOn;
    self->mAlpha = 255;
    self->mDraw = NULL;
    self->mDraw = DrawCallNew(kDrawCallWorld, 4, fn_7F234510(kind));
    if (self->mDraw == NULL) {
        return -1;
    }
    DrawCallShow(self->mDraw);
    DrawCallSet(self->mDraw, MonitorLinesDraw, self);
    self->mLine = fn_7F2E17D4(2, 0, NULL);
    if (self->mLine == NULL) {
        return -1;
    }
    fn_7F2E1B1C(self->mLine, (Pair*)&lbl_7F493220, (Pair*)&lbl_7F493220);
    self->mLine->mAlpha = 0x44;
    self->mLine->mFlags |= 0x2001;
    fn_7F2E1578(self->mLine, 1);
    fn_7F2E1B58(self->mLine, 0, 0, 0, 0, 128);
    fn_7F2E1B58(self->mLine, 1, 0, 0, 0, 128);
    self->mLine->mFlags &= ~kPictureHidden;
    self->mBand = fn_7F2E17D4(5, 0, NULL);
    if (self->mLine == NULL) {      /* the game's mistake: the band is meant */
        return -1;
    }
    fn_7F2E1CD4(self->mBand, (Pair*)&lbl_7F493220);
    self->mBand->mAlpha = 0x44;
    self->mBand->mFlags |= 0x2001;
    fn_7F2E1578(self->mBand, 1);
    fn_7F2E1D00(self->mBand, 512.0f, 64.0f);
    fn_7F2E1D24(self->mBand, 16, 16, 16, 32);
    self->mBand->mFlags &= ~kPictureHidden;
    return 0;
}

void* NewMonitorLines(s32 kind, s32 isOn) {
    MonitorLines* self = ActorNew(6, 0x2000, sizeof(MonitorLines), 0);

    if (self != NULL) {
        ActorSetFuncs(self, MonitorLinesUpdate, MonitorLinesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (MonitorLinesInit(self, kind, isOn) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, MonitorLinesMessage);
    }
    return self;
}
