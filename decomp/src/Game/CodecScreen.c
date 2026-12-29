#include "Engine/NameHash.h"
#include "Game/CodecScreen.h"
#include "Game/CodecTools.h"
#include "Runtime/String.h"

enum {                              /* mState. The odd ones out start a movement and go on to the next one */
    kScreenWaits = 0,
    kScreenOpen = 1, kScreenOpening = 2, kScreenOpening2 = 3,
    kScreenRest = 4,
    kScreenCall = 5, kScreenCalling = 6, kScreenCalling2 = 7, kScreenTalk = 8,
    kScreenEndTalk = 9, kScreenEndingTalk = 10,
    kScreenRing = 11, kScreenRinging = 12,
    kScreenShowList = 13, kScreenShowingList = 14, kScreenList = 15, kScreenHideList = 16, kScreenHidingList = 17,
    kScreen18 = 18, kScreen19 = 19, kScreen20 = 20, kScreen21 = 21, kScreen22 = 22, kScreen23 = 23, kScreen24 = 24,
    kScreen25 = 25, kScreen26 = 26, kScreen27 = 27,
    kScreenClose = 28, kScreenClosing = 29, kScreenClosed = 30
};

typedef struct CodecScreen {
    Actor mActor;                   /* 0x00 */
    s32 mIsShown;                   /* 0x30 */
    s32 mState;                     /* 0x34 */
    s32 mLayout;                    /* 0x38 */
    s32 mFlickers;                  /* 0x3C  the bar in the middle changes its color */
    s32 x40_;
    s32 mFlickerTime;               /* 0x44  until it does so again */
    u8 x48_[4];
    Picture* mWhole;                /* 0x4C */
    u8 x50_[0xC];
    s32 mChosen;                    /* 0x5C  line of the list */
    s32 mShakeLength;               /* 0x60 */
    s32 mShakeSize;                 /* 0x64  pixels */
    s32 mShakeTime;                 /* 0x68 */
    s32 mIsOther;                   /* 0x6C  it has another color (a guess) */
    s8 mFlag80 : 1;                 /* 0x70 */
    s8 mShakes : 1;
    u8 x71_[3];
} CodecScreen;
CHECK_SIZEOF(CodecScreen, 0x74);

static CodecScreen* sScreen;        /* 80573280  the only one */
static s32 sDigits;                 /* 80573284  the last three of the frequency */
static s32 sShakeX;                 /* 80573288 */
static s32 sShakeY;                 /* 8057328C */

Picture* CodecScreenPicture(s32 name) {
    if (sScreen == NULL) {
        return NULL;
    }
    return fn_7F2E4FB0(sScreen->mLayout, name);
}

void CodecScreenShake(s32 on, s32 length, s32 size) {
    CodecScreen* self = sScreen;

    if (self == NULL) {
        return;
    }
    self->mShakes = on != 0;
    self->mShakeLength = length;
    self->mShakeSize = size != 0 ? size : 16;
    self->mShakeTime = 0;
}

static void ScreenShake(CodecScreen* self) {
    s32 y;
    Picture* whole = fn_7F2E4FB0(self->mLayout, 0x2A4634);
    Pair place;

    if (!self->mShakes) {
        Pair middle = {0.0f, 0.0f};

        fn_7F2E19C4(whole, &middle);
    } else {
        s32 x = -1;

        if (sShakeX < 0) {
            x = 1;
        }
        y = -1;
        if (sShakeY < 0) {
            y = 1;
        }
        sShakeX = x * ((rand() >> 16) % self->mShakeSize);
        sShakeY = y * ((rand() >> 16) % self->mShakeSize);
        place.x = sShakeX;
        place.y = sShakeY;
        fn_7F2E19C4(whole, &place);
        if (self->mShakeLength > 0) {
            if ((self->mShakeTime += 5) >= self->mShakeLength) {
                self->mShakes = 0;
            }
        }
    }
}

void CodecScreenButtons(s32 pad) {
    static s32 kArrows[3] = {0x88A13B, 0x900FF9, 0x88A141};
    s32 i;
    CodecScreen* self = sScreen;
    s32 color = 0x3DABA1;

    if (self == NULL) {
        return;
    }
    if (pad & 0x10) {
        color = 0x89ED6C;
    }
    if (pad & 0x20) {
        color = 0x89A34E;
    }
    if (!(pad & 0x30)) {
        color = 0x927BC4;
    }
    for (i = 0; i < 3; i++) {
        struct LayoutShape* shape = fn_7F2E5028(self->mLayout, kArrows[i]);

        if (shape != NULL) {
            fn_7F2E5104(shape, color, color, 1.0f);
        }
    }
}

