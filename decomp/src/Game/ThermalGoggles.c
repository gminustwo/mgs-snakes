#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/System.h"
#include "Game/Camera.h"
#include "Game/Layout.h"
#include "Game/MenuFont.h"
#include "Game/Picture.h"
#include "Game/ScreenTones.h"
#include "Game/Situation.h"
#include "Game/StingerSight.h"
#include "Game/ThermalGoggles.h"
#include "Sdk/MTX.h"

/* The display of the thermal goggles: an arrow and a cross that lag behind when the camera turns, five marks that go up and down, and a
 * number that runs with the yaw. The goggles' colors are another actor's work. */

enum { kFins = 5 };

enum {                              /* ThermalDisplay.mFlags */
    kDisplayHidden = 8
};

typedef struct ThermalDisplay {
    Actor mActor;                   /* 0x00 */
    s32 mLayout;                    /* 0x30 */
    s32 mFrames;                    /* 0x34  of the layout's beginning */
    s32 mFrame;                     /* 0x38 */
    u8 x3c_[4];
    Picture* mArrow;                /* 0x40 */
    Picture* mCross;                /* 0x44 */
    Picture* mFins[kFins];          /* 0x48 */
    Vec4 mFinAt[kFins];             /* 0x5C  only y counts */
    f32 xac_;                       /* 0xAC */
    u8 xb0_[0x1C];
    s32 mNumber;                    /* 0xCC  0 to 99 */
    s32 mFlags;                     /* 0xD0 */
    Angles mBefore;                 /* 0xD4  the camera's in the last frame */
    void* mColors;                  /* 0xDC  the actor that makes the warm colors */
    s32 mName;                      /* 0xE0  for messages, 0: none */
    s32 (*mUpdate)(struct ThermalDisplay* self);        /* 0xE4 */
} ThermalDisplay;
CHECK_SIZEOF(ThermalDisplay, 0xE8);


static s32 ThermalOpen(ThermalDisplay* self);

#define SIGN(x) ((x) < 0.0f ? -1 : 1)

/* No more than that far to both sides. */
#define LIMIT(x, most)                  \
    if (SIGN(x) < 0) {                  \
        if (x < -(most)) {              \
            x = -(most);                \
        }                               \
    } else {                            \
        if (x > (most)) {               \
            x = (most);                 \
        }                               \
    }

static s32 ThermalMessage(void* data, s32 message, s32 value) {
    Actor* self = data;

    switch (message) {
    case 2:
    case 0xFF01:
        self->mFlags |= kActorEndedByOwner;
        ActorEnd(self);
        return 1;
    }
    return 0;
}

static s32 ThermalReadMessages(ThermalDisplay* self) {
    Message* message;
    s32 count;
    s32 what;

    count = MessagesFor(self->mName, &message);
    message += count - 1;
    while (--count >= 0) {
        what = message->mWords[0];
        if (what == 2) {
            SituationFlagsClear(0x8000);
            self->mColors = fn_7F2CF4A0();
            if (self->mColors != NULL) {
                ActorLink(self, self->mColors);
            }
        }
        if (what == 4) {
            SituationFlagsSet(0x8000);
            if (self->mColors != NULL) {
                ActorSendToChildren(self, 0xFF01, 0);
                ActorUnlink(self->mColors);
            }
        }
        message--;
    }
    return 0;
}

static s32 ThermalFindPictures(ThermalDisplay* self) {
    s32 name;
    s32 i;
    Camera* camera = ViewCamera(0);

    self->mArrow = fn_7F2E4FB0(self->mLayout, 0x4AD65D);
    if (self->mArrow == NULL) {
        fn_7F275ECC("arrow");
        return -1;
    }
    self->mCross = fn_7F2E4FB0(self->mLayout, 0xFE77A4);
    if (self->mCross == NULL) {
        fn_7F275ECC("cross_null");
        return -1;
    }
    name = 0x964417;
    for (i = 0; i < kFins; name++, i++) {
        self->mFins[i] = fn_7F2E4FB0(self->mLayout, name);
        if (self->mFins[i] == NULL) {
            fn_7F275ECC("fin");
            return -1;
        }
    }
    for (i = 0; i < kFins; i++) {
        self->mFinAt[i].x = 0.0f;
        self->mFinAt[i].y = self->mFins[i]->mChild->mPlace.y / 2.0f;
        self->mFinAt[i].z = 0.0f;
        self->mFinAt[i].w = 0.0f;
    }
    self->xac_ = 0.0f;
    self->mBefore = camera->mAngles;
    return 0;
}

