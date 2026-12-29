#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Engine/System.h"
#include "Game/Camera.h"
#include "Game/Layout.h"
#include "Game/MantisBoss.h"
#include "Game/MenuFont.h"
#include "Game/SceneThings.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"
#include "Sdk/OS.h"

/* A view through a scope in a cutscene: its pictures come from a layout file, and a crosshair, two arrows, a scale and some numbers
   follow the camera's turns. */

enum { kScopeMarks = 16 };

typedef struct ScopeMark {
    s32 x0_;
    f32 mX;                         /* 0x04  pixels */
    u8 x8_[0x1C];
} ScopeMark;
CHECK_SIZEOF(ScopeMark, 0x24);

typedef struct Scope {
    Actor mActor;                   /* 0x000 */
    s32 mLayout;                    /* 0x030  -1: none */
    s32 mFrames;                    /* 0x034  the layout's */
    s32 mFrame;                     /* 0x038 */
    u8 x3c_[4];
    Camera* mCamera;                /* 0x040 */
    Angles mAngles;                 /* 0x044  the camera's in the last frame */
    MantisPicture* mCross;          /* 0x04C */
    MantisPicture* mUpper;          /* 0x050  the arrow that runs along the top */
    MantisPicture* mRight;          /* 0x054  and the one on the right */
    f32 mDigits;                    /* 0x058  what the zoom shows behind its point: random */
    f32 mDigitsAge;                 /* 0x05C  frames */
    ScopeMark mMarks[kScopeMarks];  /* 0x060  numbers on a scale that goes round */
    s32 mFlags;                     /* 0x2A0  8: hidden */
    MenuFont* mTexts;               /* 0x2A4 */
    s32 (*mRun)(struct Scope* self);    /* 0x2A8 */
} Scope;
CHECK_SIZEOF(Scope, 0x2AC);

enum { kScopeHidden = 8, kPictureHidden = 0x8000 };
enum {                              /* names of the layout's pictures */
    kPictureCross = 0xC243BF, kPictureUpper = 0x3F652A, kPictureRight = 0xBC18C, kPictureAll = 0x2A4634
};

#define DEGREES (360.0f / 4096.0f)

/* no farther from 0 than that */
#define CLAMP_BOTH(x, most)                 \
    if (((x) < 0.0f ? -1 : 1) < 0) {        \
        if ((x) < -(most)) {                \
            (x) = -(most);                  \
        }                                   \
    } else {                                \
        if ((x) > (most)) {                 \
            (x) = (most);                   \
        }                                   \
    }

static void ScopeDrawScale(Scope* self) {
    char text[8];
    f32 turn;
    f32 step;
    f32 y;
    s32 i, alpha;

    if (!(self->mFlags & kScopeHidden)) {
        turn = self->mCamera->mAngles.y - self->mAngles.y;
        turn *= DEGREES;
        step = 200.0f * 3.1415927f * turn / 360.0f;
        CLAMP_BOTH(step, 4.0f);
        MenuTextBlendCommon(0x48);
        y = 57.0f;
        for (i = 0; i < kScopeMarks; i++) {
            self->mMarks[i].mX += step;
            if (self->mMarks[i].mX > 496.0f) {
                f32 middle = 256.0f;

                self->mMarks[i].mX = self->mMarks[i].mX - 496.0f + middle - 240.0f;
            }
            if (self->mMarks[i].mX < 16.0f) {
                f32 middle = 256.0f;

                self->mMarks[i].mX = self->mMarks[i].mX - 16.0f + middle + 240.0f;
            }
            alpha = 64 - (s32)AbsF(self->mMarks[i].mX - 256.0f) / 2;
            if (alpha > 0) {
                f32 x = self->mMarks[i].mX;

                sprintf(text, "%02d", (i + 8) % kScopeMarks);
                MenuTextPlace(self->mTexts, 2, (s32)x, (s32)y, 0);
                MenuTextColor(self->mTexts, 2, 0, 255, 43, alpha);
                MenuTextDrawHalf(self->mTexts, 2, (u8*)text);
            }
        }
    }
}

static void ScopeDrawZoom(Scope* self) {
    char text[16];

    if (!(self->mFlags & kScopeHidden)) {
        self->mDigitsAge += 1.0f;
        if (self->mDigitsAge > 8.0f) {
            self->mDigits = Random01();
            if (self->mDigits == 1.0f) {
                self->mDigits -= 0.1f;
            }
            self->mDigitsAge = 0.0f;
        }
        sprintf(text, "%.3f", (s32)self->mCamera->mZoom + self->mDigits);
        MenuTextPlace(self->mTexts, 2, 80, 315, 0);
        MenuTextColor(self->mTexts, 2, 0, 255, 43, 100);
        MenuTextDraw(self->mTexts, 2, (u8*)text);
    }
}

static void ScopeDrawPlace(Scope* self) {
    char text[16];

    if (!(self->mFlags & kScopeHidden)) {
        sprintf(text, "%04d.%04d", (s32)self->mCamera->mEye.x & 0x7FF, (s32)self->mCamera->mEye.y & 0x7FF);
        MenuTextPlace(self->mTexts, 2, 70, 100, 0);
        MenuTextColor(self->mTexts, 2, 0, 255, 43, 100);
        MenuTextDraw(self->mTexts, 2, (u8*)text);
    }
}

