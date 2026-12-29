#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Pad.h"
#include "Game/Control.h"
#include "Game/HudFlags.h"
#include "Game/ItemWindow.h"
#include "Game/ItemPanels.h"
#include "Game/Items.h"
#include "Game/MerylAlly.h"
#include "Game/QuickChange.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/TimeBomb.h"
#include "Sound/Driver.h"

/* The windows in which the player chooses a weapon or an item. The game stands still while one is open. All that Snake has is in one
 * row that turns around, or in groups: a column of them, each with its own row. */

enum { kGroupsMost = 16, kInGroupMost = 16 };

enum { kFrames = 6 };               /* how long a step takes */
enum { kLineHeight = 71 };          /* pixels from a picture to the next one below */
enum { kBottom = 0x130 };           /* y of the lowest picture */
enum { kRowBase = 0xE9 };           /* a row's y is counted from here */
enum { kFull = 128 };               /* a picture's full alpha; also the whole that parts are taken of */

/* mState */
enum {
    kClosed = 0,
    kClosing = 1,
    kOpen = 2,
    kGroupUp = 3,                   /* the next four: something is moving */
    kGroupDown = 4,
    kRowLeft = 5,
    kRowRight = 6
};

typedef struct ItemGroup {
    s32 mCount;                     /* 0x0 */
    s32* mItems;                    /* 0x4 */
} ItemGroup;

typedef struct ItemWindow {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    Pad* mPad;                      /* 0x020 */
    s32 mByGroups;                  /* 0x024 */
    s32 mWish;                      /* 0x028  0: closed, 1: its button is held, 2: it opens */
    s32 mHeld;                      /* 0x02C  frames */
    s32 mState;                     /* 0x030 */
    s32 mGroup;                     /* 0x034 */
    s32 mChosen[kGroupsMost];       /* 0x038  in each group's list */
    s32 mGroupsBelow, mGroupsAbove; /* 0x078  how many are seen; which is which is a guess */
    s32 mBefore;                    /* 0x080  the weapon or item when it was opened */
    s32 mNow;                       /* 0x084  and the one chosen */
    s32 mOpened;                    /* 0x088  frames, up to 8 or kFrames */
    s32 mRowsOpened;                /* 0x08C  up to kFrames */
    s32 mStill;                     /* 0x090  frames, up to 5: then the help comes */
    s32 mMoved;                     /* 0x094  frames */
    s32 mNext;                      /* 0x098  only written, but while it is searched for */
    s32 mGroupCounts[kGroupsMost];  /* 0x09C  what Snake has of each */
    s32 mHas[kGroupsMost][kInGroupMost];    /* 0x0DC */
    s32 mGroupsUsed;                /* 0x4DC */
    s32 mCount;                     /* 0x4E0  all that Snake has */
    s32 mAt;                        /* 0x4E4  in mList */
    s32 mList[44];                  /* 0x4E8  the first one stands at the end again */
    u8 mRight, mLeft, mUp, mDown;   /* 0x598  how long each has been held */
    u8 mStickRight, mStickLeft, mStickUp, mStickDown;   /* 0x59C  the right stick; only written */
    s32 mStickPressed;              /* 0x5A0 */
    s32 mStick;                     /* 0x5A4 */
    s32 mBlink;                     /* 0x5A8  frames after a change */
    s32 mGroupInHand;               /* 0x5AC  the group of what Snake has in his hand */
    s32 mGroupLast;                 /* 0x5B0  of what the quick change would bring */
    s32 mButtonsBefore;             /* 0x5B4 */
    s32 mIsItems;                   /* 0x5B8  1: items, 0: weapons */
    s32* mOrder;                    /* 0x5BC */
    s32 mOrderCount;                /* 0x5C0 */
    s32 mGroupCount;                /* 0x5C4 */
    s32* mWanted;                   /* 0x5C8  the window goes there by itself; -1: nothing */
    s32 (*mIsBarred)(s32 item);     /* 0x5CC */
    void (*mDraw)(s32 x, s32 y, s32 item, s32 alpha, s32 textAlpha, s32 flags);     /* 0x5D0  as in Game/ItemPanels.h */
    s32 (*mCheck)(void);            /* 0x5D4 */
    s32 (*mQuickChange)(void);      /* 0x5D8 */
    void (*mSelect)(s32 item);      /* 0x5DC */
    void (*mShowHelp)(s32 item);    /* 0x5E0 */
    u8 x5e4_[4];
    u64 mStatusShut;                /* 0x5E8  Snake's bits: it doesn't open */
    u64 mStatusOff;                 /* 0x5F0  it closes */
    s32 mHudOff;                    /* 0x5F8  the same for HudFlagsGet's */
    s32 mHudOpen;                   /* 0x5FC  what is set while it is open */
    s32 mHudOther;                  /* 0x600  the other window's */
    s32 mStateBack, mStateOn;       /* 0x604  kRowLeft and kRowRight, for items the other way round */
    s32 mX;                         /* 0x60C */
    s32 mStep;                      /* 0x610  from a picture to the next in a row, to the left */
    s32 mGap;                       /* 0x614  the row's distance from the groups */
    s32 mGroupX;                    /* 0x618 */
    u32 mButton;                    /* 0x61C  opens it */
    u32 mButtonNow;                 /* 0x620  at once */
    s32 mIsDrawn;                   /* 0x624 */
    s16* mInHand;                   /* 0x628  in gState */
    s16* mLast;                     /* 0x62C */
    s16 mNone;                      /* 0x630 */
    u8 x632_[6];
} ItemWindow;
CHECK_OFFSETOF(ItemWindow, mList, 0x4E8);
CHECK_OFFSETOF(ItemWindow, mStatusShut, 0x5E8);
CHECK_SIZEOF(ItemWindow, 0x638);