static void ThermalMoveArrow(ThermalDisplay* self) {
    Vec4 v;                         /* x: how far the camera turned; w: how far this moves */
    Vec4 way;
    Vec4 to;
    Camera* camera = ViewCamera(0);

    v.x = camera->mAngles.x - self->mBefore.x;
    v.x *= 360.0f / 4069.0f;
    v.w = 2.0f * 3.1415927f * 50.0f * v.x / 360.0f;
    LIMIT(v.w, 10.0f)
    self->mArrow->mPlace.y -= (s32)v.w;
    if (v.w != 0.0f) {
        if (self->mArrow->mPlace.y < -20.0f) {
            self->mArrow->mPlace.y = -20.0f;
        }
        if (self->mArrow->mPlace.y > 20.0f) {
            self->mArrow->mPlace.y = 20.0f;
        }
    }
    if (v.w == 0.0f) {
        v.x = 0.0f;
        v.y = self->mArrow->mPlace.y;
        v.z = 0.0f;
        v.w = 0.0f;
        to.x = 0.0f;
        to.y = 0.0f;
        to.z = 0.0f;
        to.w = 0.0f;
        PSVEC4Subtract(&to, &v, &way);
        PSVEC4Scale(&way, &way, 0.05f);
        self->mArrow->mPlace.y += way.y;
    }
}

static void ThermalMoveCross(ThermalDisplay* self) {
    Vec4 v;                         /* x, y: how far the camera turned; z, w: how far this moves */
    Vec4 way;
    Vec4 to;
    Camera* camera = ViewCamera(0);

    v.x = camera->mAngles.x - self->mBefore.x;
    v.y = camera->mAngles.y - self->mBefore.y;
    v.x *= 360.0f / 4069.0f;
    v.y *= 360.0f / 4069.0f;
    v.w = 2.0f * 3.1415927f * 50.0f * v.x / 360.0f;
    v.z = 2.0f * 3.1415927f * 50.0f * v.y / 360.0f;
    LIMIT(v.z, 10.0f)
    LIMIT(v.w, 10.0f)
    self->mCross->mPlace.x -= (s32)v.z;
    self->mCross->mPlace.y += (s32)v.w;
    if (v.z != 0.0f) {
        if (self->mCross->mPlace.x < -20.0f) {
            self->mCross->mPlace.x = -20.0f;
        }
        if (self->mCross->mPlace.x > 20.0f) {
            self->mCross->mPlace.x = 20.0f;
        }
    }
    if (v.w != 0.0f) {
        if (self->mCross->mPlace.y < -20.0f) {
            self->mCross->mPlace.y = -20.0f;
        }
        if (self->mCross->mPlace.y > 20.0f) {
            self->mCross->mPlace.y = 20.0f;
        }
    }
    if (v.z == 0.0f && v.w == 0.0f) {
        v.x = self->mCross->mPlace.x;
        v.y = self->mCross->mPlace.y;
        v.z = 0.0f;
        v.w = 0.0f;
        to.x = 0.0f;
        to.y = 0.0f;
        to.z = 0.0f;
        to.w = 0.0f;
        PSVEC4Subtract(&to, &v, &way);
        PSVEC4Scale(&way, &way, 0.05f);
        self->mCross->mPlace.x += way.x;
        self->mCross->mPlace.y += way.y;
    }
}

/* The first mark goes along when the camera turns to the side: past one end it comes back at the other. */
static void ThermalMoveFin1(ThermalDisplay* self) {
    Vec4 at;
    Vec4 way;
    Picture* line;
    f32 step;
    Camera* camera = ViewCamera(0);

    step = camera->mAngles.y - self->mBefore.y;
    step *= 360.0f / 4069.0f;
    step = 2.0f * 3.1415927f * 100.0f * step / 360.0f;
    LIMIT(step, 10.0f)
    self->mFinAt[0].y += step;
    line = self->mFins[0]->mChild;
    at = lbl_7F493220;
    at.y = line->mPlace.y;
    PSVEC4Subtract(&self->mFinAt[0], &at, &way);
    PSVEC4Scale(&way, &way, 0.05f);
    line->mPlace.y += way.y;
    if (line->mPlace.y > 290.0f) {
        self->mFinAt[0].y = 180.0f;
        line->mPlace.y = 290.0f;
    }
    if (line->mPlace.y < 90.0f) {
        self->mFinAt[0].y = 145.0f;
        line->mPlace.y = 90.0f;
    }
    line->mBox.mTo.y = line->mPlace.y;
    line->mNext->mPlace.y = way.y = line->mPlace.y;
}

