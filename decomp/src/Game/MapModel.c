#include "Engine/Actor.h"
#include "Engine/ByteOrder.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/ObjectFlags.h"
#include "Engine/Pad.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/ViewClear.h"
#include "Game/Caption.h"
#include "Game/Codec.h"
#include "Game/Effects.h"
#include "Game/HudFlags.h"
#include "Game/MapGraph.h"
#include "Game/Picture.h"
#include "Game/SecondView.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Texts.h"
#include "Game/TextWindow.h"
#include "Sdk/MTX.h"

/* The map that the pause shows: models of the parts of the island in a channel of their own, turned and zoomed with the sticks, and the name of the
 * floor that is chosen. The frame around it is Game/MapScreen.c. (That it is the map is read from what it does; the names are guesses.) */

enum { kFloors = 48, kParts = 29, kFloorOrder = 46, kNoPart = 0xFF };

/* One part of the island: a model. Several floors may be in one part. */
typedef struct MapPart {
    Model* mModel;                  /* 0x0 */
    Object* mObject;                /* 0x4 */
    s32 mIsShown;                   /* 0x8 */
    s32 mName;                      /* 0xC */
} MapPart;
CHECK_SIZEOF(MapPart, 0x10);

enum {                              /* mKind */
    kMapFlat = 1,                   /* seen from above, it doesn't turn */
    kMapOnePart = 4                 /* no turning, and it opens at once (a guess) */
};

enum { kMapStarts = 0, kMapOpens = 1, kMapIsOpen = 2, kMapCloses = 3 };         /* mState */

typedef struct MapModel {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030 */
    u8 x34_[8];
    s32 mPartCount;                 /* 0x03C */
    MapPart* mParts;                /* 0x040 */
    s32 mState;                     /* 0x044 */
    Pad* mPad;                      /* 0x048 */
    void (*mAct)(struct MapModel* self);    /* 0x04C */
    s32 mOldFlags;                  /* 0x050  the channel's while the map has it */
    s32 mOldWidth, mOldHeight;      /* 0x054 */
    s32 mOldX3a8;                   /* 0x05C */
    Picture* mShade;                /* 0x060  darkens what is behind it */
    s32 mTime;                      /* 0x064 */
    f32 mZoom;                      /* 0x068 */
    Matrix mMatrix;                 /* 0x06C */
    f32 mPitch, mYaw;               /* 0x0AC */
    f32 mPitchGoal, mYawGoal;       /* 0x0B4 */
    Vec mMiddle;                    /* 0x0BC  what it turns about */
    Lighting mPlainLight;           /* 0x0C8  of the parts, */
    Lighting mMarkedLight;          /* 0x148  of those that the story marks, */
    Lighting mHereLight;            /* 0x1C8  of the one where Snake is */
    Lighting mChosenLight;          /* 0x248  and of the chosen one */
    s32 mHereTime;                  /* 0x2C8  0 to 300, again and again */
    s32 mHereR, mHereG, mHereB;     /* 0x2CC */
    s32 mChosenTime;                /* 0x2D8 */
    s32 mChosenR, mChosenG, mChosenB;       /* 0x2DC */
    s32 x2e8_;                      /* 0x2E8 */
    s32 mTextR, mTextG, mTextB, mTextA;     /* 0x2EC */
    void* mWindow;                  /* 0x2FC */
    char* mText;                    /* 0x300 */
    Pair mMark;                     /* 0x304  where the part is on the screen */
    u8 x30c_[0xD8];
    s32 mShownPart;                 /* 0x3E4  the one that was chosen when it opened, by the way it is used */
    u8 x3e8_[8];
    s32 mPart;                      /* 0x3F0  the chosen one */
    s32 mFloor;                     /* 0x3F4 */
    u8 x3f8_[4];
    s32 mWait;                      /* 0x3FC  frames until the stick counts again */
    s32 mSnakePart;                 /* 0x400 */
    s32 mKind;                      /* 0x404 */
    s32 mFlags;                     /* 0x408  0x80: its frame is open, 0x100: it was closed, 0x200: not again before the pause ends */
    s32 mScreens;                   /* 0x40C  parts of its frame that are still there (a guess) */
    s32 mHidHud;                    /* 0x410 */
    u8 mCanChoose;                  /* 0x414 */
    u8 mSetSituation;               /* 0x415 */
} MapModel;
CHECK_SIZEOF(MapModel, 0x418);

#define MAP_CHANNEL gChannels[2]
/* The cast changes the code: in the game's own header the array may have another type. */
#define FLOOR_IS_OPEN(floor) ((s32*)gState->mFloorsOpen)[floor]

static s32 sStartFloor;             /* 80581288  0xFF: none */
static s32 sMarks[5];               /* 8058128C */
static f32 sLastZoom;               /* 805812A0 */
static u8 sIsOpen;                  /* 805812A4 */
static MapModel* sMapModel;         /* 805812A8 */