static s32 sWeapons[21] = {5, 6, 7, 17, 10, 11, 16, 18, 15, 4, 19, 1, 3, 0, 14, 8, 9, 21, 12, 20, 13};      /* 7F47E7D0 */

static s32 sWeapons0[] = {0};
static s32 sWeapons1[] = {1, 3};
static s32 sWeapons2[] = {18, 15, 4, 19};
static s32 sWeapons3[] = {17, 10, 11, 16};
static s32 sWeapons4[] = {5, 6, 7};
static s32 sWeapons5[] = {13};
static s32 sWeapons6[] = {12, 20};
static s32 sWeapons7[] = {21};
static s32 sWeapons8[] = {8, 9};
static s32 sWeapons9[] = {14};

static ItemGroup sWeaponGroups[10] = {                                                                      /* 7F47E878 */
    {1, sWeapons0}, {2, sWeapons1}, {4, sWeapons2}, {4, sWeapons3}, {3, sWeapons4},
    {1, sWeapons5}, {2, sWeapons6}, {1, sWeapons7}, {2, sWeapons8}, {1, sWeapons9}
};
static s32 sWeaponGroupOrder[10] = {4, 3, 2, 1, 0, 9, 8, 7, 6, 5};                                          /* 7F47E8C8 */

static s32 sItems[41] = {                                                                                   /* 7F47E8F0 */
    7, 6, 16, 24, 22, 23, 26, 27, 10, 11, 9, 25, 12, 13, 14, 2, 15, 21, 31, 1, 0, 4, 5, 3, 17, 18, 34, 42, 29, 30, 19, 20, 41, 33, 32, 36,
    8, 37, 38, 39, 40
};

static s32 sItems0[] = {0};
static s32 sItems1[] = {17};
static s32 sItems2[] = {18, 34, 42};
static s32 sItems3[] = {10, 9, 25};
static s32 sItems4[] = {29, 30};
static s32 sItems5[] = {19, 20, 41};
static s32 sItems6[] = {12, 13, 11};
static s32 sItems7[] = {14, 2, 15, 21, 31};
static s32 sItems8[] = {7, 6};
static s32 sItems9[] = {16, 24, 22, 23, 26};
static s32 sItems10[] = {27};
static s32 sItems11[] = {1};
static s32 sItems12[] = {4, 5, 3};
static s32 sItems13[] = {33};
static s32 sItems14[] = {32, 36, 8};
static s32 sItems15[] = {37, 38, 39, 40};

static ItemGroup sItemGroups[16] = {                                                                        /* 7F47EA38 */
    {1, sItems0}, {1, sItems1}, {3, sItems2}, {3, sItems3}, {2, sItems4}, {3, sItems5}, {3, sItems6}, {5, sItems7},
    {2, sItems8}, {5, sItems9}, {1, sItems10}, {1, sItems11}, {3, sItems12}, {1, sItems13}, {3, sItems14}, {4, sItems15}
};
static s32 sItemGroupOrder[16] = {8, 9, 10, 3, 6, 7, 11, 0, 12, 1, 2, 4, 5, 13, 14, 15};                    /* 7F47EAB8 */

extern s32 gItemWanted;             /* 7F47E360 */
extern s32 gWeaponWanted;           /* 7F47E364 */
extern s32 lbl_805803E0;            /* 3: a window is open, 2: it has just closed (a guess) */
extern s32 lbl_8058094C;            /* frames that Snake's hands stay calm, item 5 (a guess) */

s32 fn_7F28C97C(void);

/* From the tables of the weapons or of the items. */
#define GET_GROUP_COUNT(to, self, group)                                    \
    if ((self)->mIsItems == 0) {                                            \
        (to) = sWeaponGroups[sWeaponGroupOrder[group]].mCount;              \
    } else {                                                                \
        (to) = sItemGroups[sItemGroupOrder[group]].mCount;                  \
    }
#define GET_GROUP_ITEM(to, self, group, at)                                 \
    if ((self)->mIsItems == 0) {                                            \
        (to) = sWeaponGroups[sWeaponGroupOrder[group]].mItems[at];          \
    } else {                                                                \
        (to) = sItemGroups[sItemGroupOrder[group]].mItems[at];              \
    }

/* A weapon that is used up is shown if its flag says so. A ration that is frozen is
   there also when the count is 0. */
#define IS_THERE(self, item)                                                                                            \
    (((self)->mIsItems == 0 && (AmmoCount(item) > 0 || (AmmoCount(item) == 0 && gWeaponFlags[item] & 0x4000))) ||       \
     ((self)->mIsItems == 1 && (ItemCount(item) > 0 || (item == 1 && fn_7F19A93C() & kPanelRationFrozen))))

static s32 WeaponIsBarred(s32 weapon) {
    return fn_7F28F1FC(weapon);
}

static s32 ItemIsBarred(s32 item) {
    if (item != 0 && ItemCount(item) == 0) {
        return 1;
    }
    return fn_7F28F344(item);
}

/* 1: what is in his hand is barred now, and is put away. */
static s32 ItemWindowDropBarred(ItemWindow* self) {
    if (self->mIsBarred(*self->mInHand)) {
        *self->mInHand = self->mNone;
        return 1;
    }
    return 0;
}

static s32 ItemWindowButtons(ItemWindow* self) {
    s32 status = GameStatus(0x40000000);

    return (self->mPad->mFlags & 0x103) | status;
}

