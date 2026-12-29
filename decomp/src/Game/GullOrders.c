#include "Engine/Math.h"
#include "Engine/Script.h"
#include "Game/AimTarget.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Gull.h"
#include "Game/Map.h"
#include "Game/MapBoxes.h"
#include "Game/PointTools.h"
#include "Game/Situation.h"
#include "Game/Status.h"
#include "Game/WeaponUse.h"
#include "Sdk/MTX.h"

/* What the flock notices, and the orders that a stage's messages give it. An order is for some of the gulls: those in the right state, often
 * only those in a box or near a place. Each gull takes one order in a frame, the first that fits; what it does then is in the file before
 * (GullTakeOrder). */

enum { kGullsPeckFrames = 360 };

static void StartleKind0(GullFlock* flock);
static void GullsSitOnBox(GullFlock* flock);
static void GullsStartle(GullFlock* flock, s32 unused, Vec4* at, s32 range);

void GullFlockSense(GullFlock* flock) {
    Gull* gull;
    s32 i;

    flock->mFlagsBefore = flock->mFlags;
    flock->mFlags = 0;
    flock->mGathered = 0;
    for (i = 0; i < kGullOrders; i++) {
        flock->mOrdersTaken[i] = 0;
        flock->mOrdersGiven[i] = 0;
    }
    switch (lbl_80556E14) {
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
        flock->mFlags |= kGullsHearLittle;
        flock->mNoise = gNoisePlace;
        break;
    case 9:
    case 10:
        flock->mFlags |= kGullsHearNoise;
        flock->mNoise = gNoisePlace;
        break;
    case 11:
    case 12:
        flock->mFlags |= kGullsHearLoud;
        flock->mNoise = gNoisePlace;
        break;
    }
    if (!(flock->mFlags2 & 0x10) && (gGameStatus & 0x10)) {
        flock->mFlags |= kGullsHearLoud;
        flock->mNoise = gSnakePosition;
    }
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (gull->mMode == 1) {
            flock->mFlags |= kGullsHearGull;
            flock->mGullPlace = gull->mPosition;
        }
        if (gull->mState == 9) {
            flock->mFlags |= kGullsState9;
        }
        if (gull->mState == 10) {
            flock->mFlags |= kGullsState10;
        }
        if (gull->mState >= 17 && gull->mState <= 19) {
            flock->mFlags |= kGullsAtSnake;
            flock->mGathered++;
        }
    }
    if (lbl_80580B4C != NULL && (gSnakeStatus & 0x4000) && !(gSnakeStatus & 0x400000000000000LL) && !(gSnakeStatus & 0x80000000000LL)
        && !(gSnakeStatus & 0x40000) && !(gSnakeStatus & 0x8000000000000LL)) {
        if (flock->mSnakeStill < kGullsPeckFrames) {
            flock->mSnakeStill++;
        }
    } else {
        flock->mSnakeStill = 0;
    }
    if (flock->mPecks >= 20) {
        GullFlockHurtSnake(flock);
        flock->mPecks = 0;
    }
    if (SnakeActorPtr != NULL && (gSnakeStatus & 0x1000)) {
        Object* object = SnakeActorPtr->mObject;
        Vec4 sum;

        PSVEC4Add(&object->mParts[6].mMatrix.mRow[3], &object->mParts[10].mMatrix.mRow[3], &sum);
        PSVEC4Scale(&sum, &flock->mSnakeMiddle, 0.5f);
    }
    if (!(gSnakeStatus & 0x400000000000LL) && (gSnakeStatus & 0x40000000000LL)) {
        Vec4 min, max;

        min.x = gSnakePosition.x - 400.0f;
        min.y = gSnakePosition.y - 1250.0f;
        min.z = gSnakePosition.z - 400.0f;
        max.x = 400.0f + gSnakePosition.x;
        max.y = 1250.0f + gSnakePosition.y;
        max.z = 400.0f + gSnakePosition.z;
        for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
            if (gull->mState >= 29 && BoxHasPoint(&gull->mPosition, &min, &max)) {
                gSnakeStatus |= 0x400000000000LL;
                return;
            }
        }
    }
    flock->mFlags2 = 0x10;
}

static void StartleKind1(GullFlock* flock) {
    if (flock->mFlags & kGullsHearGull) {
        GullsStartle(flock, 8, &flock->mGullPlace, 2000);
    } else {
        StartleKind0(flock);
    }
}

