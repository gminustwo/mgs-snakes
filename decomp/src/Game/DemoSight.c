#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/System.h"
#include "Game/Camera.h"
#include "Game/DemoEffects.h"
#include "Game/Layout.h"
#include "Game/MenuFont.h"
#include "Game/Picture.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* For a cutscene: the display of a sight over the picture. Two crosses and a mark at the bottom lag behind when the camera turns, a scale at the
   left goes up and down with its pitch, and numbers run through at the right: they are read from the program's own code. */

enum {
    kTicks = 72,                    /* the scale's lines */
    kTexts = 36,                    /* and numbers */
    kRows = 20,                     /* of running numbers */
    kFont = 2,
    kNumbers = 0x80000              /* words */
};

enum { kSightIsHidden = 8 };

/* What a picture of the kind kPictureLine has. */
typedef struct SightLine {
    u8 x00_[0x24];
    Pair mFrom, mTo;                /* 0x24 */
    u8 mColor1[4];                  /* 0x34  red, green, blue, alpha */
    u8 mColor2[4];                  /* 0x38 */
} SightLine;
CHECK_OFFSETOF(SightLine, mColor2, 0x38);

typedef struct DemoSight {
    Actor mActor;                   /* 0x000 */
    s32 mLayout;                    /* 0x030 */
    s32 mFrames;                    /* 0x034  of the layout's beginning */
    s32 mFrame;                     /* 0x038 */
    u8 x3c_[4];
    Camera* mCamera;                /* 0x040 */
    Angles mBefore;                 /* 0x044  the camera's in the last frame */
    s32 mPaceLeft;                  /* 0x04C  frames until mPace changes */
    s32 mPace;                      /* 0x050  how fast the numbers run */
    Picture* mCross;                /* 0x054 */
    Picture* mCross2;               /* 0x058  goes less far */
    Picture* mBottom;               /* 0x05C */
    SightLine* mTicks[kTicks];      /* 0x060 */
    u32* mNumbers;                  /* 0x180 */
    s32 mScroll;                    /* 0x184  pixels */
    s32 mFirst;                     /* 0x188 */
    s32 mRead;                      /* 0x18C */
    s32 mFlags;                     /* 0x190 */
    MenuFont* mTexts;               /* 0x194 */
    s32 (*mUpdate)(struct DemoSight* self);         /* 0x198 */
} DemoSight;
CHECK_SIZEOF(DemoSight, 0x19C);

void fn_80006954(void);             /* does nothing; the numbers begin here */

#define SIGN(x) ((x) < 0.0f ? -1 : 1)

static void DemoSightScale(DemoSight* self) {
    char text[8];
    s32 y, middle, number, i, alpha;

    if (self->mFlags & kSightIsHidden) {
        return;
    }
    middle = 180.0f * (self->mCamera->mAngles.x / 1024.0f);
    y = middle - 230;
    number = -180;
    for (i = 0; i < kTexts; i++) {
        if (y < 200) {
            alpha = 255 - (s32)(255.0f * ((200 - y) / 140.0f));
        } else {
            alpha = 255 - (s32)(255.0f * ((y - 200) / 140.0f));
        }
        if (alpha > 0) {
            if (number == 0) {
                sprintf(text, "   %d", number);
            } else if (number >= 100 || number < 0 && number > -100) {
                sprintf(text, " %d", number);
            } else if (number <= -100) {
                sprintf(text, "%d", number);
            } else if (number < -100) {         /* never */
                sprintf(text, " %d", number);
            } else {
                sprintf(text, "  %d", number);
            }
            MenuTextPlace(self->mTexts, kFont, 60, y, 0);
            MenuTextColor(self->mTexts, kFont, 255, 213, 45, alpha);
            MenuTextDrawHalf(self->mTexts, kFont, (u8*)text);
        }
        y += 24;
        number += 10;
    }
    y = middle - 191;
    for (i = 0; i < kTicks; i++) {
        if (y < 170) {
            alpha = 255 - (s32)(255.0f * ((170 - y) / 100.0f));
        } else {
            alpha = 255 - (s32)(255.0f * ((y - 170) / 90.0f));
        }
        if (alpha < 0) {
            alpha = 0;
        }
        self->mTicks[i]->mColor1[3] = alpha / 2;
        self->mTicks[i]->mColor2[3] = alpha / 2;
        self->mTicks[i]->mFrom.x = 96.0f;
        self->mTicks[i]->mTo.x = 103.0f;
        self->mTicks[i]->mFrom.y = y;
        self->mTicks[i]->mTo.y = y;
        y += 10;
    }
}