static u8 sPartOfFloor[kFloors] = {
    0, 0, 1, 1, 2, 3, 4, 4, 4, 2, 5, 5, 6, 7, 8, 9, 10, 10, 11, 12, 13, 14, 15, 15, 15, 15, 25, 16, 16, 16, 17, 18, 19, 19, 19, 19, 20, 21, 22, 22,
    23, 23, 24, 24, 24, 24, 24, 0
};
static u8 sFloorOrder[kFloorOrder] = {
    0, 1, 2, 3, 4, 5, 21, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38,
    39, 40, 41, 42, 43, 44, 45
};
static Vec sTargetBy = {0.0f, 0.0f, 0.0f};
static Vec sEyeBy = {10000.0f, 10000.0f, 10000.0f};
static Pair sCorner = {0.0f, 0.0f};
static s32 sMarkNames[5] = {0x61631F, 0x68, 0xA1627B, 0xA16343, 0xD48};

/* the next floor up or down that is open and in another part */
static void MapModelStep(MapModel* self, s32 step, s32 unused) {
    s32 start = self->mFloor;
    s32 isDone = 0;
    s32 at, i;

    while (!isDone && step != 0) {
        at = self->mFloor;
        for (i = 0; i < kFloorOrder; i++) {
            if (sFloorOrder[i] == at) {
                at = i;
                break;
            }
        }
        at += step;
        if (at >= kFloorOrder || at < 0) {
            self->mFloor = start;
            isDone = 1;
        } else {
            self->mFloor = sFloorOrder[at];
        }
        if (self->mFloor >= kFloorOrder || self->mFloor < 0) {
            self->mFloor = start;
            isDone = 1;
        }
        if (sPartOfFloor[self->mFloor] != self->mPart && FLOOR_IS_OPEN(self->mFloor) != 0) {
            isDone = 1;
        }
    }
    if (FLOOR_IS_OPEN(self->mFloor) == 0) {
        self->mFloor = start;
    }
    self->mPart = sPartOfFloor[self->mFloor];
    if (self->mFloor != start) {
        SoundPlayVolume(NULL, 0x17, 0x3F);
    }
}

static s32 MapModelMessage(MapModel* self, s32 message, s32 value) {
    switch (message) {
    case 2:
        self->mScreens -= value;
        break;
    case 0x80:
        self->mFlags |= 0x80;
        break;
    case 0xFF01:
        self->mActor.mFlags |= kActorEndedByOwner;
        ActorEnd(self);
        return -1;
    }
    return 0;
}

/* Two functions of Engine/Transform.c; this file has its own. */
static void MapPointToChannel(Vec4* to, Vec4* point, s32 channel) {
    point->w = 1.0f;
    MatrixApply(&gChannels[channel].mWorldToScreen, point, to);
}

static void MapPointToScreen(Vec4* to, Vec4* point) {
    f32 depth;

    MapPointToChannel(to, point, 2);
    depth = AbsF(to->w);
    to->x /= depth;
    to->y /= depth;
    to->z /= depth;
    to->x = 256.0f * to->x + 256.0f;
    to->y = 224.0f * to->y + 224.0f;
}

static void MapChannelTake(MapModel* self) {
    self->mOldFlags = MAP_CHANNEL.mFlags;
    self->mOldWidth = MAP_CHANNEL.mWidth;
    self->mOldHeight = MAP_CHANNEL.mHeight;
    self->mOldX3a8 = MAP_CHANNEL.x3a8_;
    ChannelSetScreen(&MAP_CHANNEL, 0, 0, 512, 448);
    MAP_CHANNEL.mFlags = kChannelOn;
    MAP_CHANNEL.x3a8_ = 2;
}

static void MapChannelGiveBack(MapModel* self) {
    MAP_CHANNEL.mFlags = self->mOldFlags;
    MAP_CHANNEL.mWidth = self->mOldWidth;
    MAP_CHANNEL.mHeight = self->mOldHeight;
    MAP_CHANNEL.x3a8_ = self->mOldX3a8;
}

static void MapModelSetAct(MapModel* self, void (*act)(MapModel* self)) {
    self->mAct = act;
    self->mState = kMapStarts;
}

/* The models are far away from everything else, at 300000, 300000, -300000. */
static void MapModelLook(MapModel* self) {
    Vec4 eye, target;

    if (self->mKind & kMapFlat) {
        eye.x = 9600.0f;
        eye.y = 5000.0f;
        eye.z = 20000.0f;
        eye.w = 0.0f;
    } else {
        eye.x = 300000.0f + sEyeBy.x;
        eye.y = 300000.0f + sEyeBy.y;
        eye.z = -300000.0f + sEyeBy.z;
        eye.w = 0.0f;
    }
    if (self->mKind & kMapFlat) {
        target.x = 9600.0f;
        target.y = 5000.0f;
        target.z = 0.0f;
        target.w = 0.0f;
    } else {
        target.x = 300000.0f + sTargetBy.x;
        target.y = 300000.0f + sTargetBy.y;
        target.z = -300000.0f + sTargetBy.z;
        target.w = 0.0f;
    }
    SetCameraLookAt(&MAP_CHANNEL, &eye, &target, self->mZoom);
}