void CodecScreenOpen(void) {
    if (sScreen == NULL) {
        return;
    }
    sScreen->mState = kScreenOpen;
}

void fn_7F194AF8(s32 which) {
    if (sScreen == NULL) {
        return;
    }
    switch (which) {
    case 0:
        sScreen->mState = kScreen19;
        break;
    case 1:
        sScreen->mState = kScreen18;
        break;
    case 2:
        sScreen->mState = kScreen23;
        break;
    }
}

s32 fn_7F194B54(void) {
    if (sScreen == NULL) {
        return -1;
    }
    switch (sScreen->mState) {
    case kScreenCalling2:
    case kScreen22:
        return 0;
    }
    return 1;
}

s32 CodecScreenShowList(s32 chosen) {
    CodecScreen* self = sScreen;

    self->mChosen = chosen;
    self->mState = kScreenShowList;
    return 0;
}

s32 CodecScreenChoose(s32 line) {
    if (sScreen == NULL) {
        return -1;
    }
    if (sScreen->mState != kScreenList) {
        return -1;
    }
    return CodecMemoryChoose(line);
}

s32 CodecScreenHideList(void) {
    sScreen->mState = kScreenHideList;
    return 0;
}

s32 fn_7F194C28(void) {
    if (sScreen == NULL) {
        return 0;
    }
    if (sScreen->mState == kScreenList || sScreen->mState == kScreenRest) {
        return 0;
    }
    return 1;
}

s32 fn_7F194C68(void) {
    if (sScreen == NULL) {
        return -1;
    }
    return (sScreen->mState == kScreenTalk || sScreen->mState == kScreenRest) ? 0 : 1;
}

s32 fn_7F194CAC(s32 state) {
    switch (state) {
    case -1:
        sScreen->mState = kScreenRest;
        break;
    case 0:
        sScreen->mState = kScreenCalling2;
        break;
    case 1:
        sScreen->mState = kScreen25;
        break;
    }
    return 0;
}

s32 fn_7F194D1C(void) {
    if (sScreen == NULL) {
        return 0;
    }
    if (sScreen->mState == kScreenTalk || sScreen->mState == kScreenRest || sScreen->mState == kScreen26) {
        return 1;
    }
    return 0;
}

s32 CodecScreenSetFrequency(s32 frequency) {
    return sDigits = frequency % 1000;
}

s32 fn_7F194D80(s32 r3) {
    if (sScreen == NULL) {
        return -1;
    }
    sScreen->mState = r3 == 0 ? kScreenCall : kScreenCalling2;
    return 0;
}

s32 fn_7F194DB8(void) {
    CodecScreen* self = sScreen;

    if (self == NULL) {
        return -1;
    }
    self->mState = kScreen27;
    return 0;
}

s32 fn_7F194DE0(void) {
    CodecScreen* self = sScreen;

    if (self == NULL) {
        return -1;
    }
    self->mState = kScreenEndTalk;
    return 0;
}

s32 fn_7F194E08(s32 unused) {
    if (sScreen == NULL) {
        return -1;
    }
    return 0;
}

s32 fn_7F194E1C(s32 isCalling) {
    CodecScreen* self = sScreen;

    if (self == NULL) {
        return -1;
    }
    self->mState = isCalling == 0 ? kScreenRest : kScreenRing;
    if (isCalling == 0) {
        struct LayoutShape* shape = fn_7F2E5028(self->mLayout, 0x1CEF4);

        if (shape == NULL) {
            return 0;
        }
        fn_7F2E5104(shape, 0x927BC4, 0x927BC4, 1.0f);
    }
    return 0;
}

s32 CodecScreenClose(void) {
    CodecScreen* self = sScreen;

    if (self == NULL) {
        return -1;
    }
    self->mState = kScreenClose;
    return 0;
}

s32 CodecScreenIsClosing(void) {
    if (sScreen == NULL) {
        return -1;
    }
    switch (sScreen->mState) {
    case kScreenClose:
    case kScreenClosing:
        return 1;
    case kScreenClosed:
        return 0;
    }
    return -1;
}