static s32 sSecondsX = 390;
static s32 sSecondsY = 120;

static void ScopeDrawSeconds(Scope* self) {
    OSCalendarTime now;
    char text[16];

    if (!(self->mFlags & kScopeHidden)) {
        OSTicksToCalendarTime(OSGetTime(), &now);
        sprintf(text, "R:%02d", now.mSecond);
        MenuTextPlace(self->mTexts, 2, sSecondsX, sSecondsY, 0);
        MenuTextColor(self->mTexts, 2, 0, 255, 43, 100);
        MenuTextDraw(self->mTexts, 2, (u8*)text);
    }
}

/* The arrow goes with the camera's turns up and down, and back to the middle. */
static void ScopeMoveRight(Scope* self) {
    Vec4 turn;                      /* x: degrees, w: pixels; later where the arrow is */
    Vec4 step;
    Vec4 goal;

    turn.x = self->mCamera->mAngles.x - self->mAngles.x;
    turn.x *= DEGREES;
    turn.w = 2.0f * 3.1415927f * (60.0f * self->mCamera->mZoom) * turn.x / 360.0f;
    CLAMP_BOTH(turn.w, 3.0f);
    self->mRight->mPlace.y += turn.w;
    if (self->mRight->mPlace.y < -108.0f) {
        self->mRight->mPlace.y = -108.0f;
    } else if (self->mRight->mPlace.y > 100.0f) {
        self->mRight->mPlace.y = 100.0f;
    }
    if (turn.w == 0.0f) {
        if (self->mRight->mPlace.y < 0.0f) {
            goal.x = 0.0f;
            goal.y = -1.0f;
            goal.z = 0.0f;
            goal.w = 0.0f;
        } else {
            goal.x = 0.0f;
            goal.y = 1.0f;
            goal.z = 0.0f;
            goal.w = 0.0f;
        }
        turn.x = 0.0f;
        turn.y = self->mRight->mPlace.y;
        turn.z = 0.0f;
        turn.w = 0.0f;
        PSVEC4Subtract(&goal, &turn, &step);
        PSVEC4Scale(&step, &step, 0.5f);
        self->mRight->mPlace.y += step.y;
    }
}

/* The same for the other arrow and turns to the sides. */
static void ScopeMoveUpper(Scope* self) {
    Vec4 turn;                      /* y: degrees, z: pixels */
    Vec4 step;
    Vec4 goal;

    turn.y = self->mCamera->mAngles.y - self->mAngles.y;
    turn.y *= DEGREES;
    turn.z = 2.0f * 3.1415927f * (60.0f * self->mCamera->mZoom) * turn.y / 360.0f;
    CLAMP_BOTH(turn.z, 3.0f);
    self->mUpper->mPlace.x += turn.z;
    if (self->mUpper->mPlace.x < -74.0f) {
        self->mUpper->mPlace.x = -74.0f;
    } else if (self->mUpper->mPlace.x > 85.0f) {
        self->mUpper->mPlace.x = 85.0f;
    }
    if (turn.z == 0.0f) {
        if (self->mUpper->mPlace.x < 0.0f) {
            goal.x = -1.0f;
            goal.y = 0.0f;
            goal.z = 0.0f;
            goal.w = 0.0f;
        } else {
            goal.x = 1.0f;
            goal.y = 0.0f;
            goal.z = 0.0f;
            goal.w = 0.0f;
        }
        turn.x = self->mUpper->mPlace.x;
        turn.y = 0.0f;
        turn.z = 0.0f;
        turn.w = 0.0f;
        PSVEC4Subtract(&goal, &turn, &step);
        PSVEC4Scale(&step, &step, 0.5f);
        self->mUpper->mPlace.x += step.x;
    }
}

static void ScopeMoveCross(Scope* self) {
    Vec4 turn;                      /* x, y: degrees, w, z: pixels */
    Vec4 step;
    Vec4 goal;

    turn.x = self->mCamera->mAngles.x - self->mAngles.x;
    turn.y = self->mCamera->mAngles.y - self->mAngles.y;
    turn.x *= DEGREES;
    turn.y *= DEGREES;
    turn.z = 2.0f * 3.1415927f * (60.0f * self->mCamera->mZoom) * turn.y / 360.0f;
    turn.w = 2.0f * 3.1415927f * (60.0f * self->mCamera->mZoom) * turn.x / 360.0f;
    CLAMP_BOTH(turn.z, 2.0f);
    CLAMP_BOTH(turn.w, 2.0f);
    self->mCross->mPlace.x -= turn.z;
    self->mCross->mPlace.y += turn.w;
    if (self->mCross->mPlace.x < -100.0f) {
        self->mCross->mPlace.x = self->mCross->mPlace.x = -100.0f;
    } else if (self->mCross->mPlace.x > 100.0f) {
        self->mCross->mPlace.x = self->mCross->mPlace.x = 100.0f;
    }
    if (self->mCross->mPlace.y < -100.0f) {
        self->mCross->mPlace.y = self->mCross->mPlace.y = -100.0f;
    } else if (self->mCross->mPlace.y > 100.0f) {
        self->mCross->mPlace.y = self->mCross->mPlace.y = 100.0f;
    }
    if (turn.z == 0.0f && turn.w == 0.0f) {
        turn.x = self->mCross->mPlace.x;
        turn.y = self->mCross->mPlace.y;
        turn.z = 0.0f;
        turn.w = 0.0f;
        goal.x = 0.0f;
        goal.y = 0.0f;
        goal.z = 0.0f;
        goal.w = 0.0f;
        PSVEC4Subtract(&goal, &turn, &step);
        PSVEC4Scale(&step, &step, 1.0f / 3.0f);
        self->mCross->mPlace.x += step.x;
        self->mCross->mPlace.y += step.y;
    }
}

