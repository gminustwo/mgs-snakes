#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Script.h"
#include "Game/GameTask.h"
#include "Game/Layout.h"
#include "Game/Picture.h"
#include "Sound/Voice.h"

/* A whole screen of pictures with sounds, while the world isn't drawn: the script gives a number from 0 to 9, whose picture appears and whose
   pieces change their colors. What it is in the game isn't known. */

enum { kNumbers = 10, kFades = 4 };

enum {                              /* the names of its movements */
    kMoveBegin = 0x8A3FB, kMoveKind0 = 0xB1F9E0, kMoveKind0End = 0xCA6DAC, kMoveKind1 = 0x5BE19, kMoveKind1End = 0x18B43,
    kMoveKind2 = 0x2D0725, kMoveKind2Again = 0x298573, kMoveKind2End = 0x900AF3, kMoveKind3End = 0xC9CCF7
};

#define kIsShown 2LL                /* mFlags */
#define kStarts 0x400000000LL
#define kRuns 0x800000000LL
#define kFadeIsOver 0x20000000000LL /* NumberFade.mFlags */

/* A piece that goes from one color to another. */
typedef struct NumberFade {
    f32 mPart;                      /* 0x00  0 to 1 */
    s32 mFrames;                    /* 0x04  left */
    s32 mTo, mFrom;                 /* 0x08  names of its colors */
    s32 mShape;                     /* 0x10  its name, 0: none */
    s64 mFlags;                     /* 0x18 */
} NumberFade;
CHECK_SIZEOF(NumberFade, 0x20);

typedef struct NumberScreen {
    Actor mActor;                   /* 0x00 */
    s32 mLayout;                    /* 0x30 */
    s32 mMove;                      /* 0x34 */
    u8 x38_[0xC];
    s32 mOnEnd;                     /* 0x44  the script's function, 0: none */
    s32 mName;                      /* 0x48 */
    u8 x4c_[4];
    s64 mFlags;                     /* 0x50 */
    NumberFade mFades[kFades];      /* 0x58 */
    s32 mNumber;                    /* 0xD8 */
    s32 mKind;                      /* 0xDC  0 to 3 */
    s32 mRounds;                    /* 0xE0  how often its movement was started again */
    s32 xe4_;                       /* 0xE4  the script's p */
    s32 (*mUpdate)(struct NumberScreen* self);  /* 0xE8 */
    s32 mSecondFlags;               /* 0xEC  the second channel's, -1: it was off */
} NumberScreen;
CHECK_SIZEOF(NumberScreen, 0xF0);

static u8 sNever;                   /* only cleared */

static void NumberShow(NumberScreen* self, s32 isShown) {
    static const s32 kPictures[kNumbers] = {0xDDEEF8, 0xC542C8, 0x1A1326, 0xC28E33, 0xAD0A76, 0xBA1248, 0xAD0A77, 0x563293, 0x9229D,
        0x441223};
    Picture* picture = fn_7F2E4FB0(self->mLayout, kPictures[self->mNumber]);

    if (picture != NULL) {
        if (isShown != 0) {
            picture->mFlags &= ~kPictureUnseen;
        } else {
            picture->mFlags |= kPictureUnseen;
        }
    }
}

static s32 NumberAppear(NumberScreen* self) {
    if (self->mFlags & kIsShown) {
        return 0;
    }
    NumberShow(self, 1);
    self->mFlags |= kIsShown;
    return 0;
}

static s32 NumberFadeUpdate(NumberScreen* self, NumberFade* fade);

static void NumberScreenUpdate(NumberScreen* self) {
    s32 i;

    self->mUpdate(self);
    if (self->mKind == 0) {
        for (i = 0; i < kFades; i++) {
            NumberFadeUpdate(self, &self->mFades[i]);
        }
    }
}

static void NumberFadeStep(s32 layout, s32 name, s32 from, s32 to, NumberFade* fade);

