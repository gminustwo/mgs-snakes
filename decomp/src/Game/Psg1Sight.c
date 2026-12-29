#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/System.h"
#include "Engine/gcn_dgd.h"
#include "Game/Camera.h"
#include "Game/Layout.h"
#include "Game/Picture.h"
#include "Game/Sights.h"
#include "Game/Situation.h"
#include "Game/StingerSight.h"
#include "Sdk/MTX.h"

/* The sight of the PSG1: its cross and the dark around it lag behind when the camera turns. */

enum { kSightIsHidden = 8 };

typedef struct Psg1Sight {
    Actor mActor;                   /* 0x00 */
    Picture* mCross;                /* 0x30 */
    Picture* mAround;               /* 0x34 */
    Angles mAngles;                 /* 0x38  the camera's in the last frame */
    s32 mLayout;                    /* 0x40  -1: none */
    s32 mFrames;                    /* 0x44  of the layout's beginning */
    s32 mFrame;                     /* 0x48 */
    u8 x4c_[4];
    s32 mFlags;                     /* 0x50 */
    s32 mName;                      /* 0x54  for messages */
    s32 mIsHidden;                  /* 0x58  not used here */
    s32 (*mUpdate)(struct Psg1Sight* self);         /* 0x5C */
} Psg1Sight;
CHECK_SIZEOF(Psg1Sight, 0x60);

static s32 Psg1SightOpen(Psg1Sight* self);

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

static s32 Psg1SightMessage(void* actor, s32 message, s32 value) {
    switch (message) {
    case 2:
    case 0xFF01:
        ((Actor*)actor)->mFlags |= kActorEndedByOwner;
        ActorEnd(actor);
        return 1;
    }
    return 0;
}

static s32 Psg1SightReadMessages(Psg1Sight* self) {
    Message* message;
    s32 count, what;

    count = MessagesFor(self->mName, &message);
    message += count - 1;
    while (--count >= 0) {
        what = message->mWords[0];
        if (what == 2) {
            SituationFlagsClear(0x8000);
        }
        if (what == 4) {
            SituationFlagsSet(0x8000);
        }
        message--;
    }
    return 0;
}

static s32 Psg1SightFindPictures(Psg1Sight* self) {
    Camera* camera = ViewCamera(0);

    self->mCross = fn_7F2E4FB0(self->mLayout, 0x66297B);
    if (self->mCross == NULL) {
        fn_7F275ECC("sight");
        return -1;
    }
    self->mAround = fn_7F2E4FB0(self->mLayout, 0xCA9A71);
    if (self->mAround == NULL) {
        fn_7F275ECC("psgbg");
        return -1;
    }
    self->mAngles = camera->mAngles;
    return 0;
}

static void Psg1SightMove(Psg1Sight* self) {
    Vec4 v;                         /* x, y: how far the camera turned, degrees; w, z: how far this moves */
    Vec4 way;
    Vec4 to;
    Vec4 moved;
    Vec4 now;
    Camera* camera;

    moved.x = self->mCross->mPlace.x;
    moved.y = self->mCross->mPlace.y;
    moved.z = moved.w = 0.0f;
    camera = ViewCamera(0);
    v.x = camera->mAngles.x - self->mAngles.x;
    v.y = camera->mAngles.y - self->mAngles.y;
    v.x *= DEGREES;
    v.y *= DEGREES;
    self->mAngles = camera->mAngles;
    v.w = 2.0f * 3.1415927f * 1000.0f * v.x / 360.0f;
    v.z = 2.0f * 3.1415927f * 1000.0f * v.y / 360.0f;
    CLAMP_BOTH(v.z, 3.0f);
    CLAMP_BOTH(v.w, 3.0f);
    self->mCross->mPlace.x += (s32)v.z;
    self->mCross->mPlace.y -= (s32)v.w;
    if (v.z != 0.0f) {
        CLAMP(self->mCross->mPlace.x, -5.0f, 5.0f);
    }
    if (v.w != 0.0f) {
        CLAMP(self->mCross->mPlace.y, -5.0f, 5.0f);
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
    now.x = self->mCross->mPlace.x;
    now.y = self->mCross->mPlace.y;
    now.z = now.w = 0.0f;
    PSVEC4Subtract(&now, &moved, &moved);
    self->mAround->mPlace.x += moved.x;
    self->mAround->mPlace.y += moved.y;
}

/* Out of sight, and from the start again when it comes back. */
static void Psg1SightHide(Psg1Sight* self) {
    Picture* all = fn_7F2E4FB0(self->mLayout, 0x2A4634);

    if (all == NULL) {
        fn_7F275ECC("root");
        return;
    }
    all->mFlags |= kPictureUnseen;
    self->mFrame = 0;
    self->mUpdate = Psg1SightOpen;
}

static void Psg1SightUpdate(Psg1Sight* self) {
    if (lbl_805732DC == 0) {
        if (SituationFlagsGet(0x100)) {
            Psg1SightHide(self);
            return;
        }
        if (fn_7F2509BC(self->mLayout, 0) > 0) {
            self->mFlags &= ~kSightIsHidden;
            self->mIsHidden = 0;
        } else {
            self->mFlags |= kSightIsHidden;
            self->mIsHidden = 1;
        }
    }
    if (!(gPause & 6)) {
        self->mUpdate(self);
    }
}

static s32 Psg1SightRun(Psg1Sight* self) {
    Psg1SightReadMessages(self);
    Psg1SightMove(self);
    return 0;
}

static s32 Psg1SightOpen(Psg1Sight* self) {
    Picture* all;

    if (self->mFrame < self->mFrames) {
        fn_7F2E4DE4(self->mLayout, self->mFrame);
        if (self->mName != 0 && self->mFrame == 1) {
            all = fn_7F2E4FB0(self->mLayout, 0x2A4634);
            if (all == NULL) {
                fn_7F275ECC("pRoot");
                return -1;
            }
            all->mPlace.y += -26.0f;
        }
        self->mFrame++;
    } else if (fn_7F2E50A0(self->mLayout) == 0) {
        if (Psg1SightFindPictures(self) < 0) {
            return -1;
        }
        self->mUpdate = Psg1SightRun;
    }
    return 0;
}

static void Psg1SightEnd(Psg1Sight* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

static s32 Psg1SightInit(Psg1Sight* self) {
    s32 layout;

    ActorSetMessage(self, Psg1SightMessage);
    self->mLayout = -1;
    layout = fn_7F2E4AE4(0x1CEC7, 0, 0, 0);
    if (layout < 0) {
        return -1;
    }
    self->mLayout = layout;
    self->mFrames = fn_7F2E4BD0(self->mLayout);
    self->mFrame = 0;
    self->mUpdate = Psg1SightOpen;
    self->mFlags = 4;
    self->mIsHidden = 0;
    return 0;
}

static s32 Psg1SightSceneMessage(Psg1Sight* self, s32 message, s32 value) {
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

void* NewPsg1Sight(s32 name) {
    Psg1Sight* self = ActorNew(10, 0x2000, sizeof(Psg1Sight), 0x20);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)Psg1SightUpdate, (ActorFunc)Psg1SightEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    self->mName = name;
    if (Psg1SightInit(self) < 0) {
        ActorEnd(self);
        return NULL;
    }
    if (lbl_805732DC) {
        ActorSetMessage(self, (ActorMessageFunc)Psg1SightSceneMessage);
    }
    return self;
}