/* The row of all that Snake has. */
static void ItemWindowMakeList(ItemWindow* self) {
    s32 item;
    s32 i;

    self->mCount = self->mAt = 0;
    for (i = 0; i < self->mOrderCount; i++) {
        item = self->mOrder[i];
        if (IS_THERE(self, item)) {
            self->mList[self->mCount] = item;
            if (self->mNow == item) {
                self->mAt = self->mCount;
            }
            self->mCount++;
        }
    }
    self->mList[self->mCount] = self->mList[0];
}

/* What Snake has of every group. */
static void ItemWindowMakeGroups(ItemWindow* self) {
    s32 i, j, item, used, count;

    self->mGroupLast = self->mGroupInHand = -1;
    self->mGroupsUsed = 0;
    for (i = 0; i < self->mGroupCount; i++) {
        GET_GROUP_COUNT(count, self, i);
        used = 0;
        for (j = 0; j < count; j++) {
            GET_GROUP_ITEM(item, self, i, j);
            if (IS_THERE(self, item)) {
                self->mHas[i][j] = 1;
                used++;
                if (item == *self->mInHand) {
                    self->mGroupInHand = i;
                }
                if (!(gState->mFlags & 0x200)) {
                    if (*self->mInHand == self->mNone) {
                        if (item == *self->mLast) {
                            self->mGroupLast = i;
                        }
                    } else if (item == self->mNone) {
                        self->mGroupLast = i;
                    }
                } else if (item == *self->mLast) {
                    self->mGroupLast = i;
                }
            } else {
                self->mHas[i][j] = 0;
                if (self->mChosen[i] == j) {
                    self->mChosen[i] = -1;
                }
            }
        }
        if (self->mChosen[i] == -1) {
            self->mChosen[i] = 0;
            for (j = 0; j < count; j++) {
                if (self->mHas[i][j] == 1) {
                    self->mChosen[i] = j;
                    break;
                }
            }
        }
        self->mGroupCounts[i] = used;
        if (used != 0) {
            self->mGroupsUsed++;
        }
    }
}

/* Where something is in the groups. */
static void ItemWindowFind(ItemWindow* self, s32 item, s32* group, s32* at) {
    s32 i, j;

    for (i = 0; i < self->mGroupCount; i++) {
        if (self->mIsItems == 0) {
            for (j = 0; j < sWeaponGroups[sWeaponGroupOrder[i]].mCount; j++) {
                if (item == sWeaponGroups[sWeaponGroupOrder[i]].mItems[j]) {
                    *group = i;
                    *at = j;
                    return;
                }
            }
        } else {
            for (j = 0; j < sItemGroups[sItemGroupOrder[i]].mCount; j++) {
                if (item == sItemGroups[sItemGroupOrder[i]].mItems[j]) {
                    *group = i;
                    *at = j;
                    return;
                }
            }
        }
    }
}

/* The next group with something in it, 1 or -1 at a time. */
static s32 ItemWindowNextGroup(ItemWindow* self, s32 from, s32 step) {
    s32 i = 0;
    s32 at;
    s32 count = self->mGroupCount;

    while (++i < count) {
        at = from + i * step;
        if (at < 0) {
            at += count;
        } else if (at >= count) {
            at -= count;
        }
        if (self->mGroupCounts[at] > 0) {
            return at;
        }
    }
    return from;
}

/* The next one in a group. */
static s32 ItemWindowNextInGroup(ItemWindow* self, s32 group, s32 from, s32 step) {
    s32 at, i, count;

    GET_GROUP_COUNT(count, self, group);
    i = 0;
    while (++i < count) {
        at = from + i * step;
        if (at < 0) {
            at += count;
        } else if (at >= count) {
            at -= count;
        }
        if (self->mHas[group][at] > 0) {
            return at;
        }
    }
    return from;
}

/* The shorter way to a group: 1, -1, or 0: it is there. */
static s32 ItemWindowWayToGroup(ItemWindow* self, s32 from, s32 to) {
    s32 at = from;
    s32 i, steps;
    s32 on = 0;
    s32 back = 0;
    s32 count = self->mGroupCount;

    steps = 0;
    for (i = 0; i < count; i++) {
        if (at >= count) {
            at -= count;
        }
        if (at == to) {
            on = steps;
            break;
        }
        if (self->mGroupCounts[at] > 0) {
            steps++;
        }
        at++;
    }
    steps = 0;
    for (i = 0; i < count; i++) {
        if (from < 0) {
            from += count;
        }
        if (from == to) {
            back = steps;
            break;
        }
        if (self->mGroupCounts[from] > 0) {
            steps++;
        }
        from--;
    }
    if (back <= on) {
        return back != 0 ? -1 : 0;
    }
    return on != 0 ? 1 : 0;
}

/* The same in a row: from a weapon or item to another one, in a group from place to place. */
static s32 ItemWindowWayInRow(ItemWindow* self, s32 group, s32 from, s32 to) {
    s32 at, i, steps, on, back, count;

    if (self->mByGroups == 0) {
        s32 i, count;
        s32 first = 0;
        s32 second = 0;

        count = self->mCount;
        for (i = 0; i < count; i++) {
            if (self->mList[i] == from) {
                first = i;
            }
            if (self->mList[i] == to) {
                second = i;
            }
        }
        on = second > first ? second - first : second + count - first;
        back = first > second ? first - second : first + count - second;
        if (back <= on) {
            return back != 0 ? -1 : 0;
        }
        return on != 0 ? 1 : 0;
    }
    on = 0;
    back = 0;
    GET_GROUP_COUNT(count, self, group);
    at = from;
    steps = 0;
    for (i = 0; i < count; i++) {
        if (at >= count) {
            at -= count;
        }
        if (at == to) {
            on = steps;
            break;
        }
        if (self->mHas[group][at] > 0) {
            steps++;
        }
        at++;
    }
    steps = 0;
    for (i = 0; i < count; i++) {
        if (from < 0) {
            from += count;
        }
        if (from == to) {
            back = steps;
            break;
        }
        if (self->mHas[group][from] > 0) {
            steps++;
        }
        from--;
    }
    if (back <= on) {
        return back != 0 ? -1 : 0;
    }
    return on != 0 ? 1 : 0;
}