static void MapPartsShow(MapModel* self) {
    s32 i;

    for (i = 0; i < self->mPartCount; i++) {
        ObjectShow(self->mParts[i].mObject);
        self->mParts[i].mIsShown = 1;
        ChannelShowGroups(2, self->mParts[i].mObject->mGroups);
    }
}

static u32 MapTextColor(MapModel* self, s32 share);

/* the floor's name, and the same half a pixel beside it */
static void MapTextDraw(MapModel* self) {
    f32 left = 80.0f, top = 53.0f, right = 352.0f, bottom = 74.0f, width = 384.0f, height = 27.0f;

    fn_7F19C9BC(self->mWindow, left, top, right, bottom, 1, 0, (s32)width + 1, (s32)height + 4, MapTextColor(self, 1));
    left = 80.5f;
    top = 53.5f;
    right = 352.5f;
    bottom = 74.5f;
    fn_7F19C9BC(self->mWindow, left, top, right, bottom, 1, 0, (s32)width + 1, (s32)height + 4, MapTextColor(self, 2));
}

static u32 MapTextColor(MapModel* self, s32 share) {
    if (self->mPart == self->mSnakePart) {
        return 0x78826E | (self->mTextA / share) << 24;
    }
    return self->mTextR | self->mTextG << 8 | self->mTextB << 16 | (self->mTextA / share) << 24;
}

static void MapTextMake(MapModel* self) {
    fn_7F19C738(self->mWindow);
    self->mText = TextGet(6, self->mPart);
    fn_7F19C814(self->mWindow, 1, 0, 384, 30, 0, 6, self->mText);
}

static void MapModelNothing(MapModel* self) {
}

/* where the middle of the part is on the screen */
static void MapMarkPlace(MapModel* self) {
    s32 part = sPartOfFloor[self->mShownPart];
    Vec4 screen, at;

    if (self->mParts[part].mObject != NULL) {
        TransformSet(&self->mParts[part].mObject->mMatrix);
        if (self->mKind & kMapFlat) {
            at.x = self->mParts[part].mModel->mMin.x - self->mParts[part].mModel->mMax.x;
            at.y = 0.0f;
            at.z = self->mParts[part].mModel->mMin.z - self->mParts[part].mModel->mMax.z;
            PSVEC4Scale(&at, &at, 0.5f);
        } else {
            at.x = self->mParts[part].mModel->mMin.x - self->mParts[part].mModel->mMax.x;
            at.y = self->mParts[part].mModel->mMin.y - self->mParts[part].mModel->mMax.y;
            at.z = self->mParts[part].mModel->mMin.z - self->mParts[part].mModel->mMax.z;
            PSVEC4Scale(&at, &at, 0.5f);
        }
        at.x += self->mParts[part].mModel->mMax.x;
        at.y += self->mParts[part].mModel->mMax.y;
        at.z += self->mParts[part].mModel->mMax.z;
        TransformDirections(&at, &at, 1);
        PSVEC4Add(&at, &self->mParts[part].mObject->mMatrix.mRow[3], &at);
        MapPointToScreen(&screen, &at);
        screen.x = 512.0f * screen.x / 512.0f;
        screen.y = 384.0f - 384.0f * screen.y / 448.0f;
        self->mMark.x = screen.x;
        self->mMark.y = screen.y;
    }
}

static void MapPartSetLight(Object* object, Lighting* light);
static void MapMarksLight(MapModel* self);

/* the left stick and the cross choose another part */
static void MapModelChoose(MapModel* self) {
    s32 down, across, before, part, sign, way;

    if (!(self->mFlags & 0x80)) {
        return;
    }
    before = kNoPart;
    across = 0;
    down = 0;
    if (self->mWait > 0) {
        self->mWait--;
        return;
    }
    if (AbsF(self->mPad->mRightX - 0x80) >= 64.0f || AbsF(self->mPad->mRightY - 0x80) >= 64.0f) {
        self->mCanChoose = 0;
        return;
    }
    self->mCanChoose = 1;
    sign = 1;
    way = self->mPad->mLeftX - 0x80;
    if (way < 0) {
        sign = -1;
    }
    if (way * sign > 0x40) {
        before = self->mShownPart;
        down = sign;
        self->mWait = 10;
    }
    if (before == kNoPart) {
        sign = 1;
        way = self->mPad->mLeftY - 0x80;
        if (way < 0) {
            sign = -1;
        }
        if (way * sign > 0x40) {
            before = self->mShownPart;
            across = sign;
            self->mWait = 10;
        }
    }
    if (self->mPad->mButtons & kPadLeft && before == kNoPart) {
        before = self->mShownPart;
        down = -1;
        self->mWait = 10;
    }
    if (self->mPad->mButtons & kPadRight && before == kNoPart) {
        before = self->mShownPart;
        down = 1;
        self->mWait = 10;
    }
    if (self->mPad->mButtons & kPadUp && before == kNoPart) {
        before = self->mShownPart;
        across = -1;
        self->mWait = 10;
    }
    if (self->mPad->mButtons & kPadDown && before == kNoPart) {
        before = self->mShownPart;
        across = 1;
        self->mWait = 10;
    }
    part = self->mPart;
    MapModelStep(self, down, across);
    if (before != kNoPart) {
        MapPartSetLight(self->mParts[before].mObject, &self->mPlainLight);
        MapMarksLight(self);
        MapPartSetLight(self->mParts[part].mObject, &self->mPlainLight);
        MapPartSetLight(self->mParts[self->mPart].mObject, &self->mChosenLight);
        MapPartSetLight(self->mParts[self->mSnakePart].mObject, &self->mHereLight);
    }
}