static s32 NumberFadeUpdate(NumberScreen* self, NumberFade* fade) {
    if (!(fade->mFlags & kFadeIsOver)) {
        NumberFadeStep(self->mLayout, fade->mShape, fade->mFrom, fade->mTo, fade);
    } else {
        return 0;
    }
    return 1;
}

static void NumberFadeStep(s32 layout, s32 name, s32 from, s32 to, NumberFade* fade) {
    struct LayoutShape* shape;

    if (name == 0) {
        return;
    }
    shape = fn_7F2E5028(layout, name);
    if (shape == NULL) {
        return;
    }
    fade->mPart += (1.0f - fade->mPart) / fade->mFrames;
    fade->mFrames--;
    fn_7F2E5104(shape, from, to, fade->mPart);
    if (fade->mPart == 1.0f || fade->mFrames == 0) {
        fade->mFlags = kFadeIsOver;
    }
}

static void NumberFadesFirst(NumberScreen* self);
static void NumberFadesSecond(NumberScreen* self);

#define SPEAK(sound) fn_800501FC(sound, 100, NULL, 0, 0, 0, 0x23, 0, 0, 0)

static void NumberScreenBegin(NumberScreen* self) {
    switch (self->mKind) {
    case 0:
        gChannels[kChannelMain].mFlags = 0;
        if (gChannels[kChannelSecond].mFlags != 0) {
            self->mSecondFlags = gChannels[kChannelSecond].mFlags;
        } else {
            self->mSecondFlags = -1;
        }
        gChannels[kChannelSecond].mFlags = 0;
        self->mMove = kMoveKind0;
        NumberFadesFirst(self);
        NumberFadesSecond(self);
        break;
    case 1:
        SPEAK(0x1E6);
        self->mMove = kMoveKind1;
        break;
    case 2:
    case 3:
        self->mMove = kMoveKind2;
        break;
    }
}

static void NumberFadesFirst(NumberScreen* self) {
    static const s32 kColors[kNumbers] = {0x63E30D, 0x63D4DC, 0x63DFD6, 0x63DAD6, 0x8092BD, 0x63C7D6, 0x8092BE, 0x63EEDE, 0x63EF60,
        0x63D7D9};

    self->mFades[0].mShape = 0xB3B7E4;
    self->mFades[2].mShape = 0x1D1AE7;
    self->mFades[0].mTo = 0x63F469;
    self->mFades[0].mFrom = 0x7E8D5E;
    self->mFades[2].mTo = kColors[self->mNumber];
    self->mFades[2].mFrom = self->mFades[2].mTo;
    self->mFades[0].mFlags = 0;
    self->mFades[0].mPart = 0.0f;
    self->mFades[0].mFrames = 1;
    self->mFades[2].mFlags = 0;
    self->mFades[2].mPart = 0.0f;
    self->mFades[2].mFrames = 1;
}

static void NumberFadesSecond(NumberScreen* self) {
    static const s32 kColors2[kNumbers] = {0x3E50E, 0x3D6DD, 0x3E1D7, 0x3DCD7, 0x4065A, 0x3C9D7, 0x80D2D2, 0x3F0DF, 0x3F161, 0x3D9DA};

    self->mFades[1].mShape = 0xB7B924;
    self->mFades[3].mShape = 0x211C27;
    self->mFades[1].mTo = 0x3F66A;
    self->mFades[1].mFrom = 0x7ECD72;
    self->mFades[3].mTo = kColors2[self->mNumber];
    self->mFades[3].mFrom = self->mFades[3].mTo;
    self->mFades[1].mFlags = 0;
    self->mFades[1].mPart = 0.0f;
    self->mFades[1].mFrames = 1;
    self->mFades[3].mFlags = 0;
    self->mFades[3].mPart = 0.0f;
    self->mFades[3].mFrames = 1;
}