/* All in one row: up from the chosen one, and to the side of it. moved: frames since it began to turn, less than 0 the other way. */
static void ItemWindowDrawRow(ItemWindow* self, s32 moved) {
    s32 x, alphaLast, shift, alphaFirst, part, at, partFirst;
    s32 opened = self->mOpened;
    s32 partLast, i, alpha, first, end, y, flags, pictureAlpha, textAlpha, isChosen;

    if (opened > 0) {
        alpha = opened * kFull / 8;
        first = -(self->mCount / 2);
        end = self->mCount + first;
        if (first < -4) {
            first = -4;
        }
        if (end >= 5) {
            end = 5;
        }
        if (moved != 0) {
            part = __abs(moved) * kFull / kFrames;
            if (part > kFull) {
                part = kFull;
            }
            if (self->mState == self->mStateBack) {
                partFirst = part;
                partLast = kFull - part;
                first--;
            } else if (self->mState == self->mStateOn) {
                partLast = part;
                partFirst = kFull - part;
                end++;
            }
        }
        shift = moved * kLineHeight;
        shift /= kFrames;
        alphaFirst = alpha * partFirst;
        alphaFirst /= kFull;
        alphaLast = alpha * partLast;
        alphaLast /= kFull;
        for (i = first; i < end; i++) {
            if (moved == 0) {
                pictureAlpha = alpha;
                textAlpha = alpha;
            } else if (i == first) {
                pictureAlpha = alphaFirst;
                textAlpha = alphaFirst;
            } else if (i == end - 1) {
                pictureAlpha = alphaLast;
                textAlpha = alphaLast;
            } else {
                pictureAlpha = alpha;
                textAlpha = alpha;
            }
            at = i + self->mAt;
            if (at >= self->mCount) {
                at -= self->mCount;
            }
            if (at < 0) {
                at += self->mCount;
            }
            isChosen = moved == 0 && i == 0;
            flags = 2;
            if (isChosen) {
                flags = 1;
            }
            if (self->mIsBarred(self->mList[at])) {
                flags |= 4;
            }
            if (i < 0 || (i == 0 && moved > 0)) {
                y = opened * (i * kLineHeight) / 8 + kBottom;
                y -= shift;
                self->mDraw(self->mX, y, self->mList[at], pictureAlpha, textAlpha, flags);
            } else {
                x = self->mX - opened * (self->mStep * i) / 8;
                x += self->mStep * moved / kFrames;
                self->mDraw(x, kBottom, self->mList[at], pictureAlpha, textAlpha, flags);
            }
        }
    }
}

/* The row of one group. shift: pixels that it has moved to the side; the farther from the middle, the fainter. */
static void ItemWindowDrawGroup(ItemWindow* self, s32 group, s32 shift, s32 y) {
    s32 items[17];
    s32 count, alpha, most;
    s32 opened = self->mRowsOpened;
    s32 rest, n, i, at, first, textAlphaNow, flags2, alphaNow, away, x, part, textAlpha, flags, shown;

    if (opened > 0) {
        GET_GROUP_COUNT(count, self, group);
        n = 0;
        for (i = self->mChosen[group]; i < self->mChosen[group] + count; i++) {
            at = i;
            if (i >= count) {
                at -= count;
            }
            if (self->mHas[group][at] > 0) {
                GET_GROUP_ITEM(items[n], self, group, at);
                n++;
            }
        }
        items[n] = items[0];
        most = opened * kFull / kFrames;
        most = most > 0 ? most : 0;
        away = -y;
        if (away < 0) {
            away = -away;
        }
        if (away > 59) {
            away = 59;
        }
        alpha = most - most * away / 59;
        textAlpha = (alpha + most) >> 1;
        shown = self->mGroupCounts[group];
        first = 0;
        if (group == self->mGroup && shift != 0) {
            part = __abs(shift) * kFull / self->mStep;

            if (part > kFull) {
                part = kFull;
            }
            flags = 2;
            if (self->mState == kRowLeft) {
                if (self->mIsBarred(items[n - 1])) {
                    flags |= 4;
                }
                x = self->mX + self->mStep - self->mGap;
                self->mDraw(x + shift, y + kRowBase, items[n - 1], alpha * part / kFull,
                            textAlpha * part / kFull, flags);
                rest = kFull - part;
                flags2 = 2;
                if (self->mIsBarred(items[shown - 1])) {
                    flags2 |= 4;
                }
                x = self->mX - self->mStep * (shown - 1) - self->mGap;
                self->mDraw(x + shift, y + kRowBase, items[shown - 1],
                            alpha * rest / kFull, textAlpha * rest / kFull, flags2);
                shown--;
            } else if (self->mState == kRowRight) {
                if (self->mIsBarred(items[shown])) {
                    flags |= 4;
                }
                x = self->mX - self->mStep * shown - self->mGap;
                self->mDraw(x + shift, y + kRowBase, items[shown], alpha * part / kFull,
                            textAlpha * part / kFull, flags);
                rest = kFull - part;
                flags2 = 2;
                if (self->mIsBarred(items[0])) {
                    flags2 |= 4;
                }
                x = self->mX - self->mGap;
                self->mDraw(x + shift, y + kRowBase, items[0], alpha * rest / kFull, textAlpha * rest / kFull, flags2);
                first = 1;
            }
        }
        for (at = first; at < shown; at++) {
            s32 flags;

            alphaNow = alpha;
            textAlphaNow = textAlpha;
            x = self->mX - opened * (self->mStep * at) / kFrames - self->mGap;
            flags = 2;
            if (at == 0 && group == self->mGroup) {
                if (shift == 0) {
                    flags = 1;
                }
                if (self->mState == kOpen) {
                    alphaNow = kFull;
                    textAlphaNow = kFull;
                }
            }
            if (self->mIsBarred(items[at])) {
                flags |= 4;
            }
            self->mDraw(x + shift, y + kRowBase, items[at], alphaNow, textAlphaNow, flags);
        }
    }
}