static void DemoSightNumbers(DemoSight* self) {
    u32* words;
    char text[24];
    s32 y, alpha, i;

    if (self->mFlags & kSightIsHidden) {
        return;
    }
    if (self->mPaceLeft <= 0) {
        self->mPaceLeft = rand() % 5 + 5;
        self->mPace = rand() % 2 + 1;
    }
    self->mPaceLeft--;
    self->mScroll -= self->mPace;
    if (self->mScroll < 0) {
        self->mScroll = 14;
        self->mFirst += 2;
        if (self->mFirst > kNumbers) {
            self->mFirst = 0;
        }
    }
    words = self->mNumbers + self->mFirst;
    words = self->mNumbers;
    words += self->mFirst;
    words = (u32*)(((u32)words + 31) & ~31);
    y = self->mScroll + 70;
    for (i = 0; i < kRows; i++) {
        s32 b, a;

        if (y < 200) {
            alpha = 255 - (s32)(255.0f * ((200 - y) / 140.0f));
        } else {
            alpha = 255 - (s32)(255.0f * ((y - 200) / 140.0f));
        }
        a = *words++ & 0x7FF;
        b = *words++ & 0x7FF;
        self->mRead += 2;
        if (self->mRead + self->mFirst > kNumbers) {
            self->mRead = 0;
            words = (u32*)(((u32)self->mNumbers + 31) & ~31);
        }
        if (alpha > 0) {
            sprintf(text, "VEC_COORD %03d %03d", a, b);
            MenuTextPlace(self->mTexts, kFont, 360, y, 0);
            MenuTextColor(self->mTexts, kFont, 255, 213, 45, alpha);
            MenuTextDrawHalf(self->mTexts, kFont, (u8*)text);
        }
        y += 14;
    }
}

static void DemoSightPlace(DemoSight* self) {
    char text[16];

    if (self->mFlags & kSightIsHidden) {
        return;
    }
    sprintf(text, "%04d %04d", (s32)self->mCamera->mTarget.x & 0x7FF, (s32)self->mCamera->mTarget.y & 0x7FF);
    MenuTextPlace(self->mTexts, kFont, 140, 315, 0);
    MenuTextColor(self->mTexts, kFont, 255, 213, 45, 100);
    MenuTextDrawHalf(self->mTexts, kFont, (u8*)text);
}

static void DemoSightMoveBottom(DemoSight* self) {
    Vec4 v;                         /* y: how far the camera turned, degrees; z: how far this moves */
    Vec4 way;
    Vec4 to;

    v.y = self->mCamera->mAngles.y - self->mBefore.y;
    v.y *= 360.0f / 4096.0f;
    v.z = 2.0f * 3.1415927f * (60.0f * self->mCamera->mZoom) * v.y / 360.0f;
    if (SIGN(v.z) < 0) {
        if (v.z < -4.0f) {
            v.z = -4.0f;
        }
    } else {
        if (v.z > 4.0f) {
            v.z = 4.0f;
        }
    }
    self->mBottom->mWidth += v.z;
    if (self->mBottom->mWidth < -61.0f) {
        self->mBottom->mWidth = -61.0f;
    } else if (self->mBottom->mWidth > 63.0f) {
        self->mBottom->mWidth = 63.0f;
    }
    if (v.z == 0.0f) {
        if (self->mBottom->mWidth < 0.0f) {
            to.x = -1.0f;
            to.y = 0.0f;
            to.z = 0.0f;
            to.w = 0.0f;
        } else {
            to.x = 1.0f;
            to.y = 0.0f;
            to.z = 0.0f;
            to.w = 0.0f;
        }
        v.x = self->mBottom->mWidth;
        v.y = 0.0f;
        v.z = 0.0f;
        v.w = 0.0f;
        PSVEC4Subtract(&to, &v, &way);
        PSVEC4Scale(&way, &way, 1.0f / 3.0f);
        self->mBottom->mWidth += way.x;
    }
    if (self->mBottom->mWidth == 0.0f) {
        self->mBottom->mWidth = 1.0f;
    }
}