static s32 NumberScreenMove(NumberScreen* self) {
    s32 left = fn_7F2E50A0(self->mLayout);

    if (left != kLayoutMoves && self->mFlags & kRuns) {
        switch (self->mMove) {
        case kMoveBegin:
            self->mFlags |= kStarts;
            NumberScreenBegin(self);
            break;
        case kMoveKind0:
            NumberShow(self, 0);
            self->mMove = kMoveKind0End;
            self->mFlags |= kStarts;
            break;
        case kMoveKind2:
            self->mMove = kMoveKind2Again;
            self->mFlags |= kStarts;
            break;
        case kMoveKind1:
            if (self->mRounds < 1) {
                self->mMove = kMoveKind1;
                self->mFlags |= kStarts;
                self->mRounds++;
            } else {
                self->mMove = kMoveKind1End;
                self->mFlags |= kStarts;
            }
            break;
        case kMoveKind2Again:
            if (self->mRounds < 1) {
                self->mMove = kMoveKind2Again;
                self->mFlags |= kStarts;
                self->mRounds++;
            } else if (self->mKind == 2) {
                self->mMove = kMoveKind2End;
                self->mFlags |= kStarts;
            } else {
                self->mMove = kMoveKind3End;
                self->mFlags |= kStarts;
            }
            break;
        case kMoveKind1End:
        case kMoveKind2End:
        case kMoveKind3End:
            if (self->mOnEnd != 0) {
                GameScriptCallInPlay(self->mOnEnd, NULL);
            }
            ActorEnd(self);
            break;
        case kMoveKind0End:
            if (self->mOnEnd != 0) {
                GameScriptCallInPlay(self->mOnEnd, NULL);
            }
            ActorEnd(self);
            break;
        }
        self->mFlags &= ~kRuns;
        return 0;
    }
    if (left != kLayoutMoves && self->mFlags & kStarts && left == 0) {
        if (self->mMove != kMoveKind0) {
            fn_7F2E4C98(self->mLayout, self->mMove);
        }
        self->mFlags |= kRuns;
        self->mFlags &= ~kStarts;
    }
    return 0;
}

/* Something happens in a movement. */
static void NumberScreenEvent(NumberScreen* self, s32 event, s32 value) {
    switch (event) {
    case 0xAF8EE7:
        NumberAppear(self);
        break;
    case 0x28AEA3:
        SPEAK(0x1E7);
        break;
    case 0x381740:
        SPEAK(0x1E8);
        break;
    case 0x7B2688:
        SPEAK(0x1E6);
        break;
    case 0xCDF40E:
        if (self->mRounds < 1) {
            SPEAK(0x1E9);
        }
        break;
    case 0xCDF40F:
        if (self->mRounds < 1) {
            SPEAK(0x1EA);
        }
        break;
    case 0x3E8D58:
        SPEAK(0x1EB);
        break;
    }
}

static void NumberScreenEnd(NumberScreen* self) {
    gChannels[kChannelMain].mFlags = kChannelOn;
    if (self->mSecondFlags != -1) {
        gChannels[kChannelSecond].mFlags = self->mSecondFlags;
    }
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

static s32 NumberScreenInit(NumberScreen* self) {
    self->mLayout = fn_7F2E4A7C(0x26F3E2, 4, 0, 0, 1);
    fn_7F2E4B08(self->mLayout, self, (void (*)(void*, s32, s32))NumberScreenEvent);
    self->mMove = kMoveBegin;
    self->mUpdate = NumberScreenMove;
    self->mKind = ScriptNumber('m', 0);
    self->mNumber = ScriptNumber('b', 0);
    self->mOnEnd = ScriptNumber('n', 0);
    self->xe4_ = ScriptNumber('p', 0);
    self->mFlags = kStarts;
    self->mSecondFlags = -1;
    sNever = 0;
    return 0;
}

void* NewNumberScreen(s32 name) {
    NumberScreen* self = ActorNew(10, 0x2000, sizeof(NumberScreen), 0xFE);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)NumberScreenUpdate, (ActorFunc)NumberScreenEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    self->mName = name;
    if (NumberScreenInit(self) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