/* The fourth one when it turns up and down. */
static void ThermalMoveFin4(ThermalDisplay* self) {
    Vec4 at;
    Vec4 way;
    Picture* line;
    f32 step;
    Camera* camera = ViewCamera(0);

    step = camera->mAngles.x - self->mBefore.x;
    step *= 360.0f / 4069.0f;
    step = 2.0f * 3.1415927f * 100.0f * step / 360.0f;
    LIMIT(step, 10.0f)
    self->mFinAt[3].y += step;
    line = self->mFins[3]->mChild;
    at = lbl_7F493220;
    at.y = line->mPlace.y;
    PSVEC4Subtract(&self->mFinAt[3], &at, &way);
    PSVEC4Scale(&way, &way, 0.05f);
    line->mPlace.y += way.y;
    if (line->mPlace.y > 290.0f) {
        self->mFinAt[3].y = 145.0f;
        line->mPlace.y = 290.0f;
    }
    if (line->mPlace.y < 90.0f) {
        self->mFinAt[3].y = 180.0f;
        line->mPlace.y = 90.0f;
    }
    line->mBox.mTo.y = line->mPlace.y;
    line->mNext->mPlace.y = way.y = line->mPlace.y;
}

/* The others follow those. */
static void ThermalMoveFin3(ThermalDisplay* self) {
    Vec4 at;
    Vec4 way;
    Picture* line;
    Picture* first;
    Picture* second;

    first = self->mFins[0]->mChild;
    second = self->mFins[1]->mChild;
    line = self->mFins[2]->mChild;
    at = lbl_7F493220;
    at.y = (first->mPlace.y + second->mPlace.y) / 4.0f;
    PSVEC4Subtract(&at, &self->mFinAt[2], &way);
    PSVEC4Scale(&way, &way, 0.1f);
    self->mFinAt[2].y += way.y;
    line->mPlace.y += way.y;
    if (line->mPlace.y > 290.0f) {
        self->mFinAt[2].y = 90.0f;
        line->mPlace.y = 290.0f;
    }
    if (line->mPlace.y < 90.0f) {
        self->mFinAt[2].y = 290.0f;
        line->mPlace.y = 90.0f;
    }
    line->mBox.mTo.y = line->mPlace.y;
    line->mNext->mPlace.y = way.y = line->mPlace.y;
}

static void ThermalMoveFin2(ThermalDisplay* self) {
    Vec4 at;
    Vec4 way;
    Picture* line;
    Picture* first;
    Picture* second;

    first = self->mFins[3]->mChild;
    second = self->mFins[2]->mChild;
    line = self->mFins[1]->mChild;
    at = lbl_7F493220;
    at.y = (first->mPlace.y + second->mPlace.y) / 2.0f;
    PSVEC4Subtract(&at, &self->mFinAt[1], &way);
    PSVEC4Scale(&way, &way, 0.1f);
    self->mFinAt[1].y += way.y;
    line->mPlace.y += way.y;
    if (line->mPlace.y > 290.0f) {
        line->mPlace.y = 290.0f;
    }
    if (line->mPlace.y < 90.0f) {
        line->mPlace.y = 90.0f;
    }
    line->mBox.mTo.y = line->mPlace.y;
    line->mNext->mPlace.y = way.y = line->mPlace.y;
}

static void ThermalMoveFin5(ThermalDisplay* self) {
    Vec4 at;
    Vec4 way;
    Picture* line;
    Picture* first;

    first = self->mFins[0]->mChild;
    line = self->mFins[4]->mChild;
    at = lbl_7F493220;
    at.y = first->mPlace.y / 2.0f;
    PSVEC4Subtract(&at, &self->mFinAt[4], &way);
    PSVEC4Scale(&way, &way, 0.1f);
    self->mFinAt[4].y += way.y;
    line->mPlace.y += way.y;
    if (line->mPlace.y > 290.0f) {
        line->mPlace.y = 290.0f;
    }
    if (line->mPlace.y < 90.0f) {
        line->mPlace.y = 90.0f;
    }
    line->mBox.mTo.y = line->mPlace.y;
    line->mNext->mPlace.y = way.y = line->mPlace.y;
}