static void StartleKind2(GullFlock* flock) {
    if (flock->mFlags & kGullsHearNoise) {
        GullsStartle(flock, 8, &flock->mNoise, 2000);
    } else if (flock->mFlags & kGullsHearLoud) {
        GullsStartle(flock, 8, &flock->mNoise, 5000);
    } else {
        StartleKind0(flock);
        if (flock->mFlags & kGullsHearGull) {
            GullsStartle(flock, 8, &flock->mGullPlace, 5000);
        }
    }
}

static void StartleKind3(GullFlock* flock) {
    GullsStartle(flock, 8, &gSnakePosition, 3000);
    if (flock->mFlags & kGullsHearLittle) {
        GullsStartle(flock, 8, &flock->mNoise, 2000);
    } else if (flock->mFlags & kGullsHearNoise) {
        GullsStartle(flock, 8, &flock->mNoise, 3000);
    } else if (flock->mFlags & kGullsHearLoud) {
        GullsStartle(flock, 8, &flock->mNoise, 5000);
    } else {
        StartleKind0(flock);
        if (flock->mFlags & kGullsHearGull) {
            GullsStartle(flock, 8, &flock->mGullPlace, 5000);
        }
    }
}

static void StartleKind4(GullFlock* flock) {
    if (flock->mFlags & kGullsHearNoise) {
        GullsStartle(flock, 8, &flock->mNoise, 3000);
    } else if (flock->mFlags & kGullsHearLoud) {
        GullsStartle(flock, 8, &flock->mNoise, 5000);
    } else if (flock->mFlags & kGullsHearGull) {
        GullsStartle(flock, 8, &flock->mGullPlace, 5000);
    } else {
        StartleKind0(flock);
    }
}

static void StartleKind0(GullFlock* flock) {
    if (flock->mFlags & kGullsHearLittle) {
        GullsStartle(flock, 8, &flock->mNoise, 2500);
    } else if (flock->mFlags & kGullsHearNoise) {
        GullsStartle(flock, 8, &flock->mNoise, 5000);
    } else if (flock->mFlags & kGullsHearLoud) {
        GullsStartle(flock, 8, &flock->mNoise, 10000);
    }
}

void GullFlockStartle(GullFlock* flock) {
    switch (flock->mKind) {
    case 1:
        StartleKind1(flock);
        break;
    case 2:
        StartleKind2(flock);
        break;
    case 3:
        StartleKind3(flock);
        break;
    case 4:
        StartleKind4(flock);
        break;
    case 0:
    default:
        StartleKind0(flock);
        break;
    }
    if (flock->mSnakeStill >= kGullsPeckFrames) {
        GullsSitOnBox(flock);
    }
}

void GullFlockTell(GullFlock* flock, s32 what) {
    if (flock->mScript != 0) {
        ScriptArgs args;
        s32 value = what;

        args.mCount = 1;
        args.mValues = &value;
        ScriptCall(flock->mScript, &args);
    }
}

void GullFlockAdd(GullFlock* flock, Gull* gull) {
    if (flock->mFirst == NULL) {
        flock->mLast = gull;
        flock->mFirst = gull;
        gull->mPrevGull = NULL;
        gull->mNextGull = NULL;
    } else {
        flock->mLast->mNextGull = gull;
        gull->mPrevGull = flock->mLast;
        gull->mNextGull = NULL;
        flock->mLast = gull;
    }
}

void GullFlockRemove(GullFlock* flock, Gull* gull) {
    if (gull->mPrevGull == NULL) {
        flock->mFirst = gull->mNextGull;
        if (gull->mNextGull != NULL) {
            gull->mNextGull->mPrevGull = NULL;
        }
    } else {
        gull->mPrevGull->mNextGull = gull->mNextGull;
    }
    if (gull->mNextGull == NULL) {
        flock->mLast = gull->mPrevGull;
        if (gull->mPrevGull != NULL) {
            gull->mPrevGull->mNextGull = NULL;
        }
    } else {
        gull->mNextGull->mPrevGull = gull->mPrevGull;
    }
}

/* A box of that size to both sides of a place. */
#define BOX_AROUND(at, size)          \
    min.x = (at)->x - size;           \
    min.y = (at)->y - size;           \
    min.z = (at)->z - size;           \
    max.x = (at)->x + size;           \
    max.y = (at)->y + size;           \
    max.z = (at)->z + size