s32 CodecScreenSetShown(s32 on) {
    if (sScreen == NULL) {
        return -1;
    }
    sScreen->mIsShown = on != 0;
    return 0;
}

static void ScreenShowDigit(CodecScreen* self, s32 name, s32 digit) {
    static s32 kDigits[10] = {0x38E1D0, 0x38E1D1, 0x38E1D2, 0x38E1D3, 0x38E1D4, 0x38E1D5, 0x38E1D6, 0x38E1D7, 0x38E1D8, 0x38E1D9};
    struct LayoutShape* shape = fn_7F2E5028(self->mLayout, name);

    if (shape != NULL) {
        fn_7F2E5104(shape, kDigits[digit], kDigits[digit], 0.0f);
    }
}

static void ScreenShowFrequency(CodecScreen* self) {
    static s32 kPlaces[3] = {0xE99EA1, 0xE99EC0, 0xEA1EA0};
    s32 i;
    s32 digits = sDigits;

    for (i = 0; i < 3; i++) {
        ScreenShowDigit(self, kPlaces[i], digits % 10);
        digits /= 10;
    }
}

static void ScreenFlicker(CodecScreen* self) {
    static s32 kColors[4] = {0x8CA294, 0x8CA295, 0x8CA296, 0x8CA297};

    if (self->mFlickers != 0) {
        self->mFlickerTime -= 5;
        if (self->mFlickerTime <= 0) {
            s32 color;
            struct LayoutShape* shape;

            self->mFlickerTime += rand() % 20 + 45;
            color = kColors[rand() % 40 / 10];
            shape = fn_7F2E5028(self->mLayout, 0xC2F1E);
            if (shape != NULL) {
                fn_7F2E5104(shape, color, color, 1.0f);
            }
            shape = fn_7F2E5028(self->mLayout, 0xC339E);
            if (shape != NULL) {
                fn_7F2E5104(shape, color, color, 1.0f);
            }
        }
    }
}

#define MOVES(self) (fn_7F2E50A0((self)->mLayout) == kLayoutMoves)
#define STOP(self)                                                     \
    if (MOVES(self)) {                                                 \
        fn_7F2E4C28((self)->mLayout);                                  \
    }

