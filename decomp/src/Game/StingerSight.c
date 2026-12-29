#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Scratchpad.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/Layout.h"
#include "Game/MenuFont.h"
#include "Game/Picture.h"
#include "Game/Raven.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/StingerSight.h"
#include "Game/Target.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* What is seen through the Stinger: a frame around every target in the picture, and a mark that goes to the one nearest to the middle and
 * stays on it. Around them scales that run when the camera turns. */

enum {
    kSights = 42,                   /* frames, as many targets are shown */
    kSeekers = 4,                   /* the mark and three that trail behind it */
    kRungs = 10,                    /* of the scale that runs with the pitch */
    kTicks = 20,                    /* numbers, and lines beside them */
    kNumber = 2                     /* the font */
};

enum {                              /* StingerSight.mFlags */
    kSightCopies = 1,               /* the pictures have to be copied yet */
    kSightCopying = 2,
    kSightReady = 4,
    kSightHidden = 8
};

enum {                              /* StingerSight.mState, and what the Stinger tells it */
    kSightHeld = 4,
    kSightAimed = 8
};

/* Target.mFlags that aren't known better */
enum {
    kTargetSeen = 0x200,            /* the sight shows it */
    kTargetPreferred = 0x8000,      /* it is taken before those without */
    kTargetFramed = 0x200000        /* its frame is as large as it is */
};

#define FAR 16777215.0f             /* farther than anything */

typedef struct SightTick {
    f32 mY;
    f32 mGoal;
} SightTick;

/* The target nearest to Snake among those in the middle of the picture. */
typedef struct SightBest {
    f32 mDistance;                  /* 0x00 */
    s32 mNumber;                    /* 0x04  255: none */
    f32 mAt[4];                     /* 0x08  on the screen */
} SightBest;
CHECK_SIZEOF(SightBest, 0x18);

typedef struct StingerSight {
    Actor mActor;                   /* 0x000 */
    s32 x30_;
    Picture* mCross;                /* 0x034 */
    Picture* mCross2;               /* 0x038  follows it */
    Picture* mRungs[kRungs];        /* 0x03C */
    Picture* mSights[kSights];      /* 0x064 */
    Picture* mSeekers[kSeekers];    /* 0x10C */
    Picture* mTicks[kTicks];        /* 0x11C */
    Picture* mScan[2];              /* 0x16C  two lines */
    Picture* mMarks[4];             /* 0x174  lines in the color of the seeker */
    Picture* mBox;                  /* 0x184 */
    Picture* x188_;                 /* 0x188 */
    Picture* x18c_[4];              /* 0x18C */
    Vec4 mCrossAt;                  /* 0x19C  of mCross2 */
    SightTick mTickAt[kTicks];      /* 0x1AC */
    Pair mTrail[kSeekers];          /* 0x24C  where the seekers are, 255: it isn't seen */
    SightBest mBest;                /* 0x26C */
    f32 mScanStep;                  /* 0x284 */
    f32 mScanAt;                    /* 0x288 */
    f32 mScanLeft;                  /* 0x28C  frames */
    s32 mBeep;                      /* 0x290  frames until the next one */
    Target* mTargets[kSights];      /* 0x294  what the frames show */
    GXColor mColor;                 /* 0x33C  of the seekers */
    Angles mCrossBefore;            /* 0x340  the camera's in the last frame */
    Angles mTickBefore;             /* 0x348 */
    f32 mScale[kSeekers];           /* 0x350 */
    union {
        s32 mIsBlocked;             /* 0x360  bit 0 of gMissilesFly in the last frame */
        f32 x360_;
    };
    u8 x364_[0xC];
    s32 mTime;                      /* 0x370 */
    s32 mLost;                      /* 0x374  frames for which the target is out of the middle */
    s32 mTrailNext;                 /* 0x378 */
    s32 mFlags;                     /* 0x37C */
    s32 mFrame;                     /* 0x380 */
    s32 mFrames;                    /* 0x384  of the layout's beginning */
    s32 mName;                      /* 0x388  for messages */
    s32 mLayout;                    /* 0x38C */
    s8 mState;                      /* 0x390 */
    u8 x394_[4];
    MenuFont* mTexts;               /* 0x398 */
    s32 mSightCount;                /* 0x39C  copied so far */
    s32 mSeekerCount;               /* 0x3A0 */
    s32 mTickCount;                 /* 0x3A4 */
    s32 mRungCount;                 /* 0x3A8 */
    void (*mUpdate)(struct StingerSight* self);         /* 0x3AC */
} StingerSight;
CHECK_OFFSETOF(StingerSight, mBest, 0x26C);
CHECK_OFFSETOF(StingerSight, mColor, 0x33C);
CHECK_SIZEOF(StingerSight, 0x3B0);

/* What it keeps in the fast memory from one target to the next. */
typedef struct SightWork {
    Matrix mMatrix;                 /* 0x00  the target's */
    Vec4 mPlace;                    /* 0x40 */
    Vec4 mScreen;                   /* 0x50  and on the screen */
    Vec4 mFoundAt;                  /* 0x60  mFound's */
    Pair mAt;                       /* 0x70 */
    f32 mScale;                     /* 0x78 */
    Target* mFound;                 /* 0x7C */
    Target* mIgnored;               /* 0x80  this one isn't taken, NULL: none */
    s32 mIsFound;                   /* 0x84  in this frame */
    s32 mIsNear;                    /* 0x88 */
} SightWork;

#define WORK ((SightWork*)gScratchpad)