/* One of the crosses: it goes the other way when the camera turns, and comes back when that stands still. */
#define SIGHT_MOVE(cross, most, maxX, maxY, part)                                                               \
    Vec4 v;                         /* x, y: how far the camera turned, degrees; z, w: how far this moves */    \
    Vec4 way;                                                                                                   \
    Vec4 to;                                                                                                    \
                                                                                                                \
    v.x = self->mCamera->mAngles.x - self->mBefore.x;                                                           \
    v.y = self->mCamera->mAngles.y - self->mBefore.y;                                                           \
    v.x *= 360.0f / 4096.0f;                                                                                    \
    v.y *= 360.0f / 4096.0f;                                                                                    \
    v.z = 2.0f * 3.1415927f * (60.0f * self->mCamera->mZoom) * v.y / 360.0f;                                    \
    v.w = 2.0f * 3.1415927f * (60.0f * self->mCamera->mZoom) * v.x / 360.0f;                                    \
    if (SIGN(v.z) < 0) {                                                                                        \
        if (v.z < -(most)) {                                                                                    \
            v.z = -(most);                                                                                      \
        }                                                                                                       \
    } else {                                                                                                    \
        if (v.z > (most)) {                                                                                     \
            v.z = (most);                                                                                       \
        }                                                                                                       \
    }                                                                                                           \
    if (SIGN(v.w) < 0) {                                                                                        \
        if (v.w < -(most)) {                                                                                    \
            v.w = -(most);                                                                                      \
        }                                                                                                       \
    } else {                                                                                                    \
        if (v.w > (most)) {                                                                                     \
            v.w = (most);                                                                                       \
        }                                                                                                       \
    }                                                                                                           \
    (cross)->mPlace.x -= v.z;                                                                                   \
    (cross)->mPlace.y += v.w;                                                                                   \
    if ((cross)->mPlace.x < -(maxX)) {                                                                          \
        (cross)->mPlace.x = -(maxX);                                                                            \
        (cross)->mPlace.x = -(maxX);                                                                            \
    } else if ((cross)->mPlace.x > (maxX)) {                                                                    \
        (cross)->mPlace.x = (maxX);                                                                             \
        (cross)->mPlace.x = (maxX);                                                                             \
    }                                                                                                           \
    if ((cross)->mPlace.y < -(maxY)) {                                                                          \
        (cross)->mPlace.y = -(maxY);                                                                            \
        (cross)->mPlace.y = -(maxY);                                                                            \
    } else if ((cross)->mPlace.y > (maxY)) {                                                                    \
        (cross)->mPlace.y = (maxY);                                                                             \
        (cross)->mPlace.y = (maxY);                                                                             \
    }                                                                                                           \
    if (v.z == 0.0f && v.w == 0.0f) {                                                                           \
        v.x = (cross)->mPlace.x;                                                                                \
        v.y = (cross)->mPlace.y;                                                                                \
        v.z = 0.0f;                                                                                             \
        v.w = 0.0f;                                                                                             \
        to.x = 0.0f;                                                                                            \
        to.y = 0.0f;                                                                                            \
        to.z = 0.0f;                                                                                            \
        to.w = 0.0f;                                                                                            \
        PSVEC4Subtract(&to, &v, &way);                                                                          \
        PSVEC4Scale(&way, &way, (part));                                                                        \
        (cross)->mPlace.x += way.x;                                                                             \
        (cross)->mPlace.y += way.y;                                                                             \
    }

static void DemoSightMoveCross(DemoSight* self) {
    SIGHT_MOVE(self->mCross, 4.0f, 104.0f, 97.0f, 1.0f / 6.0f)
}

static void DemoSightMoveCross2(DemoSight* self) {
    SIGHT_MOVE(self->mCross2, 1.0f, 50.0f, 20.0f, 0.25f)
}