/* the right stick turns it, the left one zooms */
static void MapModelTurn(MapModel* self) {
    Vec4 place, middle;
    Angles angles;
    Mtx move, pitch, yaw, all;
    s32 i, x, y, sign, part;
    f32 change;

    if (self->mKind & kMapOnePart) {
        return;
    }
    if (AbsF(self->mPad->mLeftY - 0x80) >= 64.0f) {
        change = -((self->mPad->mLeftY - 0x80) / 100.0f);
        self->mZoom += change;
        if (self->mZoom < 10.0f) {
            self->mZoom = 10.0f;
        }
        if (self->mZoom > 30.0f) {
            self->mZoom = 30.0f;
        }
    }
    if (self->mKind & kMapFlat) {
        for (i = 0; i < self->mPartCount; i++) {
            place.x = 300000.0f;
            place.y = 300000.0f;
            place.z = -300000.0f;
            place.w = 0.0f;
            angles.x = 0;
            angles.y = -0x400;
            angles.z = angles.w = 0;
            TransformMake(&place, &angles);
            TransformGet2(&self->mParts[i].mObject->mMatrix);
        }
        return;
    }
    sign = 1;
    x = self->mPad->mRightX - 0x80;
    if (x < 0) {
        sign = -1;
    }
    if (x * sign < 0x40) {
        x = 0;
    }
    if (x > 0x80) {
        x = 0x80;
    }
    if (x < -0x70) {
        x = -0x70;
    }
    self->mYawGoal = x * 10;
    self->mYaw += (self->mYawGoal - self->mYaw) / 10.0f;
    sign = 1;
    y = self->mPad->mRightY - 0x80;
    if (y < 0) {
        sign = -1;
    }
    if (y * sign <= 0x40) {
        y = 0;
    }
    if (y > 28) {
        y = 28;
    }
    if (y < -10) {
        y = -10;
    }
    self->mPitchGoal = y * 20;
    self->mPitch += (self->mPitchGoal - self->mPitch) / 10.0f;
    part = self->mPart;
    middle.x = self->mParts[part].mModel->mMax.x - self->mParts[part].mModel->mMin.x;
    middle.y = self->mParts[part].mModel->mMax.y - self->mParts[part].mModel->mMin.y;
    middle.z = self->mParts[part].mModel->mMax.z - self->mParts[part].mModel->mMin.z;
    PSVEC4Scale(&middle, &middle, 0.5f);
    middle.x += self->mParts[part].mModel->mMin.x;
    middle.y += self->mParts[part].mModel->mMin.y;
    middle.z += self->mParts[part].mModel->mMin.z;
    self->mMiddle.x += (middle.x - self->mMiddle.x) / 16.0f;
    self->mMiddle.y += (middle.y - self->mMiddle.y) / 16.0f;
    self->mMiddle.z += (middle.z - self->mMiddle.z) / 16.0f;
    middle.x = self->mMiddle.x;
    middle.y = self->mMiddle.y;
    middle.z = self->mMiddle.z;
    place.x = -middle.x;
    place.y = -middle.y;
    place.z = -middle.z;
    PSMTXTrans(move, place.x, place.y, place.z);            /* this one moves: see Game/Radar.c */
    PSMTXRotRad(pitch, 'X', 0.01745329251994f * (self->mPitch / 4.0f));
    PSMTXRotRad(yaw, 'Y', 0.01745329251994f * (self->mYaw / 6.0f));
    PSMTXConcat(pitch, yaw, all);
    PSMTXConcat(all, move, all);
    PSMTXTrans(move, 300000.0f, 300000.0f, -300000.0f);
    PSMTXConcat(move, all, all);
    for (i = 0; i < self->mPartCount; i++) {
        fn_7F114E84(all, &self->mParts[i].mObject->mMatrix);
    }
}

static void LightSetColor(Lighting* light, s32 r, s32 g, s32 b);

static void MapHereBlink(MapModel* self) {
    s32 time;

    if (self->mKind & kMapOnePart) {
        return;
    }
    time = self->mHereTime += 5;
    if (time > 300) {
        time = 300;
        self->mHereTime -= 300;
    }
    self->mHereR = time * -175 / 300 + 255;
    self->mHereG = time * 70 / 300 + 20;
    self->mHereB = time * 68 / 300 + 20;
    LightSetColor(&self->mHereLight, self->mHereR, self->mHereG, self->mHereB);
}

static void MapChosenBlink(MapModel* self) {
    s32 time;

    if (self->mKind & kMapOnePart) {
        return;
    }
    time = self->mChosenTime += 5;
    if (time > 300) {
        time = 300;
        self->mChosenTime -= 300;
    }
    self->mChosenR = time * 60 / 300 + 20;
    self->mChosenG = time * 70 / 300 + 20;
    self->mChosenB = time * -167 / 300 + 255;
    LightSetColor(&self->mChosenLight, self->mChosenR, self->mChosenG, self->mChosenB);
}

