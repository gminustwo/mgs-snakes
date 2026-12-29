#include "Engine/Actor.h"
#include "Engine/Object.h"
#include "Game/Control.h"
#include "Game/DizzyStars.h"
#include "Game/Effects.h"
#include "Game/HeadMarks.h"
#include "Game/HeadSign.h"
#include "Game/SleepZs.h"
#include "Game/Target.h"

/* What comes out of a figure's head: up to two sprays that follow it (they may hit whoever is in their way), and one other effect. The
   figure says when, in one word. */

enum {                              /* that word; the low bits are a kind */
    kMarksNew = 0x80000000,         /* only for the first of the two actors: there is something new */
    kMarksEnd = 0x40000000,         /* all of them end */
    kMarksHit = 0x20000000,         /* the spray hits */
    kMarksSingle = 0x10000000,      /* only the first spray */
    kMarksSpray = 0x8000,           /* another spray */
    kMarksTell = 0x800,             /* the low byte is a message to those that are there */
    kMarksKind = 0x7FFF,
    kMarksSecond = 0x4000           /* a kind's other spray */
};

enum { kMessageEnd = 0xFF01, kMessageChildEnds = 0xFF02 };

typedef struct HeadMarks {
    Actor mActor;                   /* 0x00 */
    Vec4 mOffset;                   /* 0x30  of the box that hits */
    Vec4 mSize;                     /* 0x40  and its size */
    Matrix* mPart;                  /* 0x50 */
    u32* mWhat;                     /* 0x54  only in the first of the two actors */
    void* mSpray;                   /* 0x58  these three: actors or NULL */
    void* mSpray2;                  /* 0x5C */
    void* mOther;                   /* 0x60 */
    Target* mTarget;                /* 0x64  the figure's */
    s32 mKind;                      /* 0x68 */
    Control* mControl;              /* 0x6C */
} HeadMarks;
CHECK_SIZEOF(HeadMarks, 0x70);

#define END(actor)                  \
    if ((actor) != NULL) {          \
        ActorEndIfAlive(actor);     \
    }

/* The first of the two: it looks at a word of its owner's every frame. */

