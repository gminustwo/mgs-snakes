#include "Game/TagNames.h"
#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Ease.h"
#include "Engine/gcn_dgd.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Game/Camera.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Items.h"
#include "Game/MenuFont.h"
#include "Game/PointTools.h"
#include "Game/StatusSet.h"
#include "Runtime/String.h"

/* The names over the heads of those whose dog tags Snake has. It keeps the time as well, for their birthdays: the console's clock is only
   read again when it was changed. */

typedef struct TagNames {
    Actor mActor;                   /* 0x00 */
    s32 mDistance;                  /* 0x30  how far they are seen (it isn't used) */
    u8 r, g, b, a;                  /* 0x34 */
    s32 mCounted;                   /* 0x38  gVBlankTotal in the last frame */
    s32 mDayLeft;                   /* 0x3C  pictures until midnight, counted from the start */
    s32 mDayPassed;                 /* 0x40  and how many passed */
    ConsoleClock mClock;            /* 0x44  what the console's was */
    s32 mYear, mMonth, mDay;        /* 0x4C */
    s32 mHour, mMinute, mSecond;    /* 0x58 */
    s32 mSecondAt;                  /* 0x64  gVBlankTotal then */
    TagName* mFirst;                /* 0x68 */
    TagName* mLast;                 /* 0x6C */
} TagNames;
CHECK_SIZEOF(TagNames, 0x70);

enum { kDayPictures = 24 * 60 * 60 * 60, kPartHead = 12 };


static TagNames* sTagNames;         /* 805816E8  NULL: none */
static s32 sHeld;                   /* 805816EC  how long triangle is held with one of three items */

static void TagNameUnlink(TagName* name) {
    if (sTagNames == NULL) {
        return;
    }
    if (name->mPrev == NULL) {
        sTagNames->mFirst = name->mNext;
        if (name->mNext != NULL) {
            name->mNext->mPrev = NULL;
        }
    } else {
        name->mPrev->mNext = name->mNext;
    }
    if (name->mNext == NULL) {
        sTagNames->mLast = name->mPrev;
        if (name->mPrev != NULL) {
            name->mPrev->mNext = NULL;
        }
    } else {
        name->mNext->mPrev = name->mPrev;
    }
}

/* Two sorted lists become one. */
static TagName* TagNamesMerge(TagName* a, TagName* b) {
    TagName head;
    TagName* last = &head;

    while (a != NULL && b != NULL) {
        if (a->mY <= b->mY) {
            last->mNext = a;
            last = a;
            a = a->mNext;
        } else {
            last->mNext = b;
            last = b;
            b = b->mNext;
        }
    }
    if (a == NULL) {
        last->mNext = b;
    } else {
        last->mNext = a;
    }
    return head.mNext;
}

/* From top to bottom. Only mNext is right afterwards. */
static TagName* TagNamesSort(TagName* list) {
    TagName* middle;
    TagName* end;

    if (list == NULL || list->mNext == NULL) {
        return list;
    }
    middle = list;
    end = list->mNext;
    if (end != NULL) {
        end = end->mNext;
    }
    while (end != NULL) {
        end = end->mNext;
        middle = middle->mNext;
        if (end != NULL) {
            end = end->mNext;
        }
    }
    end = middle->mNext;
    middle->mNext = NULL;
    return TagNamesMerge(TagNamesSort(list), TagNamesSort(end));
}

/* The clock's bytes have a decimal digit in each half. */
static u8 FromDecimal(u8 digits) {
    return (digits >> 4 & 0xF) * 10 + (digits & 0xF);
}

static s32 DaysOfMonth(s32 year, s32 month) {
    switch (month) {
    case 2:
        if (year % 4 == 0 && year % 100 != 0 || year % 400 == 0) {
            return 29;
        }
        return 28;
    case 4:
    case 6:
    case 9:
    case 11:
        return 30;
    default:
        return 31;
    }
}