/* The column of groups. rows 0 and 1: with all their rows, 2: without the chosen one's. */
static void ItemWindowDrawGroups(ItemWindow* self, s32 x, s32 y, s32 rows) {
    s32 group, line;
    u32 color;
    s32 first = -self->mGroupsAbove;
    s32 k, top, i, to, at;
    s32 opened = self->mOpened;
    s32 n = 0;
    s32 groups[18];
    s32 end = self->mGroupsBelow;
    s32 alpha;
    s32 count = self->mGroupCount;

    for (k = self->mGroup; k > self->mGroup - count; k--) {
        to = k;
        if (to < 0) {
            to = k + count;
        }
        if (self->mGroupCounts[to] > 0) {
            groups[n++] = to;
        }
    }
    groups[n] = groups[0];
    switch (self->mState) {
    case kGroupUp:
        first--;
        break;
    case kGroupDown:
        first++;
        break;
    }
    alpha = opened * kFull / kFrames;
    for (i = first; i < end; i++) {
        at = i;
        if (at >= n) {
            at = i - n;
        }
        if (at < 0) {
            at += n;
        }
        line = kBottom - opened * (i * kLineHeight + kLineHeight) / kFrames;
        color = 0;
        if (self->mGroupLast == groups[at]) {
            color = 0x576765;
        }
        if (self->mGroupInHand == groups[at]) {
            color = 0xD7FCF;
        }
        group = groups[at];
        top = line + y;
        fn_7F19B7D0(self->mX + x + self->mGroupX, top, sWeaponGroupOrder[group], alpha, color);
        if (rows == 0 || self->mGroup != group) {
            ItemWindowDrawGroup(self, group, 0, top - kRowBase);
        } else if (rows != 2) {
            ItemWindowDrawGroup(self, group, 0, top - kRowBase);
        }
        if (self->mGroup == group && self->mRowsOpened <= 0) {
            self->mDraw(self->mX - self->mGap, top, *self->mInHand, alpha, alpha, 1);
        }
    }
}

/* The right stick as the cross's buttons. */
static s32 PadRightStick(Pad* pad) {
    s32 buttons = 0;
    u8 y = pad->mRightY;
    u8 x = pad->mRightX;

    if (x < 0x7F) {
        buttons |= kPadLeft;
    } else if (x > 0x81) {
        buttons |= kPadRight;
    }
    if (y < 0x7F) {
        buttons |= kPadUp;
    } else if (y > 0x81) {
        buttons |= kPadDown;
    }
    return buttons;
}

static s32 RationLife(void);

/* The square button uses the item at once. */
static void ItemWindowUse(ItemWindow* self) {
    if (ItemCount(self->mNow) > 0 && self->mPad->mPressed & kPadSquare) {
        switch (self->mNow) {
        case 1:
            if (!(fn_7F19A93C() & kPanelRationFrozen)) {
                if (gState->mLife + lbl_8058093C < gState->mMaxLife || SnakeStatus(0x1000000, 0) != 0) {
                    ItemUse(1, 1);
                    lbl_8058093C += RationLife();
                    SnakeStatusClear(0x1000000, 0);
                    SoundPlay(0x20, 0x3F, 0xC);
                    if (++gState->x15b8_[0] > 30000) {
                        gState->x15b8_[0] = 30000;
                    }
                }
            }
            break;
        case 24:
            if (gState->mLife + lbl_8058093C < gState->mMaxLife || SnakeStatus(0x1000000, 0) != 0) {
                ItemUse(24, 1);
                lbl_8058093C += (s32)(RationLife() / 3.33);
                SnakeStatusClear(0x1000000, 0);
                SoundPlay(0x20, 0x3F, 0xC);
                gState->x15c8_ = 0;
            }
            break;
        case 3:
            ItemUse(3, 1);
            SoundPlay(0x20, 0x3F, 0x22);
            if (SnakeStatus(0x800000000000000, 0) != 0) {
                fn_7F28C97C();
                SnakeStatusClear(0, 0x8000000000800000);
            }
            break;
        case 4:
            if (SnakeStatus(0x1000000, 0) != 0) {
                ItemUse(4, 1);
                SnakeStatusClear(0x1000000, 0);
                SoundPlay(0x20, 0x3F, 0x22);
            }
            break;
        case 5:
            ItemUse(5, 1);
            lbl_8058094C += 1800;
            if (lbl_8058094C > 1000000) {
                lbl_8058094C = 1000000;
            }
            SoundPlay(0x20, 0x3F, 0x22);
            break;
        case 27:
            if (!fn_7F28F344(27)) {
                TimeBombUse();
            }
            break;
        }
    }
}

/* What a ration gives back. */
static s32 RationLife(void) {
    if (gState->mDifficulty == 10) {
        return gState->mMaxLife;
    }
    return gState->mMaxLife / 2;
}