static s32 MarksMessage(HeadMarks* self, s32 message, s32 value) {
    s32 spray, other, spray2;

    spray = (s32)self->mSpray;
    spray2 = (s32)self->mSpray2;
    other = (s32)self->mOther;
    switch (message) {
    case kMessageChildEnds:
        if (spray == value) {
            self->mSpray = NULL;
        }
        if (spray2 == value) {
            self->mSpray2 = NULL;
        }
        if (other == value) {
            self->mOther = NULL;
        }
        break;
    case kMessageEnd:
        ActorEnd(self);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static void MarksUpdate(HeadMarks* self) {
    u32 what = *self->mWhat;

    if (what & kMarksNew) {
        *self->mWhat = what & ~kMarksNew;
        if (what & kMarksEnd) {
            END(self->mSpray)
            END(self->mSpray2)
            END(self->mOther)
            self->mSpray2 = self->mOther = self->mSpray = NULL;
        } else if (what & kMarksSpray) {
            END(self->mSpray)
            END(self->mSpray2)
            if ((s32)(what & kMarksKind) == 12) {
                if (self->mKind & 1) {
                    what = kMarksNew | kMarksSpray | 11;
                } else {
                    what = kMarksNew | kMarksSpray | 10;
                }
            }
            if (what & kMarksHit) {
                s32 kind = what & kMarksKind;

                self->mOffset = lbl_7F493220;
                self->mSize = lbl_7F493220;
                self->mSpray = fn_7F2199B8(self->mPart, kind, self->mTarget, &self->mOffset, &self->mSize);
                self->mSpray2 = fn_7F219808(self->mPart, kind | kMarksSecond);
            } else {
                s32 kind = what & kMarksKind;

                self->mSpray = fn_7F219808(self->mPart, kind);
                self->mSpray2 = fn_7F219808(self->mPart, kind | kMarksSecond);
            }
            ActorLink(self, self->mSpray);
            ActorLink(self, self->mSpray2);
            self->mKind = what & kMarksKind;
        } else if (what & kMarksTell) {
            ActorSendToChildren(self, 0, what & 0xFF);
        } else {
            s32 kind;

            END(self->mOther)
            kind = what & kMarksKind;
            switch (kind) {
            case 0:
                self->mOther = NewSleepZs(self->mPart);
                break;
            case 1:
                self->mOther = NewDizzyStars(self->mPart, &self->mControl->mMapBit);
                break;
            case 2:
                self->mOther = NewSleepMarks(self->mPart, &self->mControl->mMapBit);
                break;
            case 3:
                self->mOther = NewStunMarks(self->mPart);
                break;
            case 4:
                self->mOther = fn_7F227E18(self->mPart);
                break;
            default:
                self->mOther = NULL;
                break;
            }
            if (self->mOther != NULL) {
                ActorLink(self, self->mOther);
            }
            self->mKind = kind;
        }
    }
}

static void MarksEnd(HeadMarks* self) {
}

static s32 MarksInit(HeadMarks* self, Matrix* part, u32* what, Target* target) {
    self->mPart = part;
    self->mWhat = what;
    self->mSpray = NULL;
    self->mSpray2 = NULL;
    self->mOther = NULL;
    self->mTarget = target;
    self->mOffset = lbl_7F493220;
    self->mSize = lbl_7F493220;
    ActorSetMessage(self, (ActorMessageFunc)MarksMessage);
    return 0;
}

void* fn_7F22D8A8(Matrix* part, u32* what, Target* target, Control* control) {
    HeadMarks* self = ActorNew(8, kActorNoLowMemory, sizeof(HeadMarks), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MarksUpdate, (ActorFunc)MarksEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mControl = control;
        if (MarksInit(self, part, what, target) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* The second one is told by a call (fn_7F22DA88), and only does something on the current map. */

static s32 ToldMarksMessage(HeadMarks* self, s32 message, s32 value) {
    s32 spray, other, spray2;

    spray = (s32)self->mSpray;
    spray2 = (s32)self->mSpray2;
    other = (s32)self->mOther;
    switch (message) {
    case kMessageChildEnds:
        if (spray == value) {
            self->mSpray = NULL;
        }
        if (spray2 == value) {
            self->mSpray2 = NULL;
        }
        if (other == value) {
            self->mOther = NULL;
        }
        break;
    case kMessageEnd:
        ActorEnd(self);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static void ToldMarksEnd(HeadMarks* self) {
}

static s32 ToldMarksInit(HeadMarks* self, Matrix* part, Target* target) {
    self->mPart = part;
    self->mSpray = NULL;
    self->mSpray2 = NULL;
    self->mOther = NULL;
    self->mTarget = target;
    self->mOffset = lbl_7F493220;
    self->mSize = lbl_7F493220;
    ActorSetMessage(self, (ActorMessageFunc)ToldMarksMessage);
    return 0;
}

void fn_7F22DA88(void* actor, s32 command) {
    HeadMarks* self = actor;
    s32 what = command;

    if (self == NULL) {
        return;
    }
    if (command & kMarksEnd) {
        END(self->mSpray)
        END(self->mSpray2)
        END(self->mOther)
        self->mSpray2 = self->mOther = self->mSpray = NULL;
    } else if (command & kMarksSpray) {
        END(self->mSpray)
        END(self->mSpray2)
        if ((command & kMarksKind) == 13) {
            if (self->mKind & 1) {
                what = kMarksSpray | 11;
            } else if (self->mKind & 8) {
                what = kMarksSpray | 14;
            } else {
                what = kMarksSpray | 10;
            }
        }
        if (!(self->mControl->mMapBit & gTextureSet)) {
            return;
        }
        if (what & kMarksHit) {
            s32 kind = what & kMarksKind;

            self->mOffset = lbl_7F493220;
            self->mSize = lbl_7F493220;
            self->mSpray = fn_7F2199B8(self->mPart, kind, self->mTarget, &self->mOffset, &self->mSize);
            if (!(what & kMarksSingle)) {
                self->mSpray2 = fn_7F219808(self->mPart, kind | kMarksSecond);
            }
        } else {
            s32 kind = what & kMarksKind;

            self->mSpray = fn_7F219808(self->mPart, kind);
            if (!(what & kMarksSingle)) {
                self->mSpray2 = fn_7F219808(self->mPart, kind | kMarksSecond);
            }
        }
        ActorLink(self, self->mSpray);
        if (!(what & kMarksSingle)) {
            ActorLink(self, self->mSpray2);
        }
        self->mKind = what & kMarksKind;
    } else if (command & kMarksTell) {
        ActorSendToChildren(self, 0, command & 0xFF);
    } else {
        u32 kind;

        END(self->mOther)
        kind = command & kMarksKind;
        switch (kind) {
        case 0:
            self->mOther = NewSleepZs(self->mPart);
            break;
        case 1:
            self->mOther = NewDizzyStars(self->mPart, &self->mControl->mMapBit);
            break;
        case 2:
            self->mOther = NewSleepMarks(self->mPart, &self->mControl->mMapBit);
            break;
        case 3:
            self->mOther = NewStunMarks(self->mPart);
            break;
        case 4:
            self->mOther = fn_7F227E18(self->mPart);
            break;
        case 5:
            self->mOther = NewDizzyStarsAbove(self->mPart, &self->mControl->mMapBit);
            break;
        case 6:
            self->mOther = NewSleepMarksAbove(self->mPart, &self->mControl->mMapBit);
            break;
        default:
            self->mOther = NULL;
            break;
        }
        if (self->mOther != NULL) {
            ActorLink(self, self->mOther);
        }
        self->mKind = kind;
    }
}

void* fn_7F22DD68(ObjectPart* part, Target* target, Control* control) {
    HeadMarks* self = ActorNew(8, kActorNoLowMemory, sizeof(HeadMarks), 0);

    if (self != NULL) {
        ActorSetFuncs(self, NULL, (ActorFunc)ToldMarksEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mControl = control;
        if (ToldMarksInit(self, &part->mMatrix, target) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