extern s32 lbl_8057FFF0;            /* 1: nothing can be locked on */

static GXColor sGreen = {0xA0, 0xFA, 0x5A, 0x40};
static s32 sReach = 15;             /* pixels from the middle, for a target of the usual size: set by the script */


void fn_7F24E030(s32 isOff) {
    lbl_8057FFF0 = isOff;
}

static s32 SightMessage(void* data, s32 message, s32 value) {
    StingerSight* self = data;

    switch (message) {
    case kSightAimed:
        fn_7F2E57A0(self->mLayout, 0);
        self->mState = kSightAimed;
        break;
    case kSightHeld:
        fn_7F2E57A0(self->mLayout, 1);
        self->mState = kSightHeld;
        break;
    case 3:
        break;
    case 2:
    case 0xFF01:
        self->mActor.mFlags |= kActorEndedByOwner;
        ActorEnd(self);
        return 1;
    }
    return 0;
}

static s32 SightReadMessages(StingerSight* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    message += count - 1;
    while (--count >= 0) {
        if (message->mWords[0] == 1) {
            ActorEnd(self);
            return -1;
        }
        message--;
    }
    return 0;
}

/* Finds out where the target is, 0: not in the picture or nearer than a meter. */
static s32 SightLookAt(Target* target) {
    Vec4 offset;
    Vec4 way;

    if (target->mFlags & kTargetTurned) {
        MatrixApply(&target->mMatrix, &target->mOffset, &offset);
        WORK->mMatrix = target->mMatrix;
    } else {
        offset = target->mOffset;
        WORK->mMatrix = kIdentity;
    }
    PSVEC4Add(&target->mPosition, &offset, &WORK->mPlace);
    MatrixSetPlace(&WORK->mPlace, &WORK->mMatrix);
    if (ChannelSeesPoint(0, (Vec*)&WORK->mPlace, target->mSize.w) == 0) {
        return 0;
    }
    PointToScreen(&WORK->mScreen, &WORK->mPlace);
    WORK->mScreen.x = 512.0f * WORK->mScreen.x / 512.0f;
    WORK->mScreen.y = 384.0f * WORK->mScreen.y / 448.0f;
    PSVEC4Subtract(&WORK->mPlace, &gSnakePosition, &way);
    return !(PSVECMag(&way) < 1000.0f);
}

/* The frame goes around the target. */
static void SightPlaceFrame(Picture* sight, Target* target) {
    Vec4 middle;
    Vec4 least;
    Vec4 most;
    Vec4 size;
    PairBox* box;
    f32 length, scale;
    f32 dy, dx;
    f32 left, right, top, bottom;
    Picture* corner;

    WORK->mAt.x = WORK->mScreen.x;
    WORK->mAt.y = WORK->mScreen.y;
    fn_7F2E19C4(sight, &WORK->mAt);
    box = &sight->mChild->mChild->mBox;
    if (target->mFlags & kTargetFramed) {
        if (target->mFlags & kTargetTurned) {
            MatrixApply(&target->mMatrix, &target->mOffset, &middle);
            PSVEC4Add(&target->mPosition, &middle, &middle);
        } else {
            PSVEC4Add(&target->mPosition, &target->mOffset, &middle);
        }
        length = PSVECMag(&target->mSize);
        length *= 0.25f;
        size.x = size.y = size.z = length;
        size.w = 1.0f;
        PSVEC4Subtract(&middle, &size, &least);
        PointToScreen(&least, &least);
        PSVEC4Add(&middle, &size, &most);
        PointToScreen(&most, &most);
        dx = most.x - least.x;
        dy = most.y - least.y;
        length = sqrt(dx * dx + dy * dy);
        if (length < 28.0f) {
            length = 28.0f;
        }
        scale = 1.0f;
        box->mFrom.x = -length;
        box->mFrom.y = -length;
        box->mTo.x = length;
        box->mTo.y = length;
    } else {
        scale = VecDistance(&WORK->mPlace, &ViewGet(0)->mEye);
        WORK->mScale = 6.0f - scale / 2000.0f;
        if (WORK->mScale < 1.0f) {
            WORK->mScale = 1.0f;
        }
        scale = WORK->mScale;
    }
    sight->mChild->x20_ = scale;
    left = box->mFrom.x * scale - 8.0f;
    top = box->mFrom.y * scale;
    right = box->mTo.x * scale + 4.0f;
    bottom = box->mTo.y * scale - 4.0f;
    corner = sight->mChild->mNext;
    corner->mAt.x = left;
    corner->mAt.y = bottom;
    corner = corner->mNext;
    corner->mAt.x = left;
    corner->mAt.y = top;
    corner = corner->mNext;
    corner->mAt.x = right;
    corner->mAt.y = bottom;
    corner = corner->mNext;
    corner->mAt.x = right;
    corner->mAt.y = top;
    sight->mFlags &= ~kPictureUnseen;
}

static void SightColorFrame(Picture* box, Picture* corners, GXColor* color) {
    s32 i;
    Picture* corner;

    fn_7F2E1CA8(box, color->r, color->g, color->b, color->a);
    corner = corners;
    for (i = 0; i < 4; i++) {
        corner->r = color->r;
        corner->g = color->g;
        corner->b = color->b;
        corner->a = color->a / 2;
        corner = corner->mNext;
    }
}

