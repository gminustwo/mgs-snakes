#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/System.h"
#include "Game/Camera.h"
#include "Game/Layout.h"
#include "Game/Picture.h"
#include "Game/Situation.h"
#include "Game/Status.h"
#include "Game/StingerSight.h"

/* A layout that a stage's script puts on the screen and shows and hides by messages. What it shows isn't known: the layout is 0xA557B7. */

enum { kLayoutRoot = 0x2A4634 };

/* the messages */
enum {
    kLayoutShow = 0,
    kLayoutHide = 1,
    kLayoutShowOnly = 2,            /* and the first two don't count until */
    kLayoutHideAgain = 3
};

typedef struct ScriptLayout {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30  for messages */
    s32 mMap;                       /* 0x34 */
    s32 mLayout;                    /* 0x38 */
    s32 mFrames;                    /* 0x3C  of the layout's beginning */
    s32 mFrame;                     /* 0x40 */
    u8 x44_[4];
    s32 mFlags;                     /* 0x48  4; nothing reads them */
    Angles mBefore;                 /* 0x4C  the camera's; nothing reads them */
    s32 mIsHidden;                  /* 0x54 */
    s32 mIsLocked;                  /* 0x58  by kLayoutShowOnly */
    s32 (*mUpdate)(struct ScriptLayout* self);          /* 0x5C */
} ScriptLayout;
CHECK_SIZEOF(ScriptLayout, 0x60);

static s32 ScriptLayoutOpen(ScriptLayout* self);

static void ScriptLayoutReadMessages(ScriptLayout* self) {
    Message* message;
    Picture* root;
    s32 count;

    root = fn_7F2E4FB0(self->mLayout, kLayoutRoot);
    count = MessagesFor(self->mName, &message);
    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case kLayoutShow:
            if (self->mIsLocked == 0) {
                root->mFlags &= ~kPictureUnseen;
                self->mIsHidden = 0;
            }
            break;
        case kLayoutHide:
            if (self->mIsLocked == 0) {
                root->mFlags |= kPictureUnseen;
                self->mIsHidden = 1;
            }
            break;
        case kLayoutShowOnly:
            root->mFlags &= ~kPictureUnseen;
            self->mIsHidden = 0;
            self->mIsLocked = 1;
            break;
        case kLayoutHideAgain:
            if (self->mIsLocked == 1) {
                root->mFlags |= kPictureUnseen;
                self->mIsHidden = 1;
                self->mIsLocked = 0;
            }
            break;
        }
        message--;
    }
}

static s32 ScriptLayoutStart(ScriptLayout* self) {
    self->mBefore = ViewCamera(0)->mAngles;
    return 0;
}

/* Hides it, to begin anew. */
static void ScriptLayoutClose(ScriptLayout* self) {
    Picture* root = fn_7F2E4FB0(self->mLayout, kLayoutRoot);

    if (root == NULL) {
        fn_7F275ECC("Root");
        return;
    }
    root->mFlags |= kPictureUnseen;
    self->mFrame = 0;
    self->mUpdate = ScriptLayoutOpen;
}

static s32 ScriptLayoutRun(ScriptLayout* self) {
    self->mBefore = ViewCamera(0)->mAngles;
    return 0;
}

static s32 ScriptLayoutOpen(ScriptLayout* self) {
    if (gPause & 6) {
        return -1;
    }
    if (self->mFrame < self->mFrames) {
        fn_7F2E4DE4(self->mLayout, self->mFrame);
        self->mFrame++;
    } else if (fn_7F2E50A0(self->mLayout) == 0) {
        if (ScriptLayoutStart(self) < 0) {
            return -1;
        }
        self->mUpdate = ScriptLayoutRun;
    }
    return 0;
}

static s32 ScriptLayoutUpdate(ScriptLayout* self) {
    Picture* root;

    ScriptLayoutReadMessages(self);
    root = fn_7F2E4FB0(self->mLayout, kLayoutRoot);
    if (gGameStatus & 0x8000000) {
        if (self->mIsHidden == 0) {
            root->mFlags |= kPictureUnseen;
        }
    } else if (self->mIsHidden == 0) {
        root->mFlags &= ~kPictureUnseen;
    }
    if (SituationFlagsGet(PlayHasStopped() == 1)) {     /* the game's mistake: a || was meant, as in GasMaskUpdate (a guess) */
        ScriptLayoutClose(self);
    }
    self->mUpdate(self);
    return 0;
}

static void ScriptLayoutEnd(ScriptLayout* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

static s32 ScriptLayoutInit(ScriptLayout* self, s32 name, s32 map) {
    s32 layout;

    self->mLayout = -1;
    layout = fn_7F2E4AE4(0xA557B7, 0, 0, 0x2000);
    if (layout < 0) {
        return -1;
    }
    self->mLayout = layout;
    self->mFrames = fn_7F2E4BD0(self->mLayout);
    self->mFrame = 0;
    self->mUpdate = ScriptLayoutOpen;
    self->mFlags = 4;
    self->mName = name;
    self->mMap = map;
    self->mIsHidden = 0;
    self->mIsLocked = 0;
    return 0;
}

/* 0x26E7F6 in gAllActors */
void* NewScriptLayout(s32 name, s32 map) {
    ScriptLayout* self = ActorNew(6, 0x2000, sizeof(ScriptLayout), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScriptLayoutUpdate, (ActorFunc)ScriptLayoutEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ScriptLayoutInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