static void MapHudBack(MapModel* self);
static void MapModelWait(MapModel* self);

enum { kOpenTime = 75, kShade = 104 };          /* frames to open; the shade's alpha then */

/* with kMapOnePart: only the shade and the text */
static void MapModelRunPlain(MapModel* self) {
    s32 alpha, i;

    switch (self->mState) {
    case kMapStarts:
        MapChannelTake(self);
        self->mShade->a = 0;
        self->mShade->mFlags &= ~kPictureUnseen;
        self->mTime = 0;
        self->x2e8_ = 0;
        self->mState = kMapOpens;
    case kMapOpens:
        self->mTime += 5;
        alpha = self->mTime * kShade / kOpenTime;
        if (alpha > kShade) {
            alpha = kShade;
        }
        self->mShade->a = alpha;
        if (alpha < kShade) {
            break;
        }
        self->mState = kMapIsOpen;
    case kMapIsOpen:
        MapTextMake(self);
        MapTextDraw(self);
        break;
    case kMapCloses:
        self->mTime -= 5;
        alpha = self->mTime * kShade / kOpenTime;
        if (alpha < 0) {
            alpha = 0;
        }
        self->mShade->a = alpha;
        if (alpha <= 0) {
            for (i = 0; i < self->mPartCount; i++) {
                ObjectHide(self->mParts[i].mObject);
                self->mParts[i].mIsShown = 0;
            }
            MapChannelGiveBack(self);
            self->mShade->mFlags |= kPictureUnseen;
            MapModelSetAct(self, MapModelWait);
            SituationFlagsClear(0x8000);
            self->mSetSituation = 0;
            ActorSendToChildren(self, 1, 0);
            self->mFlags |= 0x100;
        }
        break;
    }
    if (gPause != 2 && self->mState == kMapIsOpen) {
        self->mState = kMapCloses;
        SoundPlay(0x20, 0x3F, 0xF7);
        MapHudBack(self);
    }
}

/* what the display showed before the map came */
static void MapHudBack(MapModel* self) {
    s32 flags;

    flags = HudFlagsGet(0x100000);
    flags |= HudFlagsGet(0x200000);
    fn_7F1912FC(1);
    GameStatusPop();
    HudFlagsPop();
    if (flags & 0x100000) {
        HudFlagsSet(0x100000);
    } else {
        HudFlagsClear(0x100000);
    }
    if (flags & 0x200000) {
        HudFlagsSet(0x200000);
    } else {
        HudFlagsClear(0x200000);
    }
    SecondViewUncover();
    if (self->mHidHud & 1) {
        HudFlagsClear(0x40000);
        self->mHidHud = 0;
    }
    fn_7F191328(0);
    self->mFlags &= ~0x80;
}

static void MapModelRun(MapModel* self) {
    s32 alpha, i;

    MapHereBlink(self);
    MapChosenBlink(self);
    MapMarkPlace(self);
    MapModelNothing(self);
    switch (self->mState) {
    case kMapStarts:
        self->mZoom = 0.0f;
        MapChannelTake(self);
        MapPartsShow(self);
        MapModelTurn(self);
        self->mShade->a = 0;
        self->mShade->mFlags &= ~kPictureUnseen;
        self->mTime = 0;
        self->x2e8_ = 0;
        MapMarksLight(self);
        MapPartSetLight(self->mParts[self->mSnakePart].mObject, &self->mHereLight);
        self->mState = kMapOpens;
    case kMapOpens:
        CaptionHide();
        self->mTime += 5;
        alpha = self->mTime * kShade / kOpenTime;
        if (self->mKind & kMapFlat) {
            self->mZoom = 1.2f * self->mTime / (f32)kOpenTime;
        } else {
            self->mZoom = 30.0f * self->mTime / (f32)kOpenTime;
        }
        if (alpha > kShade) {
            alpha = kShade;
        }
        self->mShade->a = alpha;
        if (alpha < kShade) {
            break;
        }
        self->mState = kMapIsOpen;
    case kMapIsOpen:
        MapModelTurn(self);
        MapModelChoose(self);
        MapTextMake(self);
        MapTextDraw(self);
        break;
    case kMapCloses:
        self->mTime -= 5;
        alpha = self->mTime * kShade / kOpenTime;
        self->mZoom = self->mTime * sLastZoom / (f32)kOpenTime;
        if (alpha < 0) {
            alpha = 0;
        }
        self->mShade->a = alpha;
        MapModelLook(self);
        if (alpha <= 0) {
            for (i = 0; i < self->mPartCount; i++) {
                ObjectHide(self->mParts[i].mObject);
                self->mParts[i].mIsShown = 0;
            }
            MapChannelGiveBack(self);
            self->mShade->mFlags |= kPictureUnseen;
            MapModelSetAct(self, MapModelWait);
            MapPartSetLight(self->mParts[self->mShownPart].mObject, &self->mPlainLight);
            MapPartSetLight(self->mParts[self->mSnakePart].mObject, &self->mHereLight);
            self->mShownPart = self->mSnakePart;
            SituationFlagsClear(0x8000);
            self->mSetSituation = 0;
            ActorSendToChildren(self, 1, 0);
            self->mFlags |= 0x100;
        }
        break;
    }
    if (gPause != 2 && (self->mState == kMapIsOpen || self->mState == kMapOpens)) {
        self->mState = kMapCloses;
        sLastZoom = self->mZoom;
        SoundPlay(0x20, 0x3F, 0xF7);
        MapHudBack(self);
    }
}