/* Gives the target's frame a color; NULL: it has none. */
static Picture* SightColorTarget(StingerSight* self, Target* target, GXColor* color) {
    s32 i;

    if (target != NULL) {
        for (i = 0; i < kSights; i++) {
            if (self->mTargets[i] == target) {
                SightColorFrame(self->mSights[i]->mChild->mChild, self->mSights[i]->mChild->mNext, color);
                return self->mSights[i];
            }
        }
    }
    return NULL;
}

static Picture* SightOfTarget(StingerSight* self, Target* target) {
    s32 i;

    if (target != NULL) {
        for (i = 0; i < kSights; i++) {
            if (self->mTargets[i] == target) {
                return self->mSights[i];
            }
        }
    }
    return NULL;
}

static void SightColorMarks(Picture** marks, GXColor* color) {
    s32 i, k;

    for (i = 0; i < 4; i++) {
        for (k = 0; k < 2; k++) {
            marks[i]->mLine.mColors[k].r = color->r;
            marks[i]->mLine.mColors[k].g = color->g;
            marks[i]->mLine.mColors[k].b = color->b;
        }
    }
}

static void BestAdd(SightBest* best, s32 number, f32 x, f32 y, f32 distance) {
    if (best->mDistance > distance) {
        best->mDistance = distance;
        best->mNumber = number;
        best->mAt[0] = x;
        best->mAt[1] = y;
        best->mAt[2] = 0.0f;
        best->mAt[3] = 0.0f;
    }
}

static void BestClear(SightBest* best) {
    best->mDistance = FAR;
    best->mNumber = 255;
    *(Vec4*)best->mAt = lbl_7F493220;
}

#define MAX(a, b) ((a) > (b) ? (a) : (b))

/* How far the target is from the middle of the picture, FAR: it isn't taken. */
static f32 SightDistance(StingerSight* self, Target* target, s32 number) {
    Vec4 at;
    Vec4 way;
    Picture* sight;
    f32 size, reach, limit;

    at = WORK->mPlace;
    VecDistance(&at, &ViewGet(0)->mEye);
    if (target != NULL && (target->mFlags & kTargetFramed)) {
        sight = SightOfTarget(self, target);
        if (sight != NULL) {
            s32 width, height;

            width = sight->mBox.mTo.x - sight->mBox.mFrom.x;
            height = sight->mBox.mTo.y - sight->mBox.mFrom.y;
            size = MAX(width, height);
            size /= 36.0f;
            if (size < 1.0f) {
                size = 1.0f;
            }
        } else {
            size = 0.0f;
        }
        reach = sReach * size;
    } else {
        sight = SightOfTarget(self, target);
        if (sight != NULL) {
            s32 width, height;

            width = sight->mBox.mTo.x - sight->mBox.mFrom.x;
            height = sight->mBox.mTo.y - sight->mBox.mFrom.y;
            size = MAX(width, height);
            size /= 36.0f;
            size *= 7.0f - VecDistance(&WORK->mPlace, &ViewGet(0)->mEye) / 1800.0f;
            if (size < 1.0f) {
                size = 1.0f;
            }
        } else {
            size = 0.0f;
        }
        reach = sReach * size;
    }
    if (lbl_80580000 != NULL) {
        if (lbl_80580000 == target) {
            limit = 100.0f;
            at.x = 256.0f - WORK->mScreen.x;
            at.y = 192.0f - WORK->mScreen.y;
            at.z = 0.0f;
            at.w = 0.0f;
            if (at.x < -limit || at.x > limit || at.y < -limit || at.y > limit) {
                self->mLost++;
            } else {
                self->mLost = 0;
            }
            WORK->mIsNear = 1;
            if (at.x > -reach && at.x < reach && at.y > -reach && at.y < reach) {
                PSVEC4Subtract(&WORK->mPlace, &gSnakePosition, &way);
                BestAdd(&self->mBest, number, WORK->mScreen.x, WORK->mScreen.y, SqrtAbs(PSVECDotProduct(&way, &way)));
            }
            return SqrtAbs(PSVECDotProduct(&at, &at));
        }
        if (lbl_80580000->mFlags & kTargetPreferred) {
            return FAR;
        }
    }
    if ((gMissilesFly & 1) && lbl_80580000 != NULL && ((lbl_80580000->mFlags & kTargetPreferred) || !(target->mFlags & kTargetPreferred))) {
        return FAR;
    }
    at.x = 256.0f - WORK->mScreen.x;
    if ((self->mState & 0xFF) == kSightAimed) {
        at.y = 224.0f - WORK->mScreen.y - 64.0f;
    } else {
        at.y = 224.0f - WORK->mScreen.y - 32.0f;
    }
    at.z = 0.0f;
    at.w = 0.0f;
    if (at.x < -reach || at.x > reach || at.y < -reach || at.y > reach) {
        if (WORK->mIsNear != 1) {
            return FAR;
        }
    } else {
        PSVEC4Subtract(&WORK->mPlace, &gSnakePosition, &way);
        BestAdd(&self->mBest, number, WORK->mScreen.x, WORK->mScreen.y, SqrtAbs(PSVECDotProduct(&way, &way)));
    }
    WORK->mIsNear = 1;
    return SqrtAbs(PSVECDotProduct(&at, &at));
}