static s32 DemoSightFindPictures(DemoSight* self) {
    char name[20];
    s32 i;

    self->mCross = fn_7F2E4FB0(self->mLayout, 0xC34D77);
    if (self->mCross == NULL) {
        fn_7F275ECC("center_dot_t");
        return -1;
    }
    self->mCross2 = fn_7F2E4FB0(self->mLayout, 0x809467);
    if (self->mCross2 == NULL) {
        fn_7F275ECC("center_dot_t");
        return -1;
    }
    self->mBottom = fn_7F2E4FB0(self->mLayout, 0x6A7266);
    if (self->mBottom == NULL) {
        fn_7F275ECC("bottom_meter");
        return -1;
    }
    for (i = 0; i < kTicks; i++) {
        s32 hash;

        sprintf(name, "left_meter_tic-%d", i);
        hash = NameHash(name);
        self->mTicks[i] = (SightLine*)fn_7F2E4FB0(self->mLayout, hash);
        self->mTicks[i]->mFrom.x = 96.0f;
        self->mTicks[i]->mTo.x = 103.0f;
        self->mTicks[i]->mColor1[3] = 0;
        self->mTicks[i]->mColor2[3] = 0;
        if (self->mTicks[i] == NULL) {          /* too late */
            fn_7F275ECC("bottom_meter");
            return -1;
        }
    }
    return 1;
}

static s32 DemoSightRun(DemoSight* self) {
    self->mCamera = ViewCamera(0);
    DemoSightMoveCross2(self);
    DemoSightMoveCross(self);
    DemoSightMoveBottom(self);
    DemoSightPlace(self);
    DemoSightNumbers(self);
    DemoSightScale(self);
    self->mBefore = self->mCamera->mAngles;
    return 0;
}

static s32 DemoSightOpen(DemoSight* self) {
    if (gPause & 6) {
        return -1;
    }
    if (self->mFrame < self->mFrames) {
        fn_7F2E4DE4(self->mLayout, self->mFrame);
        self->mFrame++;
    } else if (fn_7F2E50A0(self->mLayout) == 0) {
        self->mFrame = fn_7F2E4DE4(self->mLayout, 0);
        if (DemoSightFindPictures(self) >= 0) {
            self->mUpdate = DemoSightRun;
        }
    }
    return 0;
}

static s32 DemoSightUpdate(DemoSight* self) {
    Picture* all;

    self->mUpdate(self);
    if (self->mFlags & kSightIsHidden) {
        all = fn_7F2E4FB0(self->mLayout, 0x2A4634);
        if (all == NULL) {
            fn_7F275ECC("Visible Invisible No Control");
            return 0;
        }
        all->mFlags |= kPictureUnseen;
    }
    return 0;
}

static void DemoSightEnd(DemoSight* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

static s32 DemoSightInit(DemoSight* self) {
    s32 layout;

    self->mLayout = -1;
    layout = fn_7F2E4AE4(0x974F6B, 0, 0, 0);
    if (layout < 0) {
        return -1;
    }
    self->mLayout = layout;
    self->mNumbers = (u32*)fn_80006954;
    self->mScroll = 14;
    self->mRead = 0;
    self->mPaceLeft = 0;
    self->mFrames = fn_7F2E4BD0(self->mLayout);
    self->mFrame = 0;
    self->mUpdate = DemoSightOpen;
    self->mFlags = 4;
    if (GameStatus(0x78000000)) {
        self->mTexts = NewMenuTexts(0x2000, 0x80E1, 4, 0x90);
    } else {
        self->mTexts = NewMenuTexts(0x2000, 2, 2, 0);
    }
    if (self->mTexts == NULL) {
        fn_7F275ECC("menu print");
        return -1;
    }
    ActorLink(self, self->mTexts);
    return 0;
}

static s32 DemoSightMessage(DemoSight* self, s32 message, s32 value) {
    Picture* all;

    switch (message) {
    case 0:
        self->mFlags &= ~kSightIsHidden;
        all = fn_7F2E4FB0(self->mLayout, 0x2A4634);
        if (all == NULL) {
            fn_7F275ECC("Visible Invisible No Control");
            return 0;
        }
        all->mFlags &= ~kPictureUnseen;
        break;
    case 1:
        self->mFlags |= kSightIsHidden;
        all = fn_7F2E4FB0(self->mLayout, 0x2A4634);
        if (all == NULL) {
            fn_7F275ECC("Visible Invisible No Control");
            return 0;
        }
        all->mFlags |= kPictureUnseen;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewDemoSight(void) {
    DemoSight* self = ActorNew(10, 0x2000, sizeof(DemoSight), 0x20);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DemoSightUpdate, (ActorFunc)DemoSightEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (DemoSightInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)DemoSightMessage);
    }
    return self;
}
