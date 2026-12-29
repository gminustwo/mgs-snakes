#include "Engine/Actor.h"
#include "Engine/Pad.h"
#include "Game/CodecPress.h"
#include "Sound/Voice.h"

/* On the codec: what is said when L2 or R2 is pressed depends on how hard. */

enum { kPressStrengths = 4 };

struct CodecPress;
typedef void (*CodecPressAct)(struct CodecPress* self);

typedef struct CodecPress {
    Actor mActor;                   /* 0x00 */
    Pad* mPad;                      /* 0x30 */
    s32 mStep;                      /* 0x34  of mAct */
    CodecPressAct mAct;             /* 0x38 */
    s32 mSound;                     /* 0x3C  what is said next, -1: nothing */
    u32 mVoice;                     /* 0x40  0: none */
    s32 mRight[kPressStrengths];    /* 0x44  sounds */
    s32 mLeft[kPressStrengths];     /* 0x54 */
    s32 mLimits[kPressStrengths - 1];   /* 0x64  pressures between the strengths */
    s32 mPressure;                  /* 0x70  the greatest since the button is down */
    s32 mTime;                      /* 0x74  5 a frame */
    s32 mButton;                    /* 0x78  kPadL2 or kPadR2 */
    s8 mStays : 1;                  /* 0x7C */
    s8 mLeaves : 1;
    s8 mIsOff : 1;
} CodecPress;
CHECK_SIZEOF(CodecPress, 0x80);

static CodecPress* sCodecPress;     /* 80573068 */

static void CodecPressWait(CodecPress* self);

void CodecPressOff(void) {
    if (sCodecPress != NULL) {
        sCodecPress->mIsOff = 1;
    }
}

void CodecPressOn(void) {
    if (sCodecPress != NULL) {
        sCodecPress->mIsOff = 0;
    }
}

void CodecPressLeave(void) {
    if (sCodecPress != NULL) {
        sCodecPress->mLeaves = 1;
    }
}

void CodecPressSetSounds(s32 isLeft, s32* sounds) {
    s32* to;
    s32 i;

    if (sCodecPress != NULL) {
        if (isLeft == 0) {
            to = sCodecPress->mRight;
        } else {
            to = sCodecPress->mLeft;
        }
        for (i = 0; i < kPressStrengths; i++) {
            to[i] = sounds[i];
        }
    }
}

static void CodecPressSetAct(CodecPress* self, CodecPressAct act) {
    self->mAct = act;
    self->mStep = 0;
}

static void CodecPressSpeak(CodecPress* self) {
    switch (self->mStep) {
    case 0:
        if (self->mSound <= 0) {
            CodecPressSetAct(self, CodecPressWait);
            self->mSound = -1;
        } else {
            self->mVoice = fn_800501FC(self->mSound & 0xFFFF, 100, NULL, 0, 0, 0, 8, 0, 0, 0);
            self->mStep = 1;
        }
        break;
    case 1:
        if (fn_80051BB0(self->mVoice, 0, 0) == 0) {
            self->mStep = 2;
        }
        break;
    case 2:
        if (self->mVoice != 0) {
            fn_80050B54(self->mVoice, 0);
            self->mVoice = 0;
        }
        self->mSound = -1;
        CodecPressSetAct(self, CodecPressWait);
        if (self->mLeaves) {
            self->mStays = 0;
        }
        break;
    }
}

static void CodecPressWait(CodecPress* self) {
    s32 limit;
    s32* sounds;
    s32 left, right, i, strength;
    u8 pressure;

    switch (self->mStep) {
    case 0:
        self->mStep = 1;
        break;
    case 1:
        if (!self->mIsOff && (self->mPad->mPressed & (kPadL2 | kPadR2))) {
            self->mTime = 0;
            self->mStep = 2;
            right = self->mPad->mButtons & kPadR2 ? self->mPad->mPressures[11] : 0;
            left = self->mPad->mButtons & kPadL2 ? self->mPad->mPressures[10] : 0;
            if (right >= left) {
                self->mButton = kPadR2;
                self->mPressure = right;
            } else {
                self->mButton = kPadL2;
                self->mPressure = left;
            }
        }
        break;
    case 2:
        if (!(self->mPad->mButtons & self->mButton)) {
            self->mStep = 3;
            break;
        }
        if ((self->mTime += 5) >= 30) {
            self->mStep = 3;
            break;
        }
        pressure = self->mButton & kPadR2 ? self->mPad->mPressures[11] : self->mPad->mPressures[10];
        if (pressure > self->mPressure) {
            self->mPressure = pressure;
        }
        break;
    case 3:
        sounds = self->mButton & kPadR2 ? self->mRight : self->mLeft;
        limit = self->mPressure;
        strength = 0;
        for (i = 0; i < kPressStrengths - 1; i++) {
            if (self->mLimits[i] < limit) {
                strength++;
            }
        }
        self->mSound = sounds[strength];
        if (self->mSound < 0) {
            self->mStep = 1;
        } else {
            CodecPressSetAct(self, CodecPressSpeak);
        }
        break;
    }
    if (self->mLeaves) {
        self->mStays = 0;
    }
}

static void CodecPressUpdate(CodecPress* self) {
    self->mPad = GvPads;
    self->mAct(self);
    if (!self->mStays) {
        ActorSendToOwner(self, 1, 0);
        ActorEnd(self);
    }
}

static void CodecPressEnd(CodecPress* self) {
    if (sCodecPress == self) {
        sCodecPress = NULL;
    }
}

/* The fourth one isn't used. */
static s32 sLimits[kPressStrengths] = {0x40, 0x80, 0xC4, 0xFF};

static s32 CodecPressInit(CodecPress* self) {
    s32 i;

    if (sCodecPress != NULL) {
        return -1;
    }
    sCodecPress = self;
    self->mSound = -1;
    self->mVoice = 0;
    for (i = 0; i < kPressStrengths; i++) {
        self->mRight[i] = self->mLeft[i] = -1;
    }
    for (i = 0; i < kPressStrengths - 1; i++) {
        self->mLimits[i] = sLimits[i];
    }
    self->mStays = 1;
    self->mLeaves = 0;
    CodecPressSetAct(self, CodecPressWait);
    return 0;
}

void* NewCodecPress(void) {
    CodecPress* self;

    if (sCodecPress != NULL) {
        return NULL;
    }
    self = ActorNew(1, 0x2000, sizeof(CodecPress), 0xF0);
    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)CodecPressUpdate, (ActorFunc)CodecPressEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (CodecPressInit(self) != 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