/* A small mark at the top goes to and fro. */
static void SightScan(StingerSight* self) {
    f32 goal;

    if (self->mScanLeft <= 0.0f) {
        goal = (s32)(440.0f * RandomBothWays());
        goal = goal < 244.0f ? 244.0f : goal;
        goal -= 20.0f * Random01();
        self->mScanLeft = 60.0f * Random01() + 20.0f;
        self->mScanStep = (goal - self->mScanAt) / self->mScanLeft;
    }
    self->mScan[0]->mLine.mFrom.x = 29.0f;
    self->mScan[0]->mLine.mFrom.y = 31.0f;
    self->mScan[0]->mLine.mTo.x = self->mScanAt;
    self->mScan[0]->mLine.mTo.y = 31.0f;
    self->mScan[1]->mLine.mFrom.x = self->mScanAt;
    self->mScan[1]->mLine.mFrom.y = 31.0f;
    self->mScan[1]->mLine.mTo.x = self->mScanAt;
    self->mScan[1]->mLine.mTo.y = 41.0f;
    self->mScanAt += self->mScanStep;
    if (self->mScanAt < 244.0f) {
        self->mScanAt = 244.0f;
        self->mScanLeft = 0.0f;
    } else {
        self->mScanLeft -= 1.0f;
    }
    self->mScan[0]->mFlags &= ~kPictureUnseen;
    self->mScan[1]->mFlags &= ~kPictureUnseen;
}

/* The numbers' font has 448 lines, the pictures 384. */
#define TICK_SCALE (384.0f / 448.0f)
#define TICK_FIRST (TICK_SCALE * 584.0f)
#define TICK_LAST (TICK_SCALE * -236.0f)

static void SightPlaceScales(StingerSight* self) {
    s32 i;

    for (i = 0; i < kRungs; i++) {
        self->mRungs[i]->mPlace.x = 0.0f;
        self->mRungs[i]->mPlace.y = 448 - i * 60;
    }
    for (i = 0; i < kTicks; i++) {
        self->mTickAt[i].mGoal = 384.0f / 448.0f * (584 - i * 41);
        self->mTickAt[i].mY = self->mTickAt[i].mGoal;
        self->mTicks[i]->mPlace.x = 0.0f;
        self->mTicks[i]->mPlace.y = 550 - i * 30;
    }
}

static void SightColorSeekers(StingerSight* self) {
    s32 i, k;
    f32 part = 1.0f;

    for (i = 0; i < kSeekers; i++) {
        Picture* line = self->mSeekers[i]->mChild;
        GXColor color = self->mColor;

        color.a = color.a * part;
        part -= 0.02;
        for (k = 0; k < 4; k++) {
            line->mLine.mColors[0] = color;
            line->mLine.mColors[1] = color;
            line = line->mNext;
            if (line == NULL) {
                break;
            }
        }
    }
}

/* The seeker waits in the middle, unseen. */
static void SightReset(StingerSight* self) {
    s32 i;

    self->mTrailNext = 1;
    self->mSeekers[0]->mPlace.x = 256.0f;
    self->mSeekers[0]->mPlace.y = 192.0f;
    for (i = 0; i < kSeekers; i++) {
        self->mTrail[i].x = 255.0f;
        self->mTrail[i].y = 255.0f;
        self->x360_ = 0.0f;                     /* mScale[i] is meant */
        self->mSeekers[i]->mFlags |= kPictureUnseen;
    }
    SightColorSeekers(self);
}

#define COPY(name, list, count, most, message)                          \
    first = fn_7F2E4FB0(self->mLayout, name);                           \
    for (i = self->count; i < (most); i++) {                            \
        self->list[i] = fn_7F2E20A8(first);                             \
        if (self->list[i] == NULL) {                                    \
            fn_7F275ECC(message);                                       \
            return -1;                                                  \
        }                                                               \
        self->count++;                                                  \
    }                                                                   \
    first->mFlags |= kPictureUnseen;

/* 0: it is ready. Before that it copies its pictures, a frame later than it could. */
static s32 SightPrepare(StingerSight* self) {
    Picture* first;
    s32 i;
    s32 name;
    s32 k;

    if (self->mFlags & kSightReady) {
        return 0;
    }
    if (self->mFlags & kSightCopies) {
        self->mFlags |= kSightCopying;
        self->mFlags &= ~kSightCopies;
        return -1;
    }
    first = fn_7F2E4FB0(self->mLayout, 0x60597E);
    SightColorFrame(first->mChild->mChild, first->mChild->mNext, &sGreen);
    for (k = self->mSightCount; k < kSights; k++) {
        self->mSights[k] = fn_7F2E20A8(first);
        if (self->mSights[k] == NULL) {
            fn_7F275ECC("sights");
            return -1;
        }
        self->mSightCount++;
    }
    first->mFlags |= kPictureUnseen;
    COPY(0x8439FE, mSeekers, mSeekerCount, kSeekers, "seeker")
    COPY(0x74701B, mRungs, mRungCount, kRungs, "mater_2")
    COPY(0x74701A, mTicks, mTickCount, kTicks, "mater_1")
    name = 0x22AEA0;
    for (i = 0; i < 2; name++, i++) {
        self->mScan[i] = fn_7F2E4FB0(self->mLayout, name);
    }
    SightPlaceScales(self);
    SightReset(self);
    self->mFlags |= kSightReady;
    self->mFlags &= ~kSightCopying;
    self->mTickBefore = ViewCamera(0)->mAngles;
    self->mCrossBefore = self->mTickBefore;
    return 0;
}