static void TagNamesCountTime(TagNames* self) {
    ConsoleClock* clock = &gClock;
    s32 hours, minutes, seconds;

    if (gVBlankTotal >= self->mCounted) {
        self->mDayPassed += gVBlankTotal - self->mCounted;
    } else {
        self->mDayPassed += gVBlankTotal;
    }
    self->mCounted = gVBlankTotal;
    if (self->mDayPassed >= self->mDayLeft) {
        self->mDayPassed = 0;
        self->mDayLeft = kDayPictures;
        self->mDay++;
        if (self->mDay > DaysOfMonth(self->mYear, self->mMonth)) {
            self->mMonth++;
            self->mDay = 1;
        }
        if (self->mMonth > 12) {
            self->mDay = 1;
            self->mMonth = 1;
            self->mYear++;
        }
        if (self->mYear > 2100) {
            self->mYear = 2100;
            self->mDay = 1;
            self->mMonth = 1;
        }
    }
    if (self->mClock.mSecond != clock->mSecond || self->mClock.mMinute != clock->mMinute || self->mClock.mHour != clock->mHour ||
        self->mClock.mDay != clock->mDay || self->mClock.mMonth != clock->mMonth || self->mClock.mYear != clock->mYear) {
        memcpy(&self->mClock, clock, sizeof(ConsoleClock));
        minutes = (59 - FromDecimal(clock->mMinute)) * 60;
        hours = (23 - FromDecimal(clock->mHour)) * 3600;
        seconds = 60 - FromDecimal(clock->mSecond);
        seconds = minutes + seconds;
        self->mDayLeft = (hours + seconds) * 60;
        self->mDayPassed = 0;
        self->mYear = FromDecimal(clock->mYear) + 2000;
        self->mMonth = FromDecimal(clock->mMonth);
        self->mDay = FromDecimal(clock->mDay);
        self->mHour = FromDecimal(clock->mHour);
        self->mMinute = FromDecimal(clock->mMinute);
        self->mSecond = FromDecimal(clock->mSecond);
    }
    if (__abs(gVBlankTotal - self->mSecondAt) >= 60) {
        self->mSecond += __abs(gVBlankTotal - self->mSecondAt) / 60;
        self->mSecondAt = gVBlankTotal;
    }
    if (self->mSecond >= 60) {
        self->mMinute++;
        self->mSecond -= 60;
    }
    if (self->mMinute >= 60) {
        self->mHour++;
        self->mMinute = 0;
    }
    if (self->mHour >= 24) {
        self->mHour = 0;
    }
}

static void TagNameToScreen(TagName* name, Body* body) {
    Vec4 at;

    ViewGet(0);
    MatrixReadPlace(&body->mObject->mParts[kPartHead].mMatrix, &at);
    at.w = 1.0f;
    MatrixApply(&gChannels[0].mWorldToScreen, &at, &name->mSeen);
}

/* 1: it is in the picture. A w below 0 is made positive. */
static s32 TagNameIsInPicture(Vec4* seen) {
    if (seen->z > seen->w) {
        return 0;
    }
    if (seen->w < 0.0f) {
        seen->w = -seen->w;
    }
    if (seen->x > seen->w || seen->x < -seen->w) {
        return 0;
    }
    if (seen->y > seen->w || seen->y < -seen->w) {
        return 0;
    }
    return 1;
}

/* Brighter while triangle is held with one of three items in Snake's hand. Every name on the screen counts it on. */
static s32 TagNameGlow(TagName* name) {
    s32 alpha, most;

    if ((SnakeItemInUse() == 14 || SnakeItemInUse() == 15 || SnakeItemInUse() == 21) && GvPads[0].mPressures[4] > 3) {
        sHeld += 8;
    } else {
        sHeld -= 16;
    }
    if (sHeld > 30) {
        most = name->mBright * 2 + 30;
        if (sHeld > most) {
            sHeld = most;
        }
        alpha = (sHeld - 30) / 2 + 1;
    } else {
        if (sHeld < 0) {
            sHeld = 0;
        }
        alpha = 1;
    }
    if (alpha < 0) {
        alpha = 0;
    } else if (alpha > 255) {
        alpha = 255;
    }
    return alpha;
}