s32 GullsNear(Vec4* at, s32 range) {
    GullFlock* flock = lbl_805816F0;
    Gull* gull;
    Vec4 way;
    Vec4 min, max;
    f32 size;

    if (flock == NULL) {
        return 0;
    }
    size = range;
    BOX_AROUND(at, size);
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (gull->mState != 36 && BoxHasPoint(&gull->mPosition, &min, &max)) {
            PSVEC4Subtract(&gull->mPosition, at, &way);
            if (fn_7F17413C(&way) < range) {
                return 1;
            }
        }
    }
    return 0;
}

s32 GullsGoTo(Vec4* at, f32 x, f32 y, f32 z) {
    GullFlock* flock = lbl_805816F0;
    Gull* gull;
    Vec4 min, max;

    if (flock == NULL) {
        return 0;
    }
    min.x = at->x - x;
    min.y = at->y - y;
    min.z = at->z - z;
    max.x = at->x + x;
    max.y = at->y + y;
    max.z = at->z + z;
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (gull->mState != 36) {
            if (BoxHasPoint(&gull->mGoal, &min, &max)) {
                return 1;
            }
            if (BoxHasPoint(&gull->mTo, &min, &max)) {
                return 1;
            }
        }
    }
    return 0;
}

/* The functions of the orders: message is the order, its first word the order's number and index its place among the messages. */

#define TAKES(gull) ((gull)->mOrderFrom == -1)

#define GIVE(gull)                              \
    gull->mOrder = order;                       \
    gull->mOrderFrom = index;                   \
    flock->mOrdersGiven[gull->mOrderFrom]++

/* A box given by its corners, in the message's words from there on. */
#define READ_BOX(words) \
    min.x = (words)[1]; \
    min.y = (words)[2]; \
    min.z = (words)[3]; \
    max.x = (words)[4]; \
    max.y = (words)[5]; \
    max.z = (words)[6]

#define READ_PLACE(words, n)    \
    at.x = (words)[n];          \
    at.y = (words)[n + 1];      \
    at.z = (words)[n + 2];      \
    at.w = 1.0f

/* One of the map's named boxes. */
#define FIND_BOX(name)                                          \
    MapBoxFind(MapsGrounds(flock->mMap), name, &cell, &box);    \
    if (cell == NULL || box == NULL) {                          \
        return;                                                 \
    }                                                           \
    min.x = cell->mX + box->mMinX;                              \
    min.y = cell->mY + box->mMinY;                              \
    min.z = cell->mZ + box->mMinZ;                              \
    max.x = cell->mX + box->mMaxX;                              \
    max.y = cell->mY + box->mMaxY;                              \
    max.z = cell->mZ + box->mMaxZ

static void Order1And2(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;

    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState >= 2 && gull->mState <= 3 && gull->mState < 29) {
            GIVE(gull);
        }
    }
}

static void Order3(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;

    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState == 0 && gull->mState < 29) {
            GIVE(gull);
        }
    }
}

static void Order4(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;

    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState >= 2 && gull->mState <= 3) {
            GIVE(gull);
        }
    }
}

static void Order5(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;

    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState >= 2 && gull->mState <= 3 && gull->mState < 29) {
            GIVE(gull);
        }
    }
}

static void Order9(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;

    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState >= 2 && gull->mState <= 3 && gull->mState < 29) {
            GIVE(gull);
        }
    }
}

static void Order11(GullFlock* flock, Message* message, s32 order, s32 index) {
    s32 range;
    Gull* gull;
    s32* words = message->mWords;
    Vec4 at;

    READ_PLACE(words, 1);
    range = words[4];
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState >= 2 && gull->mState <= 5 && gull->mState < 29 && IsNearer(&gull->mPosition, &at, range)) {
            GIVE(gull);
        }
    }
}

static void Order10(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;
    GroundCell* cell;
    NamedBox* box;
    Vec4 min, max;

    FIND_BOX(message->mWords[1]);
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState >= 2 && gull->mState <= 3 && gull->mState < 29 && BoxHasPoint(&gull->mPosition, &min, &max)) {
            GIVE(gull);
        }
    }
}

static void Order27(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;
    s32* words = message->mWords;
    Vec4 min, max;

    READ_BOX(words);
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState >= 2 && gull->mState <= 5 && gull->mState < 29 && BoxHasPoint(&gull->mPosition, &min, &max)) {
            GIVE(gull);
        }
    }
}