/* Closed, or open and nothing moves. */
static void ItemWindowStand(ItemWindow* self) {
    s32 chosen, group, isOpen, buttons, stick;

    if (SnakeStatus(0x8000000, 0) == 0 || self->mState == kClosing) {
        if (self->mWish == 0 && self->mPad->mButtons & self->mButton) {
            self->mBefore = self->mNow = *self->mInHand;
            self->mRight = self->mLeft = self->mUp = self->mDown = 0;
            self->mStickRight = self->mStickLeft = self->mStickUp = self->mStickDown = 0;
            self->mWish = 1;
            self->mHeld = 0;
            self->mStill = 0;
            self->mButtonsBefore = ItemWindowButtons(self);
        }
        if (self->mWish == 1) {
            if (self->mPad->mButtons & self->mButtonNow) {
                self->mWish = 2;
            } else if (self->mPad->mButtons & self->mButton) {
                self->mHeld++;
                if (self->mHeld >= 30) {
                    self->mWish = 2;
                }
            }
        }
    }
    if (self->mWish != 2) {
        return;
    }
    if (SnakeStatus(self->mStatusShut, 0) != 0) {
        if (self->mIsDrawn == 0 && *self->mInHand != self->mNone) {
            self->mDraw(self->mX, kBottom, *self->mInHand, kFull, kFull, 0);
            self->mIsDrawn = 1;
        }
        return;
    }
    if (self->mState != kOpen) {
        self->mState = kOpen;
        fn_7F07AA5C(0x20008000000, 0);
        PauseSet(4);
        fn_7F399F58(3, 2);
        SoundPlay(0x20, 0x3F, 0x15);
        self->mBefore = self->mNow = *self->mInHand;
        if (self->mByGroups == 0) {
            ItemWindowMakeList(self);
        } else {
            ItemWindowFind(self, *self->mInHand, &self->mGroup, &chosen);
            self->mChosen[self->mGroup] = chosen;
            ItemWindowMakeGroups(self);
            {
                s32 below = self->mGroupsUsed >= 4 ? 4 : self->mGroupsUsed;
                s32 above = self->mGroupsUsed - below;

                if (above > 1) {
                    above = 1;
                }
                self->mGroupsBelow = below;
                self->mGroupsAbove = above;
            }
        }
    }
    if (self->mByGroups == 0) {
        if (self->mOpened < 8) {
            self->mOpened++;
        }
        ItemWindowDrawRow(self, 0);
        isOpen = self->mOpened == 8;
    } else {
        if (self->mOpened < kFrames) {
            self->mOpened++;
        } else if (self->mRowsOpened < kFrames) {
            self->mRowsOpened++;
        }
        group = self->mGroup;
        ItemWindowDrawGroups(self, 0, 0, 1);
        isOpen = self->mRowsOpened == kFrames;
    }
    if (self->mState == kOpen && isOpen) {
        if (self->mStill < 5) {
            self->mStill++;
        }
        if (self->mStill == 5 && self->mNow != self->mNone) {
            self->mShowHelp(self->mNow);
            if (self->mByGroups == 0) {
                fn_7F19B8AC(0x80, 0x60, 0);
            } else {
                fn_7F19B8AC(0x8C, 0x31, 0);
            }
        }
    }
    if (self->mPad->mButtons & kPadUp) {
        self->mUp++;
    } else {
        self->mUp = 0;
    }
    if (self->mPad->mButtons & kPadDown) {
        self->mDown++;
    } else {
        self->mDown = 0;
    }
    if (self->mPad->mButtons & kPadLeft) {
        self->mLeft++;
    } else {
        self->mLeft = 0;
    }
    if (self->mPad->mButtons & kPadRight) {
        self->mRight++;
    } else {
        self->mRight = 0;
    }
    stick = PadRightStick(self->mPad);
    if (stick & kPadUp) {
        self->mStickUp++;
    } else {
        self->mStickUp = 0;
    }
    if (stick & kPadDown) {
        self->mStickDown++;
    } else {
        self->mStickDown = 0;
    }
    if (stick & kPadLeft) {
        self->mStickLeft++;
    } else {
        self->mStickLeft = 0;
    }
    if (stick & kPadRight) {
        self->mStickRight++;
    } else {
        self->mStickRight = 0;
    }
    self->mStickPressed = stick & ~self->mStick;
    self->mStick = stick;
    if (self->mIsItems == 1) {
        ItemWindowUse(self);
    }
    if (self->mState == kOpen && isOpen && *self->mWanted != -1) {
        buttons = 0;
        if (self->mByGroups == 0) {
            if (self->mNow != *self->mWanted) {
                if (ItemWindowWayInRow(self, 0, self->mNow, *self->mWanted) < 0) {
                    buttons = kPadDown;
                } else {
                    buttons = kPadUp;
                }
            } else {
                *self->mWanted = -1;
            }
        } else {
            s32 groupNow, atNow, groupTo, atTo;

            ItemWindowFind(self, *self->mWanted, &groupTo, &atTo);
            ItemWindowFind(self, self->mNow, &groupNow, &atNow);
            if (groupTo != groupNow) {
                if (ItemWindowWayToGroup(self, groupNow, groupTo) < 0) {
                    buttons = kPadDown;
                } else {
                    buttons = kPadUp;
                }
            } else if (atNow != atTo) {
                if (ItemWindowWayInRow(self, groupNow, atNow, atTo) < 0) {
                    buttons = kPadLeft;
                } else {
                    buttons = kPadRight;
                }
            } else {
                *self->mWanted = -1;
            }
        }
    } else {
        buttons = self->mPad->mPressed;
    }
    if (buttons & kPadUp || self->mUp > 30) {
        if (self->mByGroups != 0) {
            self->mState = kGroupUp;
            self->mStill = self->mMoved = 0;
        } else if (self->mCount > 1) {
            self->mState = self->mStateOn;
            self->mStill = self->mMoved = 0;
        }
    } else if (buttons & kPadRight || self->mRight > 30) {
        if ((self->mByGroups == 0 && self->mCount > 1) || (self->mByGroups != 0 && self->mGroupCounts[group] > 1)) {
            self->mState = kRowRight;
            self->mStill = self->mMoved = 0;
        }
    } else if (buttons & kPadDown || self->mDown > 30) {
        if (self->mByGroups != 0) {
            self->mState = kGroupDown;
            self->mStill = self->mMoved = 0;
        } else if (self->mCount > 1) {
            self->mState = self->mStateBack;
            self->mStill = self->mMoved = 0;
        }
    } else if (buttons & kPadLeft || self->mLeft > 30) {
        if ((self->mByGroups == 0 && self->mCount > 1) || (self->mByGroups != 0 && self->mGroupCounts[group] > 1)) {
            self->mState = kRowLeft;
            self->mStill = self->mMoved = 0;
        }
    }
}