/* The three that trail behind the seeker fade, */
static void SightFadeTrail(StingerSight* self) {
    s32 i;
    Picture* line;

    for (i = 1; i < kSeekers; i++) {
        line = self->mSeekers[i]->mChild;
        while (line != NULL) {
            line->mLine.mColors[0].r >>= 1;
            line->mLine.mColors[0].g >>= 1;
            line->mLine.mColors[0].b >>= 1;
            line->mLine.mColors[0].a >>= 1;
            line->mLine.mColors[1].r >>= 1;
            line->mLine.mColors[1].g >>= 1;
            line->mLine.mColors[1].b >>= 1;
            line->mLine.mColors[1].a >>= 1;
            if (line->mLine.mColors[0].a == 0) {
                self->mTrail[i].x = 255.0f;
                self->mTrail[i].y = 255.0f;
                self->mScale[i] = 0.0f;
            }
            line = line->mNext;
        }
    }
    for (i = 1; i < kSeekers; i++) {
        self->mScale[i] += 0.2f;
        if (self->mScale[i] >= self->mScale[0]) {
            self->mTrail[i].x = 255.0f;
            self->mTrail[i].y = 255.0f;
            self->mScale[i] = 0.0f;
        }
    }
}

static void SightDrawNumbers(StingerSight* self) {
    char text[8];
    s32 i;

    if ((self->mState & 0xFF) == kSightAimed || (self->mFlags & kSightHidden)) {
        return;
    }
    if (self->mRungs[0]->mFlags & kPictureUnseen) {
        return;
    }
    for (i = 0; i < kTicks; i++) {
        sprintf(text, "%02d", i * 5 - 40);
        MenuTextPlace(self->mTexts, kNumber, 51, self->mTickAt[i].mY, 1);
        MenuTextColor(self->mTexts, kNumber, 0xF0, 0xF0, 0x78, 0x80);
        MenuTextDrawHalf(self->mTexts, kNumber, (u8*)text);
    }
}

/* The seeker goes to the target, and grows with it. */
static void SightFollow(StingerSight* self, GXColor* color) {
    Matrix at;
    Vec4 way;
    Pair* place;
    Pair* found;
    Vec4* from;
    Vec4* to;
    Target* target;
    Picture* sight;
    s32 i;
    f32 size, width, height;

    if (WORK->mFound != NULL && SightLookAt(WORK->mFound) == 0) {
        SightColorTarget(self, WORK->mFound, &sGreen);
        for (i = 0; i < kSeekers; i++) {
            self->mSeekers[i]->mFlags |= kPictureUnseen;
        }
        return;
    }
    place = &self->mSeekers[0]->mPlace;
    found = (Pair*)&WORK->mFoundAt;
    to = (Vec4*)place;
    from = (Vec4*)found;
    self->mTrail[self->mTrailNext] = *place;
    self->mScale[self->mTrailNext++] = self->mScale[0];
    if (self->mTrailNext >= kSeekers) {
        self->mTrailNext = 1;
    }
    self->mTime = 0;
    color->r = 0xFF;
    color->g = 5;
    color->b = 0;
    color->a = 0x80;
    if (lbl_80580000 != NULL) {
        *(Pair*)to = *found;
        SightColorTarget(self, lbl_80580000, color);
    } else {
        PSVEC4Subtract(from, to, &way);
        PSVEC4Scale(&way, &way, 1.0f);
        PSVEC4Add(to, &way, to);
        self->mBeep = 0;
    }
    target = WORK->mFound;
    lbl_80580000 = target;
    if (target != NULL && (target->mFlags & kTargetFramed)) {
        TransformSet(&target->mMatrix);
        TransformMove(&target->mOffset);
        TransformGet2(&at);
        WORK->mPlace = at.mRow[3];
        sight = SightOfTarget(self, lbl_80580000);
        if (sight != NULL) {
            PairBox* box = &sight->mChild->mChild->mBox;

            width = box->mTo.x - box->mFrom.x;
            height = box->mTo.y - box->mFrom.y;
            size = MAX(width, height) / 36.0f;
            WORK->mScale = MAX(size, 1.0f);
        } else {
            WORK->mScale = 0.0f;
        }
    } else {
        PSVEC4Add(&target->mPosition, &target->mOffset, &WORK->mPlace);
        size = VecDistance(&WORK->mPlace, &ViewGet(0)->mEye);
        size = 6.0f - size / 2000.0f;
        WORK->mScale = MAX(size, 1.0f);
    }
    self->mScale[0] += (WORK->mScale - self->mScale[0]) / 10.0f;
    self->mSeekers[0]->x20_ = self->mScale[0];
    self->mSeekers[0]->mFlags &= ~kPictureUnseen;
    for (i = 1; i < kSeekers; i++) {
        if (self->mTrail[i].x != 255.0f) {
            self->mSeekers[i]->mPlace = self->mTrail[i];
            self->mSeekers[i]->x20_ = self->mScale[i];
            self->mSeekers[i]->mFlags &= ~kPictureUnseen;
        }
    }
}

/* The box in the middle moves with the cross, no farther than that, and comes back. */
#define BOX_WAY 110.0f            /* how far the box may go, up and down less than that */
#define BOX_WAY_Y (BOX_WAY * 140.0f / 188.0f)