/* until the pause begins without the buttons that mean something else */
static void MapModelWait(MapModel* self) {
    Vec4 place, middle;
    Angles angles;
    s32 i, part, chosen;
    void* screen;

    switch (self->mState) {
    case kMapStarts:
        self->mState = kMapOpens;
        self->mHereTime = 0;
        self->mChosenTime = 0;
        self->mPitch = 0.0f;
        self->mYaw = 0.0f;
        for (i = 0; i < self->mPartCount; i++) {
            place.x = 300000.0f;            /* the game sets x three times */
            place.x = 300000.0f;
            place.x = -300000.0f;
            place.w = 0.0f;
            angles.x = self->mPitch;
            angles.y = self->mYaw;
            angles.z = angles.w = 0;
            TransformMake(&place, &angles);
            TransformGet2(&self->mParts[i].mObject->mMatrix);
        }
    case kMapOpens:
        sIsOpen = 0;
        if (sStartFloor != 0xFF) {
            part = sPartOfFloor[sStartFloor];
            MapPartSetLight(self->mParts[sPartOfFloor[self->mSnakePart]].mObject, &self->mPlainLight);
            self->mSnakePart = self->mShownPart = sPartOfFloor[sStartFloor];
            MapPartSetLight(self->mParts[part].mObject, &self->mChosenLight);
            MapPartSetLight(self->mParts[part].mObject, &self->mHereLight);
            sStartFloor = 0xFF;
        }
        if (self->mScreens > 0) {
            break;
        }
        if (gPause == 2 && !(self->mFlags & 0x200) && !(GvPads[0].mFlags & (kPadOffInPause | kPadOff | kPadOffByScript))) {
            fn_7F22ED88();
            GameStatusPush();
            if (!(HudWindowFlags & 0x40000)) {
                self->mHidHud = 1;
            } else {
                self->mHidHud = 0;
            }
            HudFlagsSet(0x40000);
            HudFlagsPush();
            CaptionHide();
            HudFlagsSet(8);
            HudFlagsSet(4);
            HudFlagsSet(0x20);
            HudFlagsSet(3);
            HudFlagsSet(0x10);
            fn_7F1912FC(0);
            SituationFlagsSet(0x8000);
            self->mSetSituation = 1;
            screen = NewMapScreen(&self->mMark, &self->mShownPart, self->mKind, &self->mCanChoose);
            if (screen == NULL) {
                SituationFlagsClear(0x8000);
                self->mSetSituation = 0;
                MapHudBack(self);
                self->mFlags |= 0x300;
                break;
            }
            chosen = self->mPart;
            middle.x = self->mParts[chosen].mModel->mMax.x - self->mParts[chosen].mModel->mMin.x;
            middle.y = self->mParts[chosen].mModel->mMax.y - self->mParts[chosen].mModel->mMin.y;
            middle.z = self->mParts[chosen].mModel->mMax.z - self->mParts[chosen].mModel->mMin.z;
            PSVEC4Scale(&middle, &middle, 0.5f);
            middle.x += self->mParts[chosen].mModel->mMin.x;
            middle.y += self->mParts[chosen].mModel->mMin.y;
            middle.z += self->mParts[chosen].mModel->mMin.z;
            self->mMiddle.x = middle.x;
            self->mMiddle.y = middle.y;
            self->mMiddle.z = middle.z;
            ActorLink(self, screen);
            fn_7F191328(1);
            self->mScreens = 2;
            sIsOpen = 1;
            if (self->mKind & kMapOnePart) {
                MapModelSetAct(self, MapModelRunPlain);
            } else {
                MapModelSetAct(self, MapModelRun);
            }
            SoundPlay(0x20, 0x3F, 0xF9);
        } else {
            self->mFlags &= ~0x200;
        }
        break;
    }
}

static void MapModelUpdate(MapModel* self) {
    s32 i;

    self->mPad = GvPads;
    self->mAct(self);
    if (gPause == 2) {
        MapModelLook(self);
    }
    if (HudWindowFlags & 0x400 || HudWindowFlags & 0x8000 || GameStatus(0x78000000)) {
        for (i = 0; i < self->mPartCount; i++) {
            ObjectHide(self->mParts[i].mObject);
        }
    }
}

