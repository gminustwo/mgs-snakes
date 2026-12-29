#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/System.h"
#include "Engine/gcn_dgd.h"
#include "Game/Camera.h"
#include "Game/Layout.h"
#include "Game/MenuFont.h"
#include "Game/Picture.h"
#include "Game/Sights.h"
#include "Game/Situation.h"
#include "Game/StingerSight.h"
#include "Sdk/MTX.h"

/* The display of the goggles that show the dark (N.V.G): an arrow and a cross lag behind when the camera turns, five pairs of fins at the sides go
   up and down, each after its neighbors, and a number runs with the direction. */

enum { kFins = 5 };
enum { kGogglesAreHidden = 8 };

typedef struct NightVision {
    Actor mActor;                   /* 0x00 */
    s32 mLayout;                    /* 0x30  -1: none */
    s32 mFrames;                    /* 0x34  of the layout's beginning */
    s32 mFrame;                     /* 0x38 */
    u8 x3c_[4];
    Picture* mArrow;                /* 0x40 */
    Picture* mCross;                /* 0x44 */
    Picture* mFins[kFins];          /* 0x48  on each hang two lines */
    Vec4 mFinGoals[kFins];          /* 0x5C  y: where each goes */
    f32 xac_;                       /* 0xAC  0 */
    u8 xb0_[0x1C];
    s32 mNumber;                    /* 0xCC  0 to 99 */
    s32 mFlags;                     /* 0xD0 */
    Angles mAngles;                 /* 0xD4  the camera's in the last frame */
    s32 (*mUpdate)(struct NightVision* self);       /* 0xDC */
} NightVision;
CHECK_SIZEOF(NightVision, 0xE0);

static s32 NightVisionOpen(NightVision* self);

#define DEGREES (360.0f / 4069.0f)          /* 4096 was meant */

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

#define CLAMP(x, least, most)               \
    if ((x) < (least)) {                    \
        (x) = (least);                      \
    }                                       \
    if ((x) > (most)) {                     \
        (x) = (most);                       \
    }

static s32 NightVisionMessage(void* actor, s32 message, s32 value) {
    switch (message) {
    case 2:
    case 0xFF01:
        ((Actor*)actor)->mFlags |= kActorEndedByOwner;
        ActorEnd(actor);
        return 1;
    }
    return 0;
}

static s32 NightVisionFindPictures(NightVision* self) {
    Camera* camera = ViewCamera(0);
    s32 name, i;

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
    for (i = 0, name = 0x964417; i < kFins; name++, i++) {
        self->mFins[i] = fn_7F2E4FB0(self->mLayout, name);
        if (self->mFins[i] == NULL) {
            fn_7F275ECC("fin");
            return -1;
        }
    }
    for (i = 0; i < kFins; i++) {
        self->mFinGoals[i].x = 0.0f;
        self->mFinGoals[i].y = self->mFins[i]->mChild->mPlace.y / 2.0f;
        self->mFinGoals[i].z = 0.0f;
        self->mFinGoals[i].w = 0.0f;
    }
    self->xac_ = 0.0f;
    self->mAngles = camera->mAngles;
    return 0;
}