static s32 ScopeFindPictures(Scope* self) {
    s32 i;

    self->mCross = fn_7F2E4FB0(self->mLayout, kPictureCross);
    if (self->mCross == NULL) {
        fn_7F275ECC("animated_crosshair");
        return -1;
    }
    self->mUpper = fn_7F2E4FB0(self->mLayout, kPictureUpper);
    if (self->mUpper == NULL) {
        fn_7F275ECC("arrow_upper");
        return -1;
    }
    self->mRight = fn_7F2E4FB0(self->mLayout, kPictureRight);
    if (self->mRight == NULL) {
        fn_7F275ECC("arrow_right");
        return -1;
    }
    for (i = 0; i < kScopeMarks; i++) {
        self->mMarks[i].mX = i * 30 + 8;
    }
    return 1;
}

static s32 ScopeRun(Scope* self) {
    self->mCamera = ViewCamera(0);
    ScopeMoveCross(self);
    ScopeMoveRight(self);
    ScopeMoveUpper(self);
    ScopeDrawZoom(self);
    ScopeDrawPlace(self);
    ScopeDrawScale(self);
    ScopeDrawSeconds(self);
    self->mAngles = self->mCamera->mAngles;
    return 0;
}

/* What it does first: the layout goes through its frames once. */
static s32 ScopeOpen(Scope* self) {
    if (gPause & 6) {
        return -1;
    }
    if (self->mFrame < self->mFrames) {
        fn_7F2E4DE4(self->mLayout, self->mFrame);
        self->mFrame++;
    } else if (fn_7F2E50A0(self->mLayout) == 0) {
        self->mFrame = fn_7F2E4DE4(self->mLayout, 0);
        if (ScopeFindPictures(self) >= 0) {
            self->mRun = ScopeRun;
        }
    }
    return 0;
}

static s32 ScopeUpdate(Scope* self) {
    MantisPicture* all;

    self->mRun(self);
    if (self->mFlags & kScopeHidden) {
        all = fn_7F2E4FB0(self->mLayout, kPictureAll);
        if (all == NULL) {
            fn_7F275ECC("Visible Invisible No Control");
            return 0;
        }
        all->mFlags |= kPictureHidden;
    }
    return 0;
}

static void ScopeEnd(Scope* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

static s32 ScopeInit(Scope* self) {
    s32 layout;

    self->mLayout = -1;
    layout = fn_7F2E4AE4(0x3739F7, 0, 0, 0);
    if (layout < 0) {
        return -1;
    }
    self->mLayout = layout;
    self->mFrames = fn_7F2E4BD0(self->mLayout);
    self->mFrame = 0;
    self->mRun = ScopeOpen;
    self->mFlags = 4;
    if (GameStatus(0x78000000)) {
        self->mTexts = NewMenuTexts(0x2000, 0xE0 | kDrawCallAlways | kDrawCallWorld, 4, 0x90);
    } else {
        self->mTexts = NewMenuTexts(0x2000, kDrawCallLast, 2, 0);
    }
    if (self->mTexts == NULL) {
        fn_7F275ECC("menu print");
        return -1;
    }
    ActorLink(self, self->mTexts);
    return 0;
}

static s32 ScopeMessage(Scope* self, s32 message, s32 value) {
    MantisPicture* all;

    switch (message) {
    case 0:
        self->mFlags &= ~kScopeHidden;
        all = fn_7F2E4FB0(self->mLayout, kPictureAll);
        if (all == NULL) {
            fn_7F275ECC("Visible Invisible No Control");
            return 0;
        }
        all->mFlags &= ~kPictureHidden;
        break;
    case 1:
        self->mFlags |= kScopeHidden;
        all = fn_7F2E4FB0(self->mLayout, kPictureAll);
        if (all == NULL) {
            fn_7F275ECC("Visible Invisible No Control");
            return 0;
        }
        all->mFlags |= kPictureHidden;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* fn_7F1BAC10(void) {
    Scope* self = ActorNew(10, 0x2000, sizeof(Scope), 0x20);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScopeUpdate, (ActorFunc)ScopeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ScopeInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)ScopeMessage);
    }
    return self;
}