static void MapModelEnd(MapModel* self) {
    s32 i;

    fn_7F2E18D4(self->mShade);
    for (i = 0; i < self->mPartCount; i++) {
        if (self->mParts[i].mIsShown != 0) {
            ObjectHide(self->mParts[i].mObject);
        }
        ObjectFree(self->mParts[i].mObject);
    }
    if (self->mSetSituation & 1) {
        SituationFlagsClear(0x8000);
    }
    if (self->mHidHud & 1) {
        HudFlagsClear(0x40000);
    }
    fn_7F191328(0);
    fn_7F1912FC(1);
    sIsOpen = 0;
    sMapModel = NULL;
    GV_FreeMemory(self->mParts);
}

/* the light that comes from everywhere, */
static void LightSetColor(Lighting* light, s32 r, s32 g, s32 b) {
    light->mColors[3].x = r;
    light->mColors[3].y = g;
    light->mColors[3].z = b;
}

/* and the first of the others: its color and its direction */
static void LightSetFirst(Lighting* light, s32 r, s32 g, s32 b) {
    light->mColors[0].x = r;
    light->mColors[0].y = g;
    light->mColors[0].z = b;
}

static void LightSetPlace(Lighting* light, f32 x, f32 y, f32 z) {
    light->mX[0] = x;
    light->mY[0] = y;
    light->mZ[0] = z;
    light->mPower[0] = 10000.0f;
}

static void MapLightsInit(MapModel* self) {
    if (self->mKind & kMapFlat) {
        LightSetPlace(&self->mPlainLight, 0.0f, -5.0f, 1.0f);
        LightSetPlace(&self->mMarkedLight, 0.0f, -5.0f, 1.0f);
        LightSetPlace(&self->mHereLight, 0.0f, -5.0f, 1.0f);
        LightSetPlace(&self->mChosenLight, 0.0f, -5.0f, 1.0f);
    } else {
        LightSetPlace(&self->mPlainLight, 308000.0f, 340000.0f, -292000.0f);
        LightSetPlace(&self->mMarkedLight, 308000.0f, 340000.0f, -292000.0f);
        LightSetPlace(&self->mHereLight, 308000.0f, 340000.0f, -292000.0f);
        LightSetPlace(&self->mChosenLight, 308000.0f, 340000.0f, -292000.0f);
    }
    if (self->mKind & kMapFlat) {
        LightSetFirst(&self->mPlainLight, 120, 120, 120);
        LightSetFirst(&self->mMarkedLight, 120, 120, 120);
        LightSetFirst(&self->mHereLight, 120, 120, 120);
        LightSetFirst(&self->mChosenLight, 120, 120, 120);
    } else {
        LightSetFirst(&self->mPlainLight, 20, 20, 20);
        LightSetFirst(&self->mMarkedLight, 20, 20, 20);
        LightSetFirst(&self->mHereLight, 20, 20, 20);
        LightSetFirst(&self->mChosenLight, 20, 20, 20);
    }
    LightSetColor(&self->mPlainLight, 80, 90, 88);
    LightSetColor(&self->mMarkedLight, 0, 0, 32);
    LightSetColor(&self->mHereLight, 255, 20, 20);
    LightSetColor(&self->mChosenLight, 20, 20, 255);
}

static void MapPartSetLight(Object* object, Lighting* light) {
    s32 i;

    for (i = 0; i < object->mPartCount; i++) {
        object->mLights.mKinds[0] = kLightLamp;
        object->mLights.mLights[0] = NULL;
        object->mLights.mCount = 1;
        object->mLights.mMode = 0;
        object->mParts[i].mLight = light;
        object->mLight = light;
        object->mFlags |= kObjectPlainColor;
    }
}

static void MapPartSetPlain(MapModel* self, Object* object) {
    MapPartSetLight(object, &self->mPlainLight);
}

/* Game/GuardTools.c has the same for the whole module, fn_7F173820. */
static void ObjectClearFlags(Object* object, s32 flags) {
    s32 i;

    object->mFlags &= ~flags;
    for (i = 0; i < object->mPartCount; i++) {
        object->mParts[i].mFlags &= ~flags;
    }
}