static void TagNamePlace(TagName* name) {
    s32 halfWidth, halfHeight;

    name->mX = (s32)(256.0f * (name->mSeen.x / name->mSeen.w)) + 256;
    name->mY = (s32)(224.0f * (name->mSeen.y / name->mSeen.w)) + 174;
    halfWidth = name->mWidth >> 1;
    halfHeight = name->mHeight >> 1;
    if (name->mX < halfWidth + 16) {
        name->mX = halfWidth + 16;
    } else if (name->mX > gChannels[0].mWidth - (halfWidth + 16)) {
        name->mX = gChannels[0].mWidth - (halfWidth + 16);
    }
    if (name->mY < halfHeight + 40) {
        name->mY = halfHeight + 40;
    } else if (name->mY > gChannels[0].mHeight - (halfHeight + 40)) {
        name->mY = gChannels[0].mHeight - (halfHeight + 40);
    }
}

static s32 TagNameHasBirthday(TagName* name) {
    if (sTagNames == NULL) {
        return 0;
    }
    if (name->mMonth != 0 && name->mDay != 0 && name->mMonth == sTagNames->mMonth && name->mDay == sTagNames->mDay) {
        return 1;
    }
    return 0;
}

static void TagNameDraw(TagName* name) {
    fn_7F0B9990(0, name->mX, name->mY + name->mDrop, 2);
    MenuTextColorCommon(0, 58, 238, 122, name->mAlpha);
    if (TagNameHasBirthday(name)) {
        MenuTextPrint("Happy birthday!!\n");
    }
    MenuTextColorCommon(0, sTagNames->r, sTagNames->g, sTagNames->b, name->mAlpha);
    MenuTextPrint("%s\n", name->mText);
    MenuTextGrayCommon(0);
}

/* not drawn in either channel */
#define IS_HIDDEN(object) (((object)->mFlags & kObjectNotIn) && ((object)->mFlags & (kObjectNotIn << 1)))

/* Whose head it hangs over in this frame, and how bright it is. Returns whether it is drawn. */
static s32 TagNameUpdate(TagName* name) {
    Body* body;
    s32 which, bright;

    if (IS_HIDDEN(name->mBody->mObject)) {
        if (name->mBody->mShadow != NULL) {
            if ((name->mBody->mShadow->mFlags & 0x100) && (name->mBody->mShadow->mFlags & 0x200)) {
                which = 0;
            } else {
                which = 1;
            }
        } else {
            which = 0;
        }
    } else {
        which = 1;
    }
    if (which == 0 && name->mSecond != NULL && !IS_HIDDEN(name->mSecond->mObject)) {
        which = 2;
    }
    if (which == 0 && name->mThird != NULL && !IS_HIDDEN(name->mThird->mObject)) {
        which = 3;
    }
    switch (which) {
    case 1:
        body = name->mBody;
        break;
    case 2:
        body = name->mSecond;
        break;
    case 3:
        body = name->mThird;
        break;
    default:
        return 0;
    }
    /* EaseAnglesBy8 takes 16-bit angles, and these are 32-bit numbers: only their upper halves are eased, from 0 to 0. The game's mistake */
    if (!IsNearer(&gChannels[0].mCamera.mRow[3], &body->mObject->mParts[kPartHead].mMatrix.mRow[3], 15000)) {
        bright = 0x20;
        EaseAnglesBy8(&name->mBright, &bright, 1);
    } else {
        bright = 0x60;
        EaseAnglesBy8(&name->mBright, &bright, 1);
    }
    TagNameToScreen(name, body);
    if (TagNameIsInPicture(&name->mSeen)) {
        name->mFrames = 120;
        name->mAlpha = TagNameGlow(name);
        TagNamePlace(name);
    } else {
        if (name->mFrames < name->mAlpha) {
            name->mAlpha = name->mFrames;
        }
        if (name->mFrames > 0) {
            if (name->mSeen.w > 0.0f) {
                TagNamePlace(name);
            }
            name->mFrames -= name->mFrames < 4 ? name->mFrames : 4;
        }
    }
    return name->mAlpha != 0;
}