/* From a group to the next one. */
static void ItemWindowMoveGroups(ItemWindow* self) {
    s32 moved, state;
    s32 i, shift;

    moved = self->mMoved;
    self->mMoved++;
    state = self->mState;
    if (moved == 0) {
        if (state == kGroupUp) {
            i = self->mGroupsAbove + 1;
            self->mNext = self->mGroup;
            while (--i >= 0) {
                self->mNext = ItemWindowNextGroup(self, self->mNext, 1);
            }
        } else {
            i = self->mGroupsBelow;
            self->mNext = self->mGroup;
            while (--i >= 0) {
                self->mNext = ItemWindowNextGroup(self, self->mNext, -1);
            }
        }
    }
    shift = moved * kLineHeight / kFrames;
    if (state == kGroupUp) {
        shift = -shift;
    }
    ItemWindowDrawGroups(self, 0, shift, 1);
    if (moved == kFrames) {
        SoundPlay(0x20, 0x3F, 0x17);
        if (state == kGroupUp) {
            self->mGroup = ItemWindowNextGroup(self, self->mGroup, 1);
        } else {
            self->mGroup = ItemWindowNextGroup(self, self->mGroup, -1);
        }
        GET_GROUP_ITEM(self->mNow, self, self->mGroup, self->mChosen[self->mGroup]);
        self->mState = kOpen;
    }
}

/* From a picture to the next one of the row. */
static void ItemWindowMoveRow(ItemWindow* self) {
    s32 state = self->mState;
    if (self->mByGroups == 0) {
        s32 moved, state, turned;

        moved = self->mMoved;
        self->mMoved++;
        turned = moved;
        state = self->mState;
        if (state == self->mStateBack) {
            turned = -moved;
        }
        ItemWindowDrawRow(self, turned);
        if (moved == kFrames) {
            SoundPlay(0x20, 0x3F, 0x17);
            if (state == self->mStateBack) {
                self->mAt--;
                if (self->mAt < 0) {
                    self->mAt = self->mCount - 1;
                }
            } else {
                self->mAt++;
                if (self->mAt >= self->mCount) {
                    self->mAt = 0;
                }
            }
            self->mNow = self->mList[self->mAt];
            self->mState = kOpen;
        }
    } else {
        s32 moved, group, i, shift;

        moved = self->mMoved;
        group = self->mGroup;
        self->mMoved++;
        if (moved == 0) {
            if (state == self->mStateBack) {
                self->mNext = ItemWindowNextInGroup(self, group, self->mChosen[group], -1);
            } else {
                self->mNext = self->mChosen[group];
                for (i = 0; i < self->mGroupCounts[group]; i++) {
                    self->mNext = ItemWindowNextInGroup(self, group, self->mNext, 1);
                }
            }
        }
        shift = moved * 0x62 / kFrames;
        if (state == kRowLeft) {
            shift = -shift;
        }
        ItemWindowDrawGroups(self, 0, 0, 2);
        ItemWindowDrawGroup(self, group, shift, 0);
        if (moved == kFrames) {
            SoundPlay(0x20, 0x3F, 0x17);
            if (state == self->mStateBack) {
                self->mChosen[group] = ItemWindowNextInGroup(self, group, self->mChosen[group], -1);
            } else {
                self->mChosen[group] = ItemWindowNextInGroup(self, group, self->mChosen[group], 1);
            }
            GET_GROUP_ITEM(self->mNow, self, group, self->mChosen[group]);
            self->mState = kOpen;
        }
    }
}