static void SightMoveBox(StingerSight* self, f32 x, f32 y) {
    self->mBox->mBox.mFrom.x += x;
    self->mBox->mBox.mFrom.y -= y;
    self->mBox->mBox.mTo.x += x;
    self->mBox->mBox.mTo.y -= y;
    if (x != 0.0f) {
        if (self->mBox->mBox.mFrom.x < 146.0f) {
            self->mBox->mBox.mFrom.x = 146.0f;
            self->mBox->mBox.mTo.x = 334.0f;
        }
        if (self->mBox->mBox.mTo.x > 366.0f) {
            self->mBox->mBox.mFrom.x = 178.0f;
            self->mBox->mBox.mTo.x = 366.0f;
        }
    }
    if (y != 0.0f) {
        if (self->mBox->mBox.mFrom.y < 192.0f - BOX_WAY_Y) {
            self->mBox->mBox.mFrom.y = 192.0f - BOX_WAY_Y;
            self->mBox->mBox.mTo.y = 192.0f - BOX_WAY_Y + 140.0f;
        }
        if (self->mBox->mBox.mTo.y > 192.0f + BOX_WAY_Y) {
            self->mBox->mBox.mFrom.y = 192.0f + BOX_WAY_Y - 140.0f;
            self->mBox->mBox.mTo.y = 192.0f + BOX_WAY_Y;
        }
    } else if (x == 0.0f) {
        f32 dx = (162.0f - self->mBox->mBox.mFrom.x) / 10.0f;
        f32 dy = (122.0f - self->mBox->mBox.mFrom.y) / 10.0f;

        self->mBox->mBox.mFrom.x += dx;
        self->mBox->mBox.mTo.x += dx;
        self->mBox->mBox.mFrom.y += dy;
        self->mBox->mBox.mTo.y += dy;
    }
    self->mBox->mFlags &= ~kPictureUnseen;
}

#define PI 3.1415927f
/* How far a point 20 pixels away goes for that angle, no more than 3 (the angle isn't in degrees, though the formula takes it for that). */
#define CROSS_STEP(angle) (2.0f * PI * 20.0f * (angle) / 360.0f)
#define CLAMP(x, low, high) ((x) < (low) ? (low) : (x) > (high) ? (high) : (x))

static void SightMoveCross(StingerSight* self) {
    Vec4 at;
    Vec4 way;
    f32 x, y;
    Camera* camera = ViewCamera(0);

    y = CROSS_STEP(camera->mAngles.x - self->mCrossBefore.x);
    y = CLAMP(y, -3.0f, 3.0f);
    x = CROSS_STEP(camera->mAngles.y - self->mCrossBefore.y);
    x = CLAMP(x, -3.0f, 3.0f);
    self->mCross->mPlace.x -= (s32)x;
    self->mCross->mPlace.y += (s32)y;
    self->mCrossBefore = camera->mAngles;
    if (x != 0.0f) {
        if (self->mCross->mPlace.x < -20.0f) {
            self->mCross->mPlace.x = -20.0f;
        }
        if (self->mCross->mPlace.x > 20.0f) {
            self->mCross->mPlace.x = 20.0f;
        }
    }
    if (y != 0.0f) {
        if (self->mCross->mPlace.y < -20.0f) {
            self->mCross->mPlace.y = -20.0f;
        }
        if (self->mCross->mPlace.y > 20.0f) {
            self->mCross->mPlace.y = 20.0f;
        }
    }
    at.x = self->mCross->mPlace.x;
    at.y = self->mCross->mPlace.y;
    at.z = 0.0f;
    at.w = 0.0f;
    PSVEC4Subtract(&at, &self->mCrossAt, &way);
    PSVEC4Scale(&way, &way, 0.1f);
    PSVEC4Add(&self->mCrossAt, &way, &self->mCrossAt);
    self->mCross2->mPlace.x = self->mCrossAt.x;
    if (self->mCrossAt.y < self->mCross->mPlace.y) {
        self->mCrossAt.y = self->mCross->mPlace.y;
    }
    self->mCross2->mPlace.y = self->mCrossAt.y;
    y *= 0.5f;
    x *= 0.5f;
    SightMoveBox(self, x, y);
    if (x == 0.0f && y == 0.0f) {
        self->mCross->mPlace.x -= self->mCross->mPlace.x / 10.0f;
        self->mCross->mPlace.y -= self->mCross->mPlace.y / 10.0f;
    }
    self->mCross->mFlags &= ~kPictureUnseen;
    self->mCross2->mFlags &= ~kPictureUnseen;
}

#define SIGN(x) ((x) < 0.0f ? -1 : 1)

static void SightMoveScales(StingerSight* self) {
    s32 i;
    f32 step, y;
    Camera* camera = ViewCamera(0);

    step = camera->mAngles.x - self->mTickBefore.x;
    step *= 1.0f / 1024.0f;
    step = 2.0f * PI * 4000.0f * step / 360.0f;
    if (SIGN(step) < 0) {
        if (step < -20.0f) {
            step = -20.0f;
        }
    } else {
        if (step > 20.0f) {
            step = 20.0f;
        }
    }
    self->mTickBefore = camera->mAngles;
    for (i = 0; i < kRungs; i++) {
        self->mRungs[i]->mPlace.y += step;
        self->mRungs[i]->mFlags &= ~kPictureUnseen;
        if (self->mRungs[i]->mPlace.y < -152.0f) {
            self->mRungs[i]->mPlace.y = 448.0f + (self->mRungs[i]->mPlace.y - -152.0f);
            self->mRungs[i]->mPlace.y = 448.0f + self->mRungs[i]->mPlace.y - -152.0f;
            self->mRungs[i]->mPlace.y -= -600.0f;
            self->mRungs[i]->mPlace.y += 600.0f;
        }
        if (self->mRungs[i]->mPlace.y > 448.0f) {
            self->mRungs[i]->mPlace.y = -152.0f + (self->mRungs[i]->mPlace.y - 448.0f);
        }
    }
    for (i = 0; i < kTicks; i++) {
        self->mTickAt[i].mGoal += step / TICK_SCALE;
        if (self->mTickAt[i].mY < TICK_LAST) {
            self->mTickAt[i].mGoal = TICK_FIRST + (self->mTickAt[i].mGoal - TICK_LAST);
            self->mTickAt[i].mY = self->mTickAt[i].mGoal;
        }
        if (self->mTickAt[i].mY > TICK_FIRST) {
            self->mTickAt[i].mGoal = TICK_LAST + (self->mTickAt[i].mGoal - TICK_FIRST);
            self->mTickAt[i].mY = self->mTickAt[i].mGoal;
        }
        self->mTickAt[i].mY += (self->mTickAt[i].mGoal - self->mTickAt[i].mY) / 10.0f;
        y = self->mTickAt[i].mY + 6.0f;
        y *= TICK_SCALE;
        self->mTicks[i]->mPlace.y = y;
        self->mTicks[i]->mFlags &= ~kPictureUnseen;
    }
}