static void NightVisionMoveArrow(NightVision* self) {
    Vec4 v;                         /* x: how far the camera turned, degrees; w: how far this moves */
    Vec4 way;
    Vec4 to;
    Camera* camera = ViewCamera(0);

    v.x = camera->mAngles.x - self->mAngles.x;
    v.x *= DEGREES;
    v.w = 2.0f * 3.1415927f * 50.0f * v.x / 360.0f;
    CLAMP_BOTH(v.w, 10.0f);
    self->mArrow->mPlace.y -= (s32)v.w;
    if (v.w) {
        CLAMP(self->mArrow->mPlace.y, -20.0f, 20.0f);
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

static void NightVisionMoveCross(NightVision* self) {
    Vec4 v;                         /* x, y: degrees; w, z: pixels */
    Vec4 way;
    Vec4 to;
    Camera* camera = ViewCamera(0);

    v.x = camera->mAngles.x - self->mAngles.x;
    v.y = camera->mAngles.y - self->mAngles.y;
    v.x *= DEGREES;
    v.y *= DEGREES;
    v.w = 2.0f * 3.1415927f * 50.0f * v.x / 360.0f;
    v.z = 2.0f * 3.1415927f * 50.0f * v.y / 360.0f;
    CLAMP_BOTH(v.z, 10.0f);
    CLAMP_BOTH(v.w, 10.0f);
    self->mCross->mPlace.x -= (s32)v.z;
    self->mCross->mPlace.y += (s32)v.w;
    if (v.z) {
        CLAMP(self->mCross->mPlace.x, -20.0f, 20.0f);
    }
    if (v.w) {
        CLAMP(self->mCross->mPlace.y, -20.0f, 20.0f);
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

/* The first and the fourth pair go with the turns to the sides and up and down, the others are drawn along. At its end one jumps. */
static void NightVisionMoveFin0(NightVision* self) {
    Vec4 at;
    Vec4 way;
    Picture* line;
    Camera* camera = ViewCamera(0);
    f32 step;

    step = camera->mAngles.y - self->mAngles.y;
    step *= DEGREES;
    step = 2.0f * 3.1415927f * 100.0f * step / 360.0f;
    CLAMP_BOTH(step, 10.0f);
    self->mFinGoals[0].y += step;
    line = self->mFins[0]->mChild;
    at = lbl_7F493220;
    at.y = line->mBox.mFrom.y;
    PSVEC4Subtract(&self->mFinGoals[0], &at, &way);
    PSVEC4Scale(&way, &way, 0.05f);
    line->mBox.mFrom.y += way.y;
    if (line->mBox.mFrom.y > 290.0f) {
        self->mFinGoals[0].y = 180.0f;
        line->mBox.mFrom.y = 290.0f;
    }
    if (line->mBox.mFrom.y < 90.0f) {
        self->mFinGoals[0].y = 145.0f;
        line->mBox.mFrom.y = 90.0f;
    }
    line->mBox.mTo.y = line->mBox.mFrom.y;
    way.y = line->mBox.mFrom.y;
    line->mNext->mPlace.y = way.y;
}

static void NightVisionMoveFin3(NightVision* self) {
    Vec4 at;
    Vec4 way;
    Picture* line;
    Camera* camera = ViewCamera(0);
    f32 step;

    step = camera->mAngles.x - self->mAngles.x;
    step *= DEGREES;
    step = 2.0f * 3.1415927f * 100.0f * step / 360.0f;
    CLAMP_BOTH(step, 10.0f);
    self->mFinGoals[3].y += step;
    line = self->mFins[3]->mChild;
    at = lbl_7F493220;
    at.y = line->mBox.mFrom.y;
    PSVEC4Subtract(&self->mFinGoals[3], &at, &way);
    PSVEC4Scale(&way, &way, 0.05f);
    line->mBox.mFrom.y += way.y;
    if (line->mBox.mFrom.y > 290.0f) {
        self->mFinGoals[3].y = 145.0f;
        line->mBox.mFrom.y = 290.0f;
    }
    if (line->mBox.mFrom.y < 90.0f) {
        self->mFinGoals[3].y = 180.0f;
        line->mBox.mFrom.y = 90.0f;
    }
    line->mBox.mTo.y = line->mBox.mFrom.y;
    way.y = line->mBox.mFrom.y;
    line->mNext->mPlace.y = way.y;
}

static void NightVisionMoveFin2(NightVision* self) {
    Vec4 at;
    Vec4 way;
    Picture* first = self->mFins[0]->mChild;
    Picture* second = self->mFins[1]->mChild;
    Picture* line = self->mFins[2]->mChild;

    at = lbl_7F493220;
    at.y = (first->mBox.mFrom.y + second->mBox.mFrom.y) / 4.0f;
    PSVEC4Subtract(&at, &self->mFinGoals[2], &way);
    PSVEC4Scale(&way, &way, 0.1f);
    self->mFinGoals[2].y += way.y;
    line->mBox.mFrom.y += way.y;
    if (line->mBox.mFrom.y > 290.0f) {
        self->mFinGoals[2].y = 90.0f;
        line->mBox.mFrom.y = 290.0f;
    }
    if (line->mBox.mFrom.y < 90.0f) {
        self->mFinGoals[2].y = 290.0f;
        line->mBox.mFrom.y = 90.0f;
    }
    line->mBox.mTo.y = line->mBox.mFrom.y;
    way.y = line->mBox.mFrom.y;
    line->mNext->mPlace.y = way.y;
}

static void NightVisionMoveFin1(NightVision* self) {
    Vec4 at;
    Vec4 way;
    Picture* first = self->mFins[3]->mChild;
    Picture* second = self->mFins[2]->mChild;
    Picture* line = self->mFins[1]->mChild;

    at = lbl_7F493220;
    at.y = (first->mBox.mFrom.y + second->mBox.mFrom.y) / 2.0f;
    PSVEC4Subtract(&at, &self->mFinGoals[1], &way);
    PSVEC4Scale(&way, &way, 0.1f);
    self->mFinGoals[1].y += way.y;
    line->mBox.mFrom.y += way.y;
    if (line->mBox.mFrom.y > 290.0f) {
        line->mBox.mFrom.y = 290.0f;
    }
    if (line->mBox.mFrom.y < 90.0f) {
        line->mBox.mFrom.y = 90.0f;
    }
    line->mBox.mTo.y = line->mBox.mFrom.y;
    way.y = line->mBox.mFrom.y;
    line->mNext->mPlace.y = way.y;
}

static void NightVisionMoveFin4(NightVision* self) {
    Vec4 at;
    Vec4 way;
    Picture* first = self->mFins[0]->mChild;
    Picture* line = self->mFins[4]->mChild;

    at = lbl_7F493220;
    at.y = first->mBox.mFrom.y / 2.0f;
    PSVEC4Subtract(&at, &self->mFinGoals[4], &way);
    PSVEC4Scale(&way, &way, 0.1f);
    self->mFinGoals[4].y += way.y;
    line->mBox.mFrom.y += way.y;
    if (line->mBox.mFrom.y > 290.0f) {
        line->mBox.mFrom.y = 290.0f;
    }
    if (line->mBox.mFrom.y < 90.0f) {
        line->mBox.mFrom.y = 90.0f;
    }
    line->mBox.mTo.y = line->mBox.mFrom.y;
    way.y = line->mBox.mFrom.y;
    line->mNext->mPlace.y = way.y;
}

static void NightVisionDrawNumber(NightVision* self) {
    f32 step;
    f32 x, y;

    if (!(gPause & 6)) {
        Camera* camera = ViewCamera(0);

        step = camera->mAngles.y - self->mAngles.y;
        step *= DEGREES;
        step = 2.0f * 3.1415927f * 100.0f * step / 360.0f;
        CLAMP_BOTH(step, 4.0f);
        self->mNumber += step;
        if (self->mNumber >= 100) {
            self->mNumber = (f32)(self->mNumber - 100);
        }
        if (self->mNumber < 0) {
            self->mNumber = 100.0f + self->mNumber;
        }
    }
    if (self->mFlags & kGogglesAreHidden) {
        return;
    }
    x = 416.0f;
    y = 311.0f;
    fn_7F0B9990(1, (s32)x, (s32)y, 0);
    MenuTextColorCommon(1, 255, 48, 8, 52);
    MenuTextPrintSmall("%02d", self->mNumber);
}

/* Out of sight, and from the start again when it comes back. */
static void NightVisionHide(NightVision* self) {
    Picture* all = fn_7F2E4FB0(self->mLayout, 0x2A4634);

    if (all == NULL) {
        fn_7F275ECC("Root");
        return;
    }
    all->mFlags |= kPictureUnseen;
    self->mFrame = 0;
    self->mUpdate = NightVisionOpen;
}

static s32 NightVisionRun(NightVision* self) {
    Camera* camera = ViewCamera(0);

    NightVisionDrawNumber(self);
    if ((gPause & 6) || (self->mFlags & kGogglesAreHidden)) {
        return -1;
    }
    NightVisionMoveArrow(self);
    NightVisionMoveCross(self);
    NightVisionMoveFin0(self);
    NightVisionMoveFin1(self);
    NightVisionMoveFin2(self);
    NightVisionMoveFin3(self);
    NightVisionMoveFin4(self);
    self->mAngles = camera->mAngles;
    return 0;
}

static s32 NightVisionOpen(NightVision* self) {
    if (gPause & 6) {
        return -1;
    }
    if (self->mFrame < self->mFrames) {
        fn_7F2E4DE4(self->mLayout, self->mFrame);
        self->mFrame++;
    } else if (fn_7F2E50A0(self->mLayout) == 0) {
        if (NightVisionFindPictures(self) < 0) {
            return -1;
        }
        self->mUpdate = NightVisionRun;
    }
    return 0;
}


static s32 NightVisionUpdate(NightVision* self) {
    if (lbl_805732DC == 0) {
        if (fn_7F2509BC(self->mLayout, 0) > 0) {
            self->mFlags &= ~kGogglesAreHidden;
        } else {
            self->mFlags |= kGogglesAreHidden;
        }
    }
    if (SituationFlagsGet(8) || PlayHasStopped() == 1) {
        NightVisionHide(self);
    }
    self->mUpdate(self);
    return 0;
}

static void NightVisionEnd(NightVision* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

static s32 NightVisionInit(NightVision* self) {
    s32 layout;

    ActorSetMessage(self, NightVisionMessage);
    self->mLayout = -1;
    layout = fn_7F2E4AE4(0x1C54C, 0, 0, 0);
    if (layout < 0) {
        return -1;
    }
    self->mLayout = layout;
    self->mFrames = fn_7F2E4BD0(self->mLayout);
    self->mFrame = 0;
    self->mUpdate = NightVisionOpen;
    self->mFlags = 4;
    return 0;
}

static s32 NightVisionSceneMessage(NightVision* self, s32 message, s32 value) {
    Picture* all;

    switch (message) {
    case 0:
        self->mFlags &= ~kGogglesAreHidden;
        all = fn_7F2E4FB0(self->mLayout, 0x2A4634);
        if (all == NULL) {
            fn_7F275ECC("Visible Invisible No Control");
            return 0;
        }
        all->mFlags &= ~kPictureUnseen;
        break;
    case 1:
        self->mFlags |= kGogglesAreHidden;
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

void* NewNightVision(void) {
    NightVision* self = ActorNew(10, 0x2000, sizeof(NightVision), 0x20);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)NightVisionUpdate, (ActorFunc)NightVisionEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (NightVisionInit(self) < 0) {
        ActorEnd(self);
        return NULL;
    }
    if (lbl_805732DC) {
        ActorSetMessage(self, (ActorMessageFunc)NightVisionSceneMessage);
    }
    return self;
}