static void ScreenUpdate(CodecScreen* self) {
    ScreenShowFrequency(self);
    if (self->mIsShown != 0) {
        self->mWhole->mFlags &= ~kPictureUnseen;
    } else {
        self->mWhole->mFlags |= kPictureUnseen;
    }
    self->mFlickers = 0;
    switch (self->mState) {
    case kScreenOpen:
        fn_7F2E4C98(self->mLayout, 0x8A3FB);
        self->mState = kScreenOpening;
        break;
    case kScreenClose:
        STOP(self);
        fn_7F2E4C98(self->mLayout, 0x246D94);
        self->mState = kScreenClosing;
        break;
    case kScreenClosing:
        fn_7F2E4FB0(self->mLayout, 0x2C2F54)->mFlags |= kPictureUnseen;
        if (!MOVES(self)) {
            self->mState = kScreenClosed;
            CodecScreenSetShown(0);
        }
        break;
    case kScreenOpening:
        if (!MOVES(self)) {
            s32 color = 0x958082;

            if (self->mIsOther != 0) {
                color = 0xA07B66;
            }
            fn_7F2E5104(fn_7F2E5028(self->mLayout, 0x65F89D), color, color, 1.0f);
            fn_7F2E4C98(self->mLayout, 0x88DD16);
            self->mState = kScreenOpening2;
        }
        break;
    case kScreenOpening2:
        if (!MOVES(self)) {
            self->mState = kScreenRest;
        }
        break;
    case kScreenRest:
        STOP(self);
        break;
    case kScreenCall:
        STOP(self);
        fn_7F2E4C98(self->mLayout, 0x294D0E);
        self->mState = kScreenCalling;
        break;
    case kScreenCalling:
        if (!MOVES(self)) {
            self->mState = kScreenCalling2;
        }
        break;
    case kScreenCalling2:
        self->mFlickers = 1;
        STOP(self);
        fn_7F2E4C98(self->mLayout, 0x2B91EB);
        self->mState = kScreenTalk;
        break;
    case kScreenTalk:
        self->mFlickers = 1;
        break;
    case kScreenEndTalk:
        STOP(self);
        fn_7F2E4C98(self->mLayout, 0x67CAC9);
        self->mState = kScreenEndingTalk;
        break;
    case kScreenEndingTalk:
        if (!MOVES(self)) {
            self->mState = kScreenRest;
        }
        break;
    case kScreenRing:
        STOP(self);
        fn_7F2E4C98(self->mLayout, 0x2311EC);
        self->mState = kScreenRinging;
        break;
    case kScreenRinging:
        if (!MOVES(self)) {
            fn_7F2E4C98(self->mLayout, 0x2311EC);
        }
        break;
    case kScreenShowList:
        STOP(self);
        fn_7F2E4C98(self->mLayout, 0xF9611E);
        self->mState = kScreenShowingList;
        break;
    case kScreenShowingList:
        if (!MOVES(self)) {
            ActorLink(self, NewCodecMemory(self->mLayout, self->mChosen));
            self->mState = kScreenList;
        }
        break;
    case kScreenHideList:
        STOP(self);
        ActorSendToChildren(self, 0xFF01, 0);
        fn_7F2E4C98(self->mLayout, 0x6A4CE3);
        self->mState = kScreenHidingList;
        break;
    case kScreenHidingList:
        if (!MOVES(self)) {
            self->mState = kScreenRest;
        }
        break;
    case kScreen18:
        STOP(self);
        self->mState = kScreen20;
        fn_7F2E4C98(self->mLayout, 0x5BFFA6);
        break;
    case kScreen20:
        if (!MOVES(self)) {
            self->mState = kScreen22;
        }
        break;
    case kScreen22:
        if (!MOVES(self)) {
            fn_7F2E4C98(self->mLayout, 0x9658A);
        }
        break;
    case kScreen19:
        STOP(self);
        fn_7F2E4C98(self->mLayout, 0xD8FB1C);
        self->mState = kScreen21;
        break;
    case kScreen21:
        if (!MOVES(self)) {
            self->mState = kScreenCalling2;
        }
        break;
    case kScreen23:
        STOP(self);
        fn_7F2E4C98(self->mLayout, 0x74C754);
        self->mState = kScreen24;
        break;
    case kScreen24:
        if (!MOVES(self)) {
            self->mState = kScreenCalling2;
        }
        break;
    case kScreen25:
        self->mFlickers = 1;
        STOP(self);
        self->mState = kScreen26;
        break;
    case kScreen26:
        self->mFlickers = 1;
        if (!MOVES(self)) {
            fn_7F2E4C98(self->mLayout, 0xBD2525);
        }
        break;
    case kScreen27: {
        struct LayoutShape* shape;

        self->mFlickers = 1;
        STOP(self);
        shape = fn_7F2E5028(self->mLayout, 0xA43320);
        if (shape != NULL) {
            fn_7F2E5104(shape, 0xC97194, 0xC97194, 1.0f);
        }
        self->mState = kScreenCalling2;
        break;
    }
    case kScreenClosed:
        break;
    }
    ScreenFlicker(self);
    ScreenShake(self);
}

static void ScreenEnd(CodecScreen* self) {
    if (self == sScreen) {
        sScreen = NULL;
    }
    fn_7F2E4F04(self->mLayout);
    self->mLayout = -1;
}

static s32 ScreenInit(CodecScreen* self, s32 layout, s32 isOther) {
    self->mIsShown = 1;
    self->mShakes = 0;
    self->mState = kScreenWaits;
    self->x40_ = 0;
    self->mFlickerTime = 0;
    self->mLayout = fn_7F2E4A7C(layout, 4, 0, 0x2000, 0);
    if (self->mLayout < 0) {
        return -1;
    }
    self->mFlag80 = 0;
    self->mIsOther = isOther;
    self->mWhole = fn_7F2E4FB0(self->mLayout, 0x2A4634);
    return 0;
}

void* NewCodecScreen(s32 layout, s32 isOther) {
    CodecScreen* self;

    if (sScreen != NULL) {
        return NULL;
    }
    self = CodecActorNew(1, sizeof(CodecScreen), 0xF0);
    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)ScreenUpdate, (ActorFunc)ScreenEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (ScreenInit(self, layout, isOther) != 0) {
        ActorEnd(self);
        return NULL;
    }
    sScreen = self;
    return self;
}