#define SET_GREEN(color)    \
    (color).r = 0xA0;       \
    (color).g = 0xFA;       \
    (color).b = 0x5A;       \
    (color).a = 0x30;

static void SightLook(StingerSight* self) {
    f32 least = 65535.0f;
    f32 leastPreferred = least;
    f32 distance;
    Target* target;
    Target* next;
    s32 isThere;
    Target* before;
    s32 number, i;

    if (lbl_8057FFF0 != 0) {
        lbl_80580000 = NULL;
        self->mLost = 0;
    }
    if (SightPrepare(self) < 0) {
        return;
    }
    BestClear(&self->mBest);
    SightDrawNumbers(self);
    if (gPause & 6) {
        return;
    }
    before = lbl_80580000;
    for (i = 0; i < kSights; i++) {
        self->mTargets[i] = NULL;
    }
    if (before != NULL && !(gMissilesFly & 1) && ++self->mLost > 60) {
        SightColorTarget(self, lbl_80580000, &sGreen);
        before = NULL;
        lbl_80580000 = NULL;
        WORK->mIsNear = 0;
        self->mIsBlocked = 0;
        self->mLost = 0;
    }
    WORK->mFound = before;
    WORK->mIsFound = 0;
    number = 0;
    next = TargetsFirst();
    for (i = 0; i < kSights; i++) {
        self->mSights[i]->mFlags |= kPictureUnseen;
    }
    while (next != NULL && !(self->mFlags & kSightHidden) && number < kSights) {
        target = next;
        next = target->mNext;
        if ((target->mFlags & kTargetSeen) && (target->mMap & gTextureSet) && (u32)target->mSide != 1 && SightLookAt(target)) {
            self->mTargets[number] = target;
            distance = SightDistance(self, target, number);
            if (distance != FAR && WORK->mIsNear == 1) {
                if (WORK->mFound != NULL && (WORK->mFound->mFlags & kTargetPreferred)) {
                    if ((target->mFlags & kTargetPreferred) && leastPreferred > distance && target != WORK->mIgnored) {
                        leastPreferred = distance;
                        WORK->mFound = target;
                        WORK->mIsFound = 1;
                        WORK->mFoundAt = WORK->mScreen;
                        if (least > distance) {
                            least = distance;
                        }
                    }
                } else if (least > distance && target != WORK->mIgnored) {
                    WORK->mFound = target;
                    WORK->mIsFound = 1;
                    WORK->mIsNear = 0;
                    if (number == self->mBest.mNumber || self->mBest.mNumber == 255) {
                        WORK->mFoundAt = WORK->mScreen;
                    }
                    if (target->mFlags & kTargetPreferred) {
                        leastPreferred = distance;
                        least = distance;
                    } else {
                        least = distance;
                    }
                }
            }
            SightPlaceFrame(self->mSights[number], target);
            SightColorTarget(self, target, &sGreen);
            number++;
        }
    }
    if (!GameStatus(0x10) && !(self->mFlags & kSightHidden)) {
        if (self->mBeep < 0) {
            if (lbl_80580000 != NULL) {
                self->mBeep = 2;
            } else {
                self->mBeep = 30;
            }
            SoundPlayAt(79, &lbl_7F493220, 1);
        } else {
            self->mBeep--;
        }
    }
    if (WORK->mFound != NULL && before != WORK->mFound) {
        SET_GREEN(self->mColor)
        self->mLost = 0;
        self->mIsBlocked = 0;
        WORK->mIsNear = 0;
    }
    if ((least != 65535.0f || self->mLost > 0) && lbl_8057FFF0 == 0) {
        if (self->mBest.mNumber != 255) {
            lbl_80580000 = WORK->mFound = self->mTargets[self->mBest.mNumber];
            WORK->mFoundAt.x = self->mBest.mAt[0];
            WORK->mFoundAt.y = self->mBest.mAt[1];
            WORK->mIsFound = 1;
            WORK->mIsNear = 0;
        }
        SightFollow(self, &self->mColor);
        SightColorMarks(self->mMarks, &self->mColor);
        SightColorSeekers(self);
        SightFadeTrail(self);
    } else {
        SET_GREEN(self->mColor)
        WORK->mIsNear = 0;
        self->mIsBlocked = 0;
        SightReset(self);
    }
    if (WORK->mFound != NULL && WORK->mIsFound == 0) {
        isThere = 0;
        target = TargetsFirst();
        while (target != NULL) {
            Target* this = target;

            target = target->mNext;
            if (this == WORK->mFound) {
                isThere = 1;
                break;
            }
        }
        if (!isThere) {
            WORK->mFound = NULL;
            WORK->mIsNear = 0;
        }
    }
    SightMoveCross(self);
    SightMoveScales(self);
    SightScan(self);
    if (WORK->mFound != NULL && (WORK->mFound->mFlags & (kTargetOff | 0x100))) {
        SET_GREEN(self->mColor)
        self->mLost = 0;
        self->mIsBlocked = 0;
        SightColorTarget(self, lbl_80580000, &sGreen);
        WORK->mFound = NULL;
        lbl_80580000 = NULL;
        SightReset(self);
        self->mSeekers[0]->mFlags |= kPictureUnseen;
    }
    if (!(gMissilesFly & 1) && self->mIsBlocked != 0) {
        SightColorTarget(self, lbl_80580000, &sGreen);
        lbl_80580000 = NULL;
        WORK->mFound = NULL;
        self->mLost = 0;
        self->mIsBlocked = 0;
        WORK->mIsNear = 0;
        SET_GREEN(self->mColor)
        SightColorMarks(self->mMarks, &self->mColor);
        SightReset(self);
    } else {
        self->mIsBlocked = gMissilesFly & 1;
    }
    self->mTime++;
    if (lbl_8057FFF0 != 0) {
        lbl_80580000 = NULL;
        self->mLost = 0;
    }
}