/* No more than the last word says, 0: all. */
static void Order15(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;
    s32* words = message->mWords;
    Vec4 min, max;
    s32 count = 0;
    s32 most;

    READ_BOX(words);
    most = words[7];
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState <= 3 && BoxHasPoint(&gull->mPosition, &min, &max)) {
            if (gull->mState < 29) {
                gull->mOrder = order;
                count++;
                gull->mOrderFrom = index;
                flock->mOrdersGiven[gull->mOrderFrom]++;
                if (most > 0 && count >= most) {
                    return;
                }
            }
        }
    }
}

static void Order16(GullFlock* flock, Message* message, s32 order, s32 index) {
    s32 range;
    Gull* gull;
    s32* words = message->mWords;
    Vec4 at;

    READ_PLACE(words, 1);
    range = words[4];
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState == 0 && gull->mState < 27 && IsNearer(&gull->mPosition, &at, range)) {
            GIVE(gull);
        }
    }
}

static void Order17(GullFlock* flock, Message* message, s32 order, s32 index) {
    s32 range;
    Gull* gull;
    s32* words = message->mWords;
    Vec4 at;

    READ_PLACE(words, 1);
    range = words[4];
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState < 9 && IsNearer(&gull->mPosition, &at, range)) {
            GIVE(gull);
        }
    }
}

static void Order18(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;
    GroundCell* cell;
    NamedBox* box;
    Vec4 min, max;

    FIND_BOX(message->mWords[1]);
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState < 9 && BoxHasPoint(&gull->mPosition, &min, &max)) {
            GIVE(gull);
        }
    }
}

static void Order19(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;
    GroundCell* cell;
    NamedBox* box;
    Vec4 min, max;

    FIND_BOX(message->mWords[1]);
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState < 9 && BoxHasPoint(&gull->mPosition, &min, &max)) {
            GIVE(gull);
        }
    }
}

static void Order28(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;
    s32* words = message->mWords;
    Vec4 min, max;

    READ_BOX(words);
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState == 0 && gull->mState < 27 && BoxHasPoint(&gull->mPosition, &min, &max)) {
            GIVE(gull);
        }
    }
}

static void Order29(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;
    s32* words = message->mWords;
    Vec4 min, max;

    READ_BOX(words);
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState >= 2 && gull->mState <= 5 && gull->mState < 29 && BoxHasPoint(&gull->mPosition, &min, &max)) {
            GIVE(gull);
        }
    }
}

static void Order14(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;
    GroundCell* cell;
    NamedBox* box;
    Vec4 min, max;
    s32 count;
    s32 most;

    FIND_BOX(message->mWords[1]);
    count = 0;
    most = message->mWords[2];
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState <= 3 && BoxHasPoint(&gull->mPosition, &min, &max)) {
            if (gull->mState < 29) {
                gull->mOrder = order;
                count++;
                gull->mOrderFrom = index;
                flock->mOrdersGiven[gull->mOrderFrom]++;
                if (most > 0 && count >= most) {
                    return;
                }
            }
        }
    }
}

static void Order6(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;

    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState <= 3 && gull->mState < 29) {
            GIVE(gull);
        }
    }
}

static void Order7(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;

    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState <= 3 && gull->mState < 29) {
            GIVE(gull);
        }
    }
}

static void Order8(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;

    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState == 0 && gull->mState < 29) {
            GIVE(gull);
        }
    }
}

/* Only one of them. */
static void Order12(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;
    GroundCell* cell;
    NamedBox* box;
    Vec4 min, max;

    FIND_BOX(message->mWords[1]);
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState >= 2 && gull->mState <= 3 && BoxHasPoint(&gull->mPosition, &min, &max)) {
            if (gull->mState < 29) {
                GIVE(gull);
                return;
            }
        }
    }
}

/* Snake has been in his box for long enough: up to five of those that fly come and sit on it, each somewhere on its top. */
static void GullsSitOnBox(GullFlock* flock) {
    s32 count;
    Gull* gull;
    s32 x, z;

    if (!(flock->mFlags & kGullsBoxSeen) || (flock->mFlags & kGullsAtSnake)) {
        return;
    }
    count = flock->mGathered;
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState >= 2 && gull->mState <= 3 && gull->mState < 29) {
            x = 0.5 * (lbl_80580B4C->mObject->mModel->mLevel->mParts[1].mMax.x - lbl_80580B4C->mObject->mModel->mLevel->mParts[1].mMin.x);
            z = 0.5 * (lbl_80580B4C->mObject->mModel->mLevel->mParts[1].mMax.z - lbl_80580B4C->mObject->mModel->mLevel->mParts[1].mMin.z);
            gull->mGoal.x = x == 0 ? 0 : GullRandomBetween(flock, -x, x);
            gull->mGoal.y = lbl_80580B4C->mObject->mModel->mLevel->mParts[1].mMax.y;
            gull->mGoal.z = z == 0 ? 0 : GullRandomBetween(flock, -z, z);
            GullSetState(gull, 17);
            if (count++ > 4) {
                return;
            }
        }
    }
}