static s32 TagNameFree(TagName* name) {
    TagNameUnlink(name);
    if (name != NULL) {
        GV_FreeMemory(name);
    }
    return 0;
}

static void TagNamesUpdate(TagNames* self) {
    TagName* shown;
    s32 above, distance;
    TagName* name;

    TagNamesCountTime(self);
    for (name = self->mFirst; name != NULL; name = name->mNext) {
        if (fn_7F37CE50(name->mNumber) == 0) {
            name->mIsShown = 0;
        } else {
            name->mIsShown = 1;
        }
        if (name->mIsShown) {
            name->mIsShown = TagNameUpdate(name);
        }
    }
    self->mFirst = TagNamesSort(self->mFirst);
    above = -50;
    for (shown = self->mFirst; shown != NULL; shown = shown->mNext) {
        if (shown->mIsShown) {
            distance = __abs(shown->mY - above);
            if (TagNameHasBirthday(shown)) {
                if (distance < 30) {
                    shown->mDrop = 30;
                } else if (shown->mDrop > 0) {
                    shown->mDrop--;
                }
            } else {
                if (distance < 15) {
                    shown->mDrop = 15;
                } else if (shown->mDrop > 0) {
                    shown->mDrop--;
                }
            }
            TagNameDraw(shown);
            above = shown->mY + shown->mDrop;
        }
        self->mLast = shown;
        if (shown->mNext != NULL) {
            shown->mNext->mPrev = shown;
        }
    }
    if (self->mFirst != NULL) {
        self->mFirst->mPrev = NULL;
    }
    if (self->mLast != NULL) {
        self->mLast->mNext = NULL;
    }
}

static void TagNamesEnd(TagNames* self) {
    TagName* name;
    TagName* next;

    for (name = self->mFirst; name != NULL; name = next) {
        next = name->mNext;
        TagNameFree(name);
    }
    sTagNames = NULL;
}

static s32 TagNamesInit(TagNames* self) {
    char* at;
    s32 hours, minutes, seconds;

    fn_7F0208B8();
    self->mFirst = NULL;
    self->mLast = NULL;
    self->mDistance = ScriptNumber('d', 15000);
    at = ScriptFind('c');
    if (at != NULL) {
        ScriptGoOnAt(at);
        self->r = ScriptNextNumber();
        ScriptGoOnAt(ScriptMore());
        self->g = ScriptNextNumber();
        ScriptGoOnAt(ScriptMore());
        self->b = ScriptNextNumber();
        ScriptGoOnAt(ScriptMore());
        self->a = ScriptNextNumber();
        ScriptMore();
    } else {
        self->r = 58;
        self->g = 122;
        self->b = 255;
        self->a = 128;
    }
    memcpy(&self->mClock, &gClock, sizeof(ConsoleClock));
    minutes = (59 - FromDecimal(gClock.mMinute)) * 60;
    hours = (23 - FromDecimal(gClock.mHour)) * 3600;
    seconds = 60 - FromDecimal(gClock.mSecond);
    seconds = minutes + seconds;
    self->mDayLeft = (hours + seconds) * 60;
    self->mCounted = gVBlankTotal;
    self->mDayPassed = 0;
    self->mYear = FromDecimal(gClock.mYear) + 2000;
    self->mMonth = FromDecimal(gClock.mMonth);
    self->mDay = FromDecimal(gClock.mDay);
    self->mHour = FromDecimal(gClock.mHour);
    self->mMinute = FromDecimal(gClock.mMinute);
    self->mSecond = FromDecimal(gClock.mSecond);
    self->mSecondAt = gVBlankTotal;
    return 0;
}

s32 TagNameEnd(TagName* name) {
    if (sTagNames == NULL || name == NULL) {
        return -1;
    }
    TagNameFree(name);
    return 0;
}

void* NewTagNames(void) {
    TagNames* self = ActorNew(8, 0x2000, sizeof(TagNames), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TagNamesUpdate, (ActorFunc)TagNamesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (TagNamesInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    sTagNames = self;
    return self;
}