static void SightRun(StingerSight* self) {
    SightLook(self);
}

static void SightShift(StingerSight* self) {
    fn_7F2E4FB0(self->mLayout, 0x6C8A7F)->mPlace.y += 256.0f;
    fn_7F2E4FB0(self->mLayout, 0x6C8A6D)->mPlace.y += 256.0f;
}

static s32 SightOpen(StingerSight* self) {
    if (gPause & 6) {
        return -1;
    }
    if (self->mFrame < self->mFrames) {
        fn_7F2E4DE4(self->mLayout, self->mFrame);
        self->mFrame++;
    } else if (fn_7F2E50A0(self->mLayout) == 0) {
        SightShift(self);
        self->mUpdate = SightRun;
        return 0;
    }
    return 0;
}

s32 fn_7F2509BC(s32 layout, s32 isHidden) {
    if (SituationFlagsGet(0x8000) || isHidden == 1) {
        fn_7F2E57A0(layout, 0);
        return -1;
    }
    fn_7F2E57A0(layout, 1);
    return 1;
}

static void SightUpdate(StingerSight* self) {
    if (fn_7F2509BC(self->mLayout, (u8)self->mState >> 3 & 1) > 0) {
        self->mFlags &= ~kSightHidden;
    } else if (!(self->mState & kSightAimed)) {
        self->mFlags |= kSightHidden;
        if (lbl_80580000 != NULL) {
            SightColorTarget(self, lbl_80580000, &sGreen);
            lbl_80580000 = NULL;
            WORK->mFound = NULL;
            self->mLost = 0;
            self->mIsBlocked = 0;
            WORK->mIsNear = 0;
            SET_GREEN(self->mColor)
            SightColorMarks(self->mMarks, &self->mColor);
            SightReset(self);
        }
    }
    if (SightReadMessages(self) < 0) {
        return;
    }
    if (SituationFlagsGet(0x10)) {
        fn_7F2E57A0(self->mLayout, 0);
    }
    self->mUpdate(self);
}

static void SightEnd(StingerSight* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

static s32 SightInit(StingerSight* self) {
    s32 layout, name, i;

    lbl_8057FFF0 = 0;
    ActorSetMessage(self, SightMessage);
    self->mLayout = -1;
    layout = fn_7F2E4AE4(0x1DAE7, 0, 0, 0);
    if (layout < 0) {
        return -1;
    }
    self->mLayout = layout;
    self->mCross = fn_7F2E4FB0(layout, 0x6C8A7F);
    self->mCross2 = fn_7F2E4FB0(layout, 0x6C8A6D);
    self->mBox = fn_7F2E4FB0(layout, 0xF26E19);
    name = 0x84331D;
    for (i = 0; i < 4; i++) {
        self->mMarks[i] = fn_7F2E4FB0(layout, name);
        name++;
    }
    self->x188_ = fn_7F2E4FB0(layout, 0x7778F4);
    name = 0x33CAB1;
    for (i = 0; i < 4; name++, i++) {
        self->x18c_[i] = fn_7F2E4FB0(layout, name);
    }
    self->mFlags = kSightCopies;
    self->mColor.r = 0xB4;
    self->mColor.g = 0xFA;
    self->mColor.b = 0xA0;
    self->mScanAt = 29.0f;
    self->mBeep = 60;
    lbl_80580000 = NULL;
    WORK->mIgnored = NULL;
    BestClear(&self->mBest);
    self->mFrames = fn_7F2E4BD0(self->mLayout);
    self->mFrame = 0;
    self->mUpdate = (void (*)(StingerSight*))SightOpen;
    self->mTexts = NewMenuTexts(0x1800, 0x80E1, 4, 0x90);
    if (self->mTexts == NULL) {
        return -1;
    }
    ActorLink(self, self->mTexts);
    return 0;
}

void* fn_7F250D68(s32 name) {
    StingerSight* self = ActorNew(10, 0x2000, sizeof(StingerSight), 0x20);

    if (self != NULL) {
        self->mName = name;
        ActorSetFuncs(self, (ActorFunc)SightUpdate, (ActorFunc)SightEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SightInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* The script's command that sets how near the middle a target has to be. */
s32 SightCommand(void) {
    sReach = ScriptNumber('l', 15);
}