static s32 MapModelInit(MapModel* self, s32 name, s32 script, s32* names, s32 count, s32 floor) {
    Object* object;
    s32 i, k;
    Model* model;
    Vec4 place;
    Angles angles;
    s32 part;

    if (names == NULL) {
        return -1;
    }
    self->mPartCount = count;
    MapLightsInit(self);
    if ((self->mParts = GV_AllocMemory(count * sizeof(MapPart))) == NULL) {
        fn_7F275ECC("Non Memory");
        return -1;
    }
    self->mShade = fn_7F2E17D4(kPictureTexture, 0, NULL);
    fn_7F2E1CD4(self->mShade, &sCorner);
    fn_7F2E1D00(self->mShade, 512.0f, 384.0f);
    self->mShade->r = 8;
    self->mShade->g = 24;
    self->mShade->b = 8;
    self->mShade->a = 0;
    self->mShade->mFlags |= 0x2001;
    self->mShade->mAlpha = 0x44;
    fn_7F2E1578(self->mShade, 1);
    self->mShade->mFlags |= kPictureUnseen;
    for (i = 0; i < count; i++) {
        part = names[i];
        self->mParts[i].mIsShown = 0;
        ByteOrderFix4(&part);
        self->mParts[i].mName = part;
        if ((self->mParts[i].mModel = model = ResourceGet(ResourceId(part, 'k'))) == NULL) {
            return -1;
        }
        if (self->mKind & kMapFlat) {
            object = self->mParts[i].mObject = ObjectNew(model, 0xB014, 2);
        } else {
            object = self->mParts[i].mObject = ObjectNew(model, 0xB014, 2);
        }
        if (object == NULL) {
            return -1;
        }
        ObjectSetKind(object, 1);
        for (k = 0; k < kFloors; k++) {
            if (i == sPartOfFloor[k] && FLOOR_IS_OPEN(k) != 0) {
                ObjectClearFlags(object, 0x4000);
            }
        }
        if (self->mKind & kMapFlat) {
            place.x = 300000.0f;
            place.y = 300000.0f;
            place.z = -300000.0f;
            place.w = 0.0f;
            angles.x = 0;
            angles.y = -0x400;
            angles.z = angles.w = 0;
        } else {
            place.x = 300000.0f;
            place.y = 300000.0f;
            place.z = -300000.0f;
            place.w = 0.0f;
            angles.x = 0;
            angles.y = 0;
            angles.z = angles.w = 0;
        }
        TransformMake(&place, &angles);
        TransformGet2(&object->mMatrix);
        self->mMatrix = object->mMatrix;
        MapPartSetPlain(self, object);
    }
    if (FLOOR_IS_OPEN(floor) == 0) {
        for (i = floor - 1; i > 0; i--) {
            if (FLOOR_IS_OPEN(i) != 0) {
                floor = i;
                break;
            }
        }
    }
    self->mShownPart = sPartOfFloor[floor];
    self->mSnakePart = sPartOfFloor[floor];
    self->mPart = sPartOfFloor[floor];
    self->mFloor = floor;
    if (self->mKind & kMapFlat) {
        self->mPitch = 0.0f;
        self->mYaw = -1024.0f;
    } else {
        self->mPitch = 0.0f;
        self->mYaw = 0.0f;
    }
    MapModelSetAct(self, MapModelWait);
    ActorSetMessage(self, (ActorMessageFunc)MapModelMessage);
    return 0;
}

static s32 MapPartFind(MapModel* self, s32 name) {
    s32 i;

    for (i = 0; i < self->mPartCount; i++) {
        MapPart* part = &self->mParts[i];

        if (part->mName == name) {
            return i;
        }
    }
    return kNoPart;
}

/* The script's options: m: the names of the models, a space ends them; p: the floor */
static s32 MapModelRead(MapModel* self, s32 name, s32 script) {
    s32* names;
    s32 count;
    s32 floor = 0;
    s32 end = ' ';

    if (ScriptFind('m') == NULL) {
        return -1;
    }
    names = (s32*)ScriptNextBlock();
    if (ScriptFind('p') != NULL) {
        floor = ScriptNextNumber();
    }
    self->mKind = 2;
    ByteOrderFix4(&end);
    for (count = 0; !(self->mKind & kMapOnePart) && end != names[count]; count++) {
    }
    self->mName = name;
    self->mWindow = fn_7F19CDDC(576, 62, 240, 2);
    if (self->mWindow == NULL) {
        return -1;
    }
    fn_7F19C738(self->mWindow);
    ActorLink(self, self->mWindow);
    self->mTextR = 118;
    self->mTextG = 134;
    self->mTextB = 74;
    self->mTextA = 255;
    self->mScreens = 0;
    self->mHidHud = 0;
    self->mSetSituation = 0;
    sMapModel = self;
    return MapModelInit(self, name, script, names, count, floor);
}

static void MapModelReadFloor(void);

void* NewMapModel(s32 name, s32 script) {
    MapModel* self;

    if (sMapModel != NULL) {
        MapModelReadFloor();
        return sMapModel;
    }
    self = ActorNew(1, 0x2000, sizeof(MapModel), 0xB4);
    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)MapModelUpdate, (ActorFunc)MapModelEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (MapModelRead(self, name, script) != 0) {
        ActorEnd(self);
        return NULL;
    }
    MapModelReadFloor();
    return self;
}

/* the parts that the story marks */
static void MapMarksLight(MapModel* self) {
    s32 count = 0;
    s32 i, k;

    for (i = 0; i < 5; i++) {
        if (gState->x15a8_[0] & (s32)(1LL << (MapPartFind(self, sMarkNames[i]) - 1 - 64))) {
            sMarks[count++] = sMarkNames[i];
            count %= 6;
        }
    }
    if (count != 0) {
        for (i = 0; i < kParts; i++) {
            for (k = 0; k < count; k++) {
                if (self->mParts[i].mName == sMarks[k]) {
                    MapPartSetLight(self->mParts[i].mObject, &self->mMarkedLight);
                }
            }
        }
    }
}

static void MapModelReadFloor(void) {
    s32 floor = ScriptNumber('p', 0xFF);

    if (floor != 0xFF) {
        sStartFloor = floor;
        if (floor <= 0) {
            sStartFloor = 0;
        }
        if (sStartFloor >= kFloors) {
            sStartFloor = kFloors;
        }
    } else {
        sStartFloor = 0xFF;
    }
}