/* Those that sit that near fly up, the nearest first. */
static void GullsStartle(GullFlock* flock, s32 unused, Vec4* at, s32 range) {
    Gull* gull;
    Vec4 way;
    Vec4 min, max;
    f32 size = range;
    s32 distance;

    BOX_AROUND(at, size);
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState < 2 && gull->mState < 34 && BoxHasPoint(&gull->mPosition, &min, &max)) {
            PSVEC4Subtract(&gull->mPosition, at, &way);
            distance = fn_7F17413C(&way);
            if (distance < range) {
                GullSetNextState(gull, 11, GullRandom(gull->mFlock, distance / 50 + 1));
            }
        }
    }
}

/* The second word says how many of them; one more takes it. */
static void Order20(GullFlock* flock, Message* message, s32 order, s32 index) {
    s32 range;
    Gull* gull;
    s32* words = message->mWords;
    Vec4 at;

    READ_PLACE(words, 2);
    range = words[5];
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState >= 2 && gull->mState <= 3 && IsNearer(&gull->mPosition, &at, range)) {
            GIVE(gull);
            if (flock->mOrdersGiven[gull->mOrderFrom] > message->mWords[1]) {
                return;
            }
        }
    }
}

static void Order22(GullFlock* flock, Message* message, s32 order, s32 index) {
    s32 range;
    Gull* gull;
    s32* words = message->mWords;
    Vec4 at;

    READ_PLACE(words, 2);
    range = words[5];
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState >= 2 && gull->mState <= 3 && IsNearer(&gull->mPosition, &at, range)) {
            GIVE(gull);
            if (flock->mOrdersGiven[gull->mOrderFrom] > message->mWords[1]) {
                return;
            }
        }
    }
}

static void Order21(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;
    GroundCell* cell;
    NamedBox* box;
    Vec4 min, max;

    FIND_BOX(message->mWords[2]);
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState >= 2 && gull->mState <= 3 && BoxHasPoint(&gull->mPosition, &min, &max)) {
            GIVE(gull);
            if (flock->mOrdersGiven[gull->mOrderFrom] > message->mWords[1]) {
                return;
            }
        }
    }
}

static void Order23(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;
    GroundCell* cell;
    NamedBox* box;
    Vec4 min, max;

    FIND_BOX(message->mWords[2]);
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState >= 2 && gull->mState <= 3 && BoxHasPoint(&gull->mPosition, &min, &max)) {
            GIVE(gull);
            if (flock->mOrdersGiven[gull->mOrderFrom] > message->mWords[1]) {
                return;
            }
        }
    }
}

static void Order24(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;
    s32* words = message->mWords;
    Vec4 min, max;

    READ_BOX(words);
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState >= 2 && gull->mState <= 3 && BoxHasPoint(&gull->mPosition, &min, &max)) {
            GIVE(gull);
        }
    }
}

static void Order26(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;
    s32* words = message->mWords;
    Vec4 min, max;

    READ_BOX(words);
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && BoxHasPoint(&gull->mPosition, &min, &max)) {
            GIVE(gull);
        }
    }
}

/* Those that fly not far from somebody with a name: Snake or anyone he can aim at. */
static void Order31(GullFlock* flock, Message* message, s32 order, s32 index) {
    s32 count = 0;
    s32 most;
    Gull* gull;
    Control* control = NULL;
    u32 name;

    most = message->mWords[1];
    name = message->mWords[2];
    if (gSnakeControl != NULL && name == gSnakeControl->mName) {
        control = gSnakeControl;
    } else {
        AimTarget* target = AimTargetFindNamed(name);

        if (target != NULL) {
            control = target->mControl;
        }
    }
    if (control == NULL) {
        return;
    }
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState >= 2 && gull->mState <= 3 && IsNearer(&gull->mPosition, &control->mPosition, 8000)) {
            GIVE(gull);
            if (count++ >= most) {
                return;
            }
        }
    }
}