static void ItemWindowUpdate(ItemWindow* self) {
    s32 isChanged;
    u32 buttons;

    if (self->mIsItems == 1) {
        gItemChanged = 0;
    }
    HudFlagsClear(self->mHudOpen);
    isChanged = self->mCheck();
    buttons = self->mPad->mButtons;
    if (gPause & 2 || HudFlagsGet(self->mHudOther) || SnakeStatus(0x2080, 0) != 0) {
        self->mWish = 0;
        return;
    }
    if (HudFlagsGet(0x1000000) && !(self->mPad->mPressed & self->mButton)) {
        if (*self->mInHand != self->mNone) {
            self->mDraw(self->mX, kBottom, *self->mInHand, kFull, kFull, 0);
        }
        return;
    }
    HudFlagsClear(0x1000000);
    self->mIsDrawn = 0;
    if ((!(buttons & self->mButtonNow) && self->mState <= kOpen) || SnakeStatus(self->mStatusOff, 0) != 0 || HudFlagsGet(self->mHudOff)) {
        if (SnakeStatus(self->mStatusOff, 0) != 0 || HudFlagsGet(self->mHudOff)) {
            self->mWish = 0;
            buttons &= ~self->mButton;
        }
        if (!(buttons & self->mButton)) {
            if (self->mState == kClosed && self->mWish == 1 && self->mButtonsBefore == ItemWindowButtons(self)) {
                isChanged = self->mQuickChange();
            }
            if (self->mOpened > 0) {
                HudFlagsSet(self->mHudOpen);
                self->mState = kClosing;
                if (self->mByGroups == 0) {
                    ItemWindowDrawRow(self, 0);
                } else {
                    self->mRowsOpened = -4;
                    ItemWindowDrawGroups(self, 0, 0, 1);
                }
                if (--self->mOpened == 0) {
                    SnakeStatusClear(0x20008000000, 0);
                    lbl_805803E0 = 2;
                    PauseClear(4);
                    fn_7F39A0F4(3, 2);
                    self->mState = kClosed;
                    if (self->mBefore != self->mNow) {
                        self->mSelect(self->mNow);
                        isChanged = 1;
                        self->mBlink = 32;
                    }
                }
            }
            self->mWish = 0;
            if (isChanged == 1 && !ItemWindowDropBarred(self)) {
                SoundPlay(0x20, 0x3F, 0x14);
            }
        }
        if (self->mWish != 2) {
            self->mIsDrawn = 1;
            if (self->mBlink != 0) {
                self->mBlink--;
                if (!(self->mBlink & 4)) {
                    self->mDraw(self->mX, kBottom, *self->mInHand, kFull, kFull, 0);
                }
            } else if (*self->mInHand != self->mNone) {
                self->mDraw(self->mX, kBottom, *self->mInHand, kFull, kFull, 0);
            }
        }
        if (!(buttons & self->mButton)) {
            return;
        }
    }
    switch (self->mState) {
    case kClosing:
    case kOpen:
        HudFlagsSet(self->mHudOpen);
    case kClosed:
        ItemWindowStand(self);
        break;
    case kGroupUp:
    case kGroupDown:
        HudFlagsSet(self->mHudOpen);
        ItemWindowMoveGroups(self);
        break;
    case kRowLeft:
    case kRowRight:
        HudFlagsSet(self->mHudOpen);
        ItemWindowMoveRow(self);
        break;
    }
    if (HudFlagsGet(self->mHudOpen)) {
        lbl_805803E0 = 3;
    }
}

static void ItemWindowEnd(ItemWindow* self) {
    PauseClear(4);
    fn_7F39A0F4(3, 2);
}

void* NewWeaponWindow(s32 pad, s32 byGroups) {
    ItemWindow* self = ActorNew(10, 0x2000, sizeof(ItemWindow), 0xA0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ItemWindowUpdate, (ActorFunc)ItemWindowEnd);
        self->mPad = &gPads[pad];
        self->mByGroups = byGroups;
        self->mIsItems = 0;
        self->mInHand = &gState->mWeapon;
        self->mLast = &gState->mLastWeapon;
        self->mNone = 0;
        self->mWanted = &gWeaponWanted;
        self->mX = 0x194;
        self->mStep = 0x62;
        self->mGap = 0x1C;
        self->mGroupX = 0x46;
        self->mButton = kPadR2;
        self->mButtonNow = 0x400000;
        self->mOrder = sWeapons;
        self->mOrderCount = 21;
        self->mGroupCount = 10;
        self->mIsBarred = WeaponIsBarred;
        self->mDraw = fn_7F19B33C;
        self->mCheck = WeaponCheck;
        self->mQuickChange = WeaponQuickChange;
        self->mSelect = WeaponSelect;
        self->mShowHelp = WeaponShowHelp;
        self->mStatusShut = 0x100000000;
        self->mStatusOff = 0x2000000;
        self->mHudOff = 0x10000;
        self->mHudOpen = 0x100;
        self->mHudOther = 0x201;
        self->mStateBack = kRowLeft;
        self->mStateOn = kRowRight;
    }
    return self;
}

void* NewItemWindow(s32 pad, s32 byGroups) {
    ItemWindow* self = ActorNew(10, 0x2000, sizeof(ItemWindow), 0xA0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ItemWindowUpdate, (ActorFunc)ItemWindowEnd);
        self->mPad = &gPads[pad];
        self->mByGroups = byGroups;
        self->mIsItems = 1;
        self->mInHand = &gState->mItem;
        self->mLast = &gState->mLastItem;
        self->mNone = 0;
        self->mWanted = &gItemWanted;
        self->mX = 14;
        self->mStep = -0x62;
        self->mGap = -0x1C;
        self->mGroupX = 0;
        self->mButton = kPadL2;
        self->mButtonNow = 0x200000;
        self->mOrder = sItems;
        self->mOrderCount = 41;
        self->mGroupCount = 16;
        self->mIsBarred = ItemIsBarred;
        self->mDraw = fn_7F19AEA8;
        self->mCheck = ItemCheck;
        self->mQuickChange = ItemQuickChange;
        self->mSelect = ItemSelect;
        self->mShowHelp = ItemShowHelp;
        self->mStatusShut = 0x200000000;
        self->mStatusOff = 0x4000000;
        self->mHudOff = 0x20000;
        self->mHudOpen = 0x200;
        self->mHudOther = 0x102;
        self->mStateBack = kRowRight;
        self->mStateOn = kRowLeft;
    }
    return self;
}