static void ThermalNumber(ThermalDisplay* self) {
    f32 step, x, y;
    Camera* camera;

    if (!(gPause & 6)) {
        camera = ViewCamera(0);
        step = camera->mAngles.y - self->mBefore.y;
        step *= 360.0f / 4069.0f;
        step = 2.0f * 3.1415927f * 100.0f * step / 360.0f;
        LIMIT(step, 4.0f)
        self->mNumber += step;
        if (self->mNumber >= 100) {
            step = self->mNumber - 100;
            self->mNumber = step;
        }
        if (self->mNumber < 0) {
            step = 100.0f + self->mNumber;
            self->mNumber = step;
        }
    }
    x = 520.0f;
    if (self->mName != 0) {
        y = 289.0f;
    } else {
        y = 311.0f;
    }
    fn_7F0B9990(1, x, y, 0);
    MenuTextColorCommon(1, 0, 0xFF, 0x5A, 0x28);
    MenuTextPrintSmall("%02d", self->mNumber);
}

/* Hides it, to begin anew. */
static void ThermalClose(ThermalDisplay* self) {
    Picture* all = fn_7F2E4FB0(self->mLayout, 0x2A4634);

    if (all == NULL) {
        fn_7F275ECC("pRoot");
        return;
    }
    all->mFlags |= kPictureUnseen;
    self->mFrame = 0;
    self->mUpdate = ThermalOpen;
}

static s32 ThermalRun(ThermalDisplay* self) {
    Camera* camera = ViewCamera(0);

    ThermalNumber(self);
    if ((gPause & 6) || (self->mFlags & kDisplayHidden)) {
        return -1;
    }
    ThermalMoveArrow(self);
    ThermalMoveCross(self);
    ThermalMoveFin1(self);
    ThermalMoveFin2(self);
    ThermalMoveFin3(self);
    ThermalMoveFin4(self);
    ThermalMoveFin5(self);
    self->mBefore = camera->mAngles;
    return 0;
}

static s32 ThermalOpen(ThermalDisplay* self) {
    Picture* all;

    if (gPause & 6) {
        return -1;
    }
    if (self->mFrame < self->mFrames) {
        fn_7F2E4DE4(self->mLayout, self->mFrame);
        if (self->mName != 0 && self->mFrame == 1) {
            all = fn_7F2E4FB0(self->mLayout, 0x2A4634);
            if (all == NULL) {
                fn_7F275ECC("root");
                return -1;
            }
            all->mPlace.y += -20.0f;
        }
        self->mFrame++;
    } else if (fn_7F2E50A0(self->mLayout) == 0) {
        if (ThermalFindPictures(self) < 0) {
            return -1;
        }
        self->mUpdate = ThermalRun;
    }
    return 0;
}

static s32 ThermalUpdate(ThermalDisplay* self) {
    if (fn_7F2509BC(self->mLayout, 0) > 0) {
        self->mFlags &= ~kDisplayHidden;
    } else {
        self->mFlags |= kDisplayHidden;
    }
    ThermalReadMessages(self);
    if (self->mFlags & kDisplayHidden) {
        return 0;
    }
    if (SituationFlagsGet(4) || PlayHasStopped() == 1) {
        ThermalClose(self);
    }
    self->mUpdate(self);
    return 0;
}

static void ThermalEnd(ThermalDisplay* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

static s32 ThermalInit(ThermalDisplay* self) {
    s32 layout;

    ActorSetMessage(self, ThermalMessage);
    self->mLayout = -1;
    layout = fn_7F2E4AE4(0x1DD4C, 0, 0, 0);
    if (layout < 0) {
        return -1;
    }
    self->mLayout = layout;
    self->mFrames = fn_7F2E4BD0(self->mLayout);
    self->mFrame = 0;
    self->mUpdate = ThermalOpen;
    self->mFlags = 4;
    if (self->mName != 0) {
        self->mColors = fn_7F2CF4A0();
        if (self->mColors != NULL) {
            ActorLink(self, self->mColors);
        } else {
            return -1;
        }
    }
    return 0;
}

void* NewThermalDisplay(s32 name) {
    ThermalDisplay* self = ActorNew(10, 0x2000, sizeof(ThermalDisplay), 0x20);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)ThermalUpdate, (ActorFunc)ThermalEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    self->mName = name;
    if (ThermalInit(self) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