static void Order32(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;
    s32* words = message->mWords;
    Vec4 min, max;

    READ_BOX(words);
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState >= 2 && gull->mState <= 5 && gull->mState < 29 && BoxHasPoint(&gull->mPosition, &min, &max)) {
            GIVE(gull);
            return;
        }
    }
}

static void Order33(GullFlock* flock, Message* message, s32 order, s32 index) {
    Gull* gull;
    s32* words = message->mWords;
    Vec4 min, max;

    READ_BOX(words);
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (TAKES(gull) && gull->mState == 0 && gull->mState < 27 && BoxHasPoint(&gull->mPosition, &min, &max)) {
            GIVE(gull);
        }
    }
}

/* Those that go for somebody (a guess). The test of the states lets all of them through: the game's own mistake. */
static void Order34(GullFlock* flock, Message* message, s32 order, s32 index) {
    s32 name = (f32)message->mWords[1];
    Gull* gull;

    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (gull->mNextState == 23) {
            gull->mNextState = -1;
            gull->mNextWait = 0;
        } else if (TAKES(gull) && (gull->mState >= 23 || gull->mState <= 25) && (s32)gull->mVictimName == name && gull->mState < 27) {
            GIVE(gull);
        }
    }
}

/* Moves one gull, or all (0x911DDD), if it is in that state (-1: any). */
static void Order35(GullFlock* flock, Message* message, s32 order, s32 index) {
    s32 name = (f32)message->mWords[1];
    s32 state = (f32)message->mWords[5];
    Gull* gull;

    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        if ((gull->mName == name || name == 0x911DDD) && (gull->mState == state || state == -1)) {
            gull->mNext.x += message->mWords[2];
            gull->mNext.y += message->mWords[3];
            gull->mNext.z += message->mWords[4];
            gull->x1f8_ += 2;
            GIVE(gull);
        }
    }
}

typedef void (*OrderFunc)(GullFlock* flock, Message* message, s32 order, s32 index);

void GullFlockReadOrders(GullFlock* flock) {
    s32 index;
    Message* message;
    s32 count;
    Gull* gull;

    if (flock->mName == 0) {
        return;
    }
    count = MessagesFor(flock->mName, &flock->mMessages);
    message = flock->mMessages;
    for (gull = flock->mFirst; gull != NULL; gull = gull->mNextGull) {
        gull->mOrder = 0;
        gull->mOrderFrom = -1;
    }
    for (index = 0; count-- > 0; index++, message++) {
        OrderFunc give = NULL;
        s32 order = message->mWords[0];

        switch (order) {
        case 1:
            give = Order1And2;
            break;
        case 2:
            give = Order1And2;
            break;
        case 3:
            give = Order3;
            break;
        case 4:
            give = Order4;
            break;
        case 6:
            give = Order6;
            break;
        case 7:
            give = Order7;
            break;
        case 8:
            give = Order8;
            break;
        case 9:
            give = Order9;
            break;
        case 5:
            give = Order5;
            break;
        case 10:
            give = Order10;
            break;
        case 11:
            give = Order11;
            break;
        case 12:
            give = Order12;
            break;
        case 14:
            give = Order14;
            break;
        case 15:
            give = Order15;
            break;
        case 16:
            give = Order16;
            break;
        case 17:
            give = Order17;
            break;
        case 18:
            give = Order18;
            break;
        case 19:
            give = Order19;
            break;
        case 20:
            give = Order20;
            break;
        case 21:
            give = Order21;
            break;
        case 22:
            give = Order22;
            break;
        case 23:
            give = Order23;
            break;
        case 24:
            give = Order24;
            break;
        case 25:
            flock->mFallSpeed = message->mWords[1];
            break;
        case 26:
            give = Order26;
            break;
        case 27:
            give = Order27;
            break;
        case 28:
            give = Order28;
            break;
        case 29:
            give = Order29;
            break;
        case 30:
            flock->mReach = message->mWords[1];
            break;
        case 31:
            give = Order31;
            break;
        case 32:
            give = Order32;
            break;
        case 33:
            give = Order33;
            break;
        case 34:
            give = Order34;
            break;
        case 35:
            give = Order35;
            break;
        }
        if (give != NULL) {
            give(flock, message, order, index);
        }
    }
    flock->mMessageCount = index;
}
