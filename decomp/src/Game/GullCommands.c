#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Game/AimTarget.h"
#include "Game/Control.h"
#include "Game/Gull.h"
#include "Game/Map.h"
#include "Game/MapBoxes.h"
#include "Game/PointTools.h"
#include "Game/SoundPlace.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* What the sea gulls are told: each order is a message's words, the first says which (GullTakeOrder). An order sets a goal, a box to stay
 * in or a victim, and then a state, at once or after a random wait. Numbers of lengths are in mm; a gull's goal lies 128 above them. */

static s32 sSounds[] = {
    0x322, 0x323, 0x324, 0x325, 0x326, 0x327, 0x328, 0x329,
    0x32A, 0x32B, 0x32C, 0x32D, 0x32E, 0x32F, 0x330, 0x331,
    0x332, 0x333, 0x334, 0x335, 0x336, 0x337, 0x338, 0x339,
    0x33A, 0x33B
};

void GullSetTakeHits(Gull* gull, GullTest fn) {
    gull->mTakeHits = fn;
}

s32 GullSound(Gull* gull, s32 sound, Vec4* at, s32 kind) {
    SoundPlayAt(sSounds[sound], at, kind);
    return 1;
}

s32 GullCry(Gull* gull, s32 sound, s32 kind) {
    return GullSound(gull, sound, &gull->mBody.mObject->mParts[3].mMatrix.mRow[3], kind);
}

void GullFlockForgetCallers(GullFlock* flock) {
    s32 i;

    for (i = 0; i < 4; i++) {
        flock->mAttackers[i] = NULL;
    }
    for (i = 0; i < 4; i++) {
        flock->mCallers[i] = NULL;
    }
}

s32 GullFlockAddAttacker(GullFlock* flock, Gull* gull) {
    s32 i;

    if (flock == NULL) {
        return 0;
    }
    for (i = 0; i < 4; i++) {
        if (flock->mAttackers[i] == NULL) {
            flock->mAttackers[i] = gull;
            return 1;
        }
    }
    return 0;
}

s32 GullFlockAddCaller(GullFlock* flock, Gull* gull) {
    s32 i;

    if (flock == NULL) {
        return 0;
    }
    for (i = 0; i < 4; i++) {
        if (flock->mCallers[i] == NULL) {
            flock->mCallers[i] = gull;
            return 1;
        }
    }
    return 0;
}

void GullStartWaits(Gull* gull) {
    s32 i;
    GullFlock* flock = gull->mFlock;

    gull->x4e2_ = GullRandomBetween(flock, 0, 40);
    gull->mSoundWait = GullRandomBetween(flock, 20, 40);
    gull->mCryWait = GullRandomBetween(flock, 60, 90);
    for (i = 0; i < 4; i++) {
        flock->mCries[i] = rand() % 4;
    }
}

s32 GullRandomBetween(GullFlock* flock, s32 low, s32 high) {
    if (flock->mHasSeed) {
        return low + (u32)RandomNext(&flock->mSeed) % (high - low + 1);
    }
    return low + rand() % (high - low + 1);
}

void GullCountWaits(Gull* gull) {
    if (gull->x4e2_ > 0) {
        gull->x4e2_--;
    }
    if (gull->mSoundWait > 0) {
        gull->mSoundWait--;
    }
    if (gull->mCryWait > 0) {
        gull->mCryWait--;
    }
}

/* The frames at which its motions are heard. */
void GullFindSounds(Gull* gull) {
    switch (gull->mMotion) {
        case 8:
            if (gull->mPlayer.mFrame == 48.0f) {
                gull->mSounds |= 0x40;
            }
            break;
        case 10:
        case 26:
            if (gull->mPlayer.mFrame == 4.0f || gull->mPlayer.mFrame == 24.0f || gull->mPlayer.mFrame == 45.0f) {
                gull->mSounds |= 0x40;
            }
            if (gull->mPlayer.mFrame == 62.0f) {
                gull->mSounds |= 0x40;
            }
            break;
        case 3:
            if (gull->mPlayer.mFrame == 5.0f) {
                gull->mSounds |= 0x10;
            }
            break;
        case 5:
            if (gull->mPlayer.mFrame == 11.0f) {
                gull->mSounds |= 0x10;
            }
            break;
        case 13:
            if (gull->mPlayer.mFrame == 2.0f || gull->mPlayer.mFrame == 16.0f) {
                gull->mSounds |= 0x400;
            }
            break;
        case 12:
            if (gull->mPlayer.mFrame == 13.0f) {
                gull->mSounds |= 0x400;
            }
            break;
        case 14:
            if (gull->mPlayer.mFrame == 11.0f) {
                gull->mSounds |= 0x40;
            }
            break;
        case 23:
            if (gull->mPlayer.mFrame == 66.0f) {
                gull->mSounds |= 0x10;
            }
            break;
        case 18:
            if (gull->mPlayer.mFrame == 1.0f) {
                gull->mSounds |= 0x20;
            }
            break;
        case 20:
            if (gull->mPlayer.mFrame == 6.0f) {
                gull->mSounds |= 0x200;
            }
            break;
    }
}

void GullFlockHurtSnake(GullFlock* flock) {
    Message message;
    s32 words[4];

    if (gSnakeControl != NULL) {
        words[0] = 0x1F;
        words[1] = GullRandomBetween(flock, 2, 4);
        words[2] = gSnakeControl->mName;
        words[3] = 180;
        message.mTo = flock->mName;
        message.mWords = words;
        message.mWordCount = 4;
        MessageSend(&message);
    }
}

/* The end of most orders. wait: up to so many frames */
#define GO_ON(gull, flock, state, wait)                                        \
    if ((wait) == 0) {                                                         \
        GullSetState(gull, state);                                             \
    } else {                                                                   \
        GullSetNextState(gull, state, GullRandom(flock, wait));                \
    }

/* A named box of the map becomes the one it stays in, */
#define STAY_IN_BOX(gull, cell, box)                                           \
    (gull)->mMin.x = (cell)->mX + (box)->mMinX;                                \
    (gull)->mMin.y = (cell)->mY + (box)->mMinY;                                \
    (gull)->mMin.z = (cell)->mZ + (box)->mMinZ;                                \
    (gull)->mMax.x = (cell)->mX + (box)->mMaxX;                                \
    (gull)->mMax.y = (cell)->mY + (box)->mMaxY;                                \
    (gull)->mMax.z = (cell)->mZ + (box)->mMaxZ;

/* or one that six words give. */
#define STAY_IN(gull, words)                                                   \
    (gull)->mMin.x = (words)[0];                                               \
    (gull)->mMin.y = (words)[1];                                               \
    (gull)->mMin.z = (words)[2];                                               \
    (gull)->mMax.x = (words)[3];                                               \
    (gull)->mMax.y = (words)[4];                                               \
    (gull)->mMax.z = (words)[5];

#define GO_SOMEWHERE_IN_BOX(gull, flock)                                                          \
    (gull)->mGoal.x = GullRandomBetween(flock, (gull)->mMin.x, (gull)->mMax.x);                   \
    (gull)->mGoal.y = GullRandomBetween(flock, (gull)->mMin.y, (gull)->mMax.y);                   \
    (gull)->mGoal.z = GullRandomBetween(flock, (gull)->mMin.z, (gull)->mMax.z);

#define COME_FROM(gull, words)                                                 \
    (gull)->mBeforeGoal.x = (words)[0];                                        \
    (gull)->mBeforeGoal.y = 128.0f + (words)[1];                               \
    (gull)->mBeforeGoal.z = (words)[2];                                        \
    (gull)->mBeforeGoal.w = 1.0f;

/* The ends of a line, like a rail that they sit down on. */
#define LINE(from, to, words)                                                  \
    from.x = (words)[0];                                                       \
    from.y = 128.0f + (words)[1];                                              \
    from.z = (words)[2];                                                       \
    to.x = (words)[3];                                                         \
    to.y = 128.0f + (words)[4];                                                \
    to.z = (words)[5];

/* To a place on a line; words 7: how far along it, in thousandths, or less than 0: each gull has a place of its own. */
static void fn_7F363B1C(Gull* gull, s32* words) {
    static const Vec4 up = { 0.0f, 1.0f, 0.0f, 1.0f };
    Vec4 from, to, at, way, step;
    Angles turn;
    s32 distance;
    s32 wait;
    GullFlock* flock = gull->mFlock;
    s32 part;
    s16 count;
    f32 length, off;

    LINE(from, to, words + 1)
    part = words[7];
    wait = words[8];
    WayTo(&way, &distance, NULL, &from, &to);
    if (distance == 0) {
        gull->mGoal = from;
        GullSetState(gull, 7);
        return;
    }
    length = distance;
    if (part >= 0) {
        length = part / 1000.0f * length;
    } else {
        off = 0.02f * RandomBothWays();
        count = flock->mCount;
        if (count > 0) {
            length = off + (f32)gull->mNumber / count;
        } else {
            length = 0.5f;
        }
    }
    PSVEC4Scale(&way, &step, length);
    PSVEC4Add(&from, &step, &at);
    if (!GullsGoTo(&at, 120.0f, 120.0f, 120.0f)) {
        gull->mGoal = at;
        gull->mGoal.w = 1.0f;
        fn_7F1156FC(&gull->mGoalStep, &way, &up);
        fn_7F22F628(&turn, &gull->mGoalStep);
        gull->mStartYaw = turn.y + GullRandomBetween(flock, -0x100, 0x100);
        GO_ON(gull, flock, 7, wait)
    }
}

void GullSetNextState(Gull* gull, s32 state, s32 time) {
    gull->mNextState = state;
    gull->mNextWait = time;
}

s32 GullRandom(GullFlock* flock, s32 count) {
    if (flock->mHasSeed) {
        return (u32)RandomNext(&flock->mSeed) % count;
    }
    return rand() % count;
}

void GullSetState(Gull* gull, s32 state) {
    gull->mState = state;
    gull->mTime = 0;
}

/* To a point, up to so far beside it. */
static void fn_7F363EF4(Gull* gull, s32* words) {
    Vec4 at;
    s32 rangeX, rangeY;
    f32 x, y;
    s32 wait, rangeZ;
    f32 z;
    GullFlock* flock;

    x = words[1];
    y = 128.0f + words[2];
    z = words[3];
    flock = gull->mFlock;
    rangeX = words[4];
    rangeY = words[5];
    rangeZ = words[6];
    wait = words[7];
    at.x = x + (rangeX == 0 ? 0.0f : GullRandomBetween(flock, -rangeX, rangeX));
    at.y = y + (rangeY == 0 ? 0.0f : GullRandomBetween(flock, -rangeY, rangeY));
    at.z = z + (rangeZ == 0 ? 0.0f : GullRandomBetween(flock, -rangeZ, rangeZ));
    at.w = 1.0f;
    if (!GullsGoTo(&at, 120.0f, 120.0f, 120.0f)) {
        gull->mGoal = at;
        gull->mGoal.w = 1.0f;
        gull->mStartYaw = GullRandomBetween(flock, 0, 0x1000);
        GO_ON(gull, flock, 7, wait)
    }
}

static void fn_7F364144(Gull* gull, s32* words) {
    GullFlock* flock = gull->mFlock;
    s32 wait = words[1];

    GO_ON(gull, flock, 2, wait)
}

/* The second half of the test never holds: "!" comes before "&". */
AimTarget* AimTargetFindNamed(u32 name) {
    AimTarget* target;

    for (target = AimTargetFirst(); target != NULL; target = target->mNext) {
        if ((!(target->mFlags & 2) || (target->mFlags & 8)) && ((!target->mFlags) & 0x20)) {
            continue;
        }
        if (target->mControl != NULL && target->mTarget != NULL && target->mControl->mName == name) {
            return target;
        }
    }
    return NULL;
}

s32 GullFindVictim(Gull* gull, u32 name) {
    AimTarget* target;

    if (gSnakeControl != NULL && name == gSnakeControl->mName) {
        gull->mVictim = gSnakeControl;
        gull->mVictimTarget = lbl_80580B44;
        gull->mVictimName = name;
        return 1;
    }
    target = AimTargetFindNamed(name);
    if (target != NULL) {
        gull->mVictim = target->mControl;
        gull->mVictimTarget = target->mTarget;
        gull->mVictimName = name;
        return 1;
    }
    gull->mVictim = NULL;
    gull->mVictimTarget = NULL;
    return 0;
}

/* It goes for somebody. */
static void fn_7F3642CC(Gull* gull, s32* words) {
    s32 wait;
    u32 name;
    GullFlock* flock = gull->mFlock;

    name = words[2];
    wait = words[1];
    if (GullFindVictim(gull, name)) {
        gull->mVictimName = name;
        GO_ON(gull, flock, 9, wait)
    }
}

static void fn_7F364348(Gull* gull, s32* words) {
    s32 wait;
    u32 name;
    GullFlock* flock = gull->mFlock;

    name = words[2];
    wait = words[3];
    if (GullFindVictim(gull, name)) {
        gull->mVictimName = name;
        GO_ON(gull, flock, 9, wait)
    }
}

static void fn_7F3643C4(Gull* gull, s32* words) {
    s32 wait;
    GullFlock* flock = gull->mFlock;
    u32 name;
    AimTarget* target;

    wait = words[1];
    name = words[2];
    if (gSnakeControl != NULL && name == gSnakeControl->mName) {
        gull->mVictim = gSnakeControl;
        gull->mVictimTarget = lbl_80580B44;
    } else {
        target = AimTargetFindNamed(name);
        if (target != NULL) {
            gull->mVictim = target->mControl;
            gull->mVictimTarget = target->mTarget;
        }
    }
    if (gull->mVictim != NULL && gull->mVictimTarget != NULL) {
        GO_ON(gull, flock, 14, wait)
    }
}

static void fn_7F364490(Gull* gull, s32* words) {
    GullFlock* flock = gull->mFlock;
    s32 wait = words[1];

    GO_ON(gull, flock, 0x23, wait)
}

/* It flies about in a named box, */
static void fn_7F3644EC(Gull* gull, s32* words) {
    GroundCell* cell;
    NamedBox* box;
    s32 wait = words[6];
    GullFlock* flock = gull->mFlock;

    MapBoxFind(MapsGrounds(gull->mMap), words[5], &cell, &box);
    STAY_IN_BOX(gull, cell, box)
    GullMakePoints(gull, &gull->mMin, &gull->mMax);
    GO_ON(gull, flock, 2, wait)
}

static void fn_7F364694(Gull* gull, s32* words) {
    GroundCell* cell;
    NamedBox* box;
    s32 wait = words[3];
    GullFlock* flock = gull->mFlock;

    MapBoxFind(MapsGrounds(gull->mMap), words[2], &cell, &box);
    STAY_IN_BOX(gull, cell, box)
    GullMakePoints(gull, &gull->mMin, &gull->mMax);
    GO_ON(gull, flock, 2, wait)
}

/* or in one that is given. */
static void fn_7F36483C(Gull* gull, s32* words) {
    s32 wait;
    GullFlock* flock = gull->mFlock;

    STAY_IN(gull, words + 7)
    wait = words[13];
    GullMakePoints(gull, &gull->mMin, &gull->mMax);
    GO_ON(gull, flock, 2, wait)
}

/* Along a line for some time; words 8: where on it, in thousandths, 9: up to so many more or less. */
static void fn_7F364964(Gull* gull, s32* words) {
    static const Vec4 up = { 0.0f, 1.0f, 0.0f, 1.0f };
    Vec4 from, to, way, step;
    Angles turn;
    s32 distance;
    s32 wait;
    GullFlock* flock = gull->mFlock;
    s32 range;
    s32 part;
    s32 place;
    f32 length;

    LINE(from, to, words + 2)
    part = words[8];
    range = words[9];
    gull->mStateEnd = GullRandomBetween(flock, words[10], words[11]);
    wait = words[12];
    WayTo(&way, &distance, NULL, &from, &to);
    if (distance == 0) {
        gull->mGoal = from;
        GullSetState(gull, 7);
        return;
    }
    length = distance;
    place = range != 0 ? part + GullRandomBetween(flock, -range, range) : part;
    if (place < 0) {
        place = 0;
    } else if (place > 1000) {
        place = 1000;
    }
    if (part >= 0) {
        length = place / 1000.0f * length;
    } else {
        length = GullRandom(flock, distance);
    }
    PSVEC4Scale(&way, &step, length);
    PSVEC4Add(&from, &step, &gull->mGoal);
    gull->mGoal.w = 1.0f;
    fn_7F1156FC(&gull->mGoalStep, &way, &up);
    fn_7F22F628(&turn, &gull->mGoalStep);
    gull->mStartYaw = turn.y + GullRandomBetween(flock, -0x100, 0x100);
    GO_ON(gull, flock, 0x14, wait)
}

/* Past a point to somewhere in a box. */
static void fn_7F364C48(Gull* gull, s32* words) {
    GroundCell* cell;
    NamedBox* box;
    s32 wait;
    GullFlock* flock = gull->mFlock;

    COME_FROM(gull, words + 1)
    wait = words[5];
    MapBoxFind(MapsGrounds(gull->mMap), words[4], &cell, &box);
    if (cell == NULL || box == NULL) {
        return;
    }
    STAY_IN_BOX(gull, cell, box)
    GO_SOMEWHERE_IN_BOX(gull, flock)
    GO_ON(gull, flock, 4, wait)
}

static void fn_7F364F54(Gull* gull, s32* words) {
    GullFlock* flock = gull->mFlock;

    COME_FROM(gull, words + 1)
    STAY_IN(gull, words + 4)
    GO_SOMEWHERE_IN_BOX(gull, flock)
    GO_ON(gull, flock, 4, words[10])
}

static void fn_7F3651C8(Gull* gull, s32* words) {
    GroundCell* cell;
    NamedBox* box;
    GullFlock* flock = gull->mFlock;

    COME_FROM(gull, words + 3)
    MapBoxFind(MapsGrounds(gull->mMap), words[6], &cell, &box);
    if (cell == NULL || box == NULL) {
        return;
    }
    STAY_IN_BOX(gull, cell, box)
    GO_SOMEWHERE_IN_BOX(gull, flock)
    GO_ON(gull, flock, 4, words[7])
}

static void fn_7F3654D0(Gull* gull, s32* words) {
    GroundCell* cell;
    NamedBox* box;
    GullFlock* flock = gull->mFlock;

    COME_FROM(gull, words + 8)
    MapBoxFind(MapsGrounds(gull->mMap), words[11], &cell, &box);
    if (cell == NULL || box == NULL) {
        return;
    }
    STAY_IN_BOX(gull, cell, box)
    GO_SOMEWHERE_IN_BOX(gull, flock)
    GO_ON(gull, flock, 4, words[12])
}

static void fn_7F3657D8(Gull* gull, s32* words) {
    GullFlock* flock = gull->mFlock;
    s32 wait = words[1];

    GO_ON(gull, flock, 11, wait)
}

/* Faster or slower, in another box. */
static void fn_7F365834(Gull* gull, s32* words) {
    GroundCell* cell;
    NamedBox* box;
    s32 wait;
    GullFlock* flock;
    s32 name = words[5];

    gull->mSpeed = words[6] / gull->mFlock->mSpeed;
    wait = words[7];
    flock = gull->mFlock;
    MapBoxFind(MapsGrounds(gull->mMap), name, &cell, &box);
    STAY_IN_BOX(gull, cell, box)
    GullMakePoints(gull, &gull->mMin, &gull->mMax);
    GO_ON(gull, flock, 11, wait)
}

static void fn_7F365A10(Gull* gull, s32* words) {
    GroundCell* cell;
    NamedBox* box;
    s32 wait;
    GullFlock* flock;
    s32 name = words[5];

    gull->mSpeed = words[6] / gull->mFlock->mSpeed;
    wait = words[7];
    flock = gull->mFlock;
    MapBoxFind(MapsGrounds(gull->mMap), name, &cell, &box);
    STAY_IN_BOX(gull, cell, box)
    GullMakePoints(gull, &gull->mMin, &gull->mMax);
    if (gull->mState == 5 || gull->mState == 8) {
        GO_ON(gull, flock, 13, wait)
    } else {
        GO_ON(gull, flock, 11, wait)
    }
}

static void fn_7F365C38(Gull* gull, s32* words) {
    s32 wait;
    GullFlock* flock = gull->mFlock;

    STAY_IN(gull, words + 7)
    gull->mSpeed = words[13] / flock->mSpeed;
    wait = words[14];
    GullMakePoints(gull, &gull->mMin, &gull->mMax);
    GO_ON(gull, flock, 11, wait)
}

static void fn_7F365D84(Gull* gull, s32* words) {
    GullFlock* flock = gull->mFlock;
    s32 wait;

    STAY_IN(gull, words + 7)
    gull->mSpeed = words[13] / flock->mSpeed;
    wait = words[14];
    GullMakePoints(gull, &gull->mMin, &gull->mMax);
    if (gull->mState == 5 || gull->mState == 8) {
        GO_ON(gull, flock, 13, wait)
    } else {
        GO_ON(gull, flock, 11, wait)
    }
}

static void fn_7F365F1C(Gull* gull, s32* words) {
    GroundCell* cell;
    NamedBox* box;
    s32 wait;
    GullFlock* flock;
    s32 name = words[2];

    gull->mSpeed = words[3] / gull->mFlock->mSpeed;
    wait = words[4];
    flock = gull->mFlock;
    MapBoxFind(MapsGrounds(gull->mMap), name, &cell, &box);
    STAY_IN_BOX(gull, cell, box)
    GullMakePoints(gull, &gull->mMin, &gull->mMax);
    GO_ON(gull, flock, 11, wait)
}

static void fn_7F3660F8(Gull* gull, s32* words) {
    GroundCell* cell;
    NamedBox* box;
    s32 wait;
    GullFlock* flock;
    s32 name = words[2];

    gull->mSpeed = words[3] / gull->mFlock->mSpeed;
    wait = words[4];
    flock = gull->mFlock;
    MapBoxFind(MapsGrounds(gull->mMap), name, &cell, &box);
    STAY_IN_BOX(gull, cell, box)
    GullMakePoints(gull, &gull->mMin, &gull->mMax);
    if (gull->mState == 5 || gull->mState == 8) {
        GO_ON(gull, flock, 13, wait)
    } else {
        GO_ON(gull, flock, 11, wait)
    }
}

/* To a line for some time: the first to its far end, the others anywhere along it. */
static void fn_7F366320(Gull* gull, s32* words) {
    static const Vec4 up = { 0.0f, 1.0f, 0.0f, 1.0f };
    Vec4 from, to, at, way, step;
    Angles turn;
    s32 distance;
    s32 wait, low, high;
    GullFlock* flock = gull->mFlock;
    s16 count;
    f32 part, off;

    LINE(from, to, words + 6)
    low = words[12];
    high = words[13];
    wait = words[14];
    if (flock->mOrdersGiven[gull->mOrderFrom] != 0) {
        off = 0.05f * RandomBothWays();
        count = flock->mCount;
        if (count > 0) {
            part = off + (f32)gull->mNumber / count;
        } else {
            part = 0.5f;
        }
    } else {
        part = 1.0f;
    }
    WayTo(&way, &distance, NULL, &from, &to);
    PSVEC4Scale(&way, &step, part * distance);
    PSVEC4Add(&from, &step, &at);
    if (!GullsGoTo(&at, 120.0f, 120.0f, 120.0f)) {
        gull->mGoal = at;
        gull->mGoal.w = 1.0f;
        fn_7F1156FC(&gull->mGoalStep, &way, &up);
        fn_7F22F628(&turn, &gull->mGoalStep);
        gull->mStartYaw = turn.y + GullRandomBetween(flock, -0x100, 0x100);
        gull->mStateEnd = GullRandomBetween(flock, low, high);
        GO_ON(gull, flock, 7, wait)
    }
}

static void fn_7F3665E4(Gull* gull, s32* words) {
    static const Vec4 up = { 0.0f, 1.0f, 0.0f, 1.0f };
    Vec4 from, to, at, way, step;
    Angles turn;
    s32 distance;
    s32 wait, low, high;
    GullFlock* flock = gull->mFlock;
    s16 count;
    f32 part, off;

    LINE(from, to, words + 3)
    low = words[9];
    high = words[10];
    wait = words[11];
    if (flock->mOrdersGiven[gull->mOrderFrom] != 0) {
        off = 0.05f * RandomBothWays();
        count = flock->mCount;
        if (count > 0) {
            part = off + (f32)gull->mNumber / count;
        } else {
            part = 0.5f;
        }
    } else {
        part = 1.0f;
    }
    if (part > 1.0f) {
        part = 1.0f;
    } else if (part < 0.0f) {
        part = 0.0f;
    }
    WayTo(&way, &distance, NULL, &from, &to);
    PSVEC4Scale(&way, &step, part * distance);
    PSVEC4Add(&from, &step, &at);
    if (!GullsGoTo(&at, 180.0f, 120.0f, 180.0f)) {
        gull->mGoal = at;
        gull->mGoal.w = 1.0f;
        fn_7F1156FC(&gull->mGoalStep, &way, &up);
        fn_7F22F628(&turn, &gull->mGoalStep);
        gull->mStartYaw = turn.y + GullRandomBetween(flock, -0x100, 0x100);
        gull->mStateEnd = GullRandomBetween(flock, low, high);
        GO_ON(gull, flock, 7, wait)
    }
}

static void fn_7F3668DC(Gull* gull, s32* words) {
    GullFlock* flock = gull->mFlock;
    s32 wait = words[7];

    GO_ON(gull, flock, 0x23, wait)
}

static void fn_7F366938(Gull* gull, s32* words) {
    gull->mPosition.y += GullRandomBetween(gull->mFlock, words[7], words[8]);
    gull->mNext.y = gull->mPosition.y;
}

/* 0 to 1 */
static f32 fn_7F366CA0(GullFlock* flock);

/* They spread over a named box in two rows, for some time; words 4: the yaw, 5: up to so much more or less. */
static void fn_7F3669A8(Gull* gull, s32* words) {
    GroundCell* cell;
    NamedBox* box;
    s32 yaw, range, wait;
    GullFlock* flock = gull->mFlock;
    s32 name = words[3];
    f32 minX, minY, minZ, maxX, maxZ;
    f32 partX, partZ;
    f32 off;

    yaw = words[4];
    range = words[5];
    gull->mStateEnd = GullRandomBetween(flock, words[6], words[7]);
    wait = words[8];
    MapBoxFind(MapsGrounds(gull->mMap), name, &cell, &box);
    minX = cell->mX + box->mMinX;
    minY = cell->mY + box->mMinY;
    minZ = cell->mZ + box->mMinZ;
    maxX = cell->mX + box->mMaxX;
    maxZ = cell->mZ + box->mMaxZ;
    if (flock->mOrdersTaken[gull->mOrderFrom] % 2 == 0) {
        partX = 0.4f * fn_7F366CA0(flock) + 0.05f;
    } else {
        partX = 0.4f * fn_7F366CA0(flock) + 0.55f;
    }
    if (flock->mOrdersGiven[gull->mOrderFrom] != 0) {
        off = 0.8f / flock->mOrdersGiven[gull->mOrderFrom] * RandomBothWays();
        partZ = off + (f32)flock->mOrdersTaken[gull->mOrderFrom] / flock->mOrdersGiven[gull->mOrderFrom];
    } else {
        partZ = 1.0f;
    }
    gull->mGoal.x = minX * partX + maxX * (1.0f - partX);
    gull->mGoal.y = 128.0f + minY;
    gull->mGoal.z = minZ * partZ + maxZ * (1.0f - partZ);
    gull->mGoal.w = 1.0f;
    gull->mStartYaw = yaw;
    if (range != 0) {
        gull->mStartYaw += GullRandomBetween(flock, -range, range);
    }
    GO_ON(gull, flock, 7, wait)
}

static f32 fn_7F366CA0(GullFlock* flock) {
    if (flock->mHasSeed) {
        return RandomNextBothWays(&flock->mSeed);
    }
    return Random01();
}

/* To a place on somebody. */
static void fn_7F366D78(Gull* gull, s32* words) {
    GullFlock* flock = gull->mFlock;
    s32 wait;
    Control* control;
    Vec4 at;

    gull->mVictimName = words[7];
    gull->mPart = words[8];
    gull->mStartYaw = words[9];
    gull->mOnPart.x = words[10];
    gull->mOnPart.y = words[11];
    gull->mOnPart.z = words[12];
    gull->mOnPart.w = 1.0f;
    wait = words[13];
    control = ControlFind(gull->mVictimName);
    if (control != NULL) {
        MatrixApply(&control->mBody->mObject->mParts[gull->mPart].mMatrix, &gull->mOnPart, &at);
        gull->mGoal.x = at.x;
        gull->mGoal.y = 128.0f + at.y;
        gull->mGoal.z = at.z;
        gull->mGoal.w = 1.0f;
        GO_ON(gull, flock, 0x17, wait)
    }
}

static void fn_7F366ECC(Gull* gull, s32* words) {
    GullFlock* flock = gull->mFlock;
    s32 wait = words[7];

    GO_ON(gull, flock, 11, wait)
}

static void fn_7F366F28(Gull* gull, s32* words) {
    GullFlock* flock = gull->mFlock;
    s32 wait = words[2];

    GO_ON(gull, flock, 11, wait)
}

static void GullTakeOrder(Gull* gull, s32 order, s32* words);

void GullReadMessages(Gull* gull) {
    GullFlock* flock = gull->mFlock;
    Message* message;
    s32 count;

    if (gull->mName != 0) {
        count = MessagesFor(gull->mName, &gull->mMessages);
        message = gull->mMessages;
        while (count-- > 0) {
            GullTakeOrder(gull, message->mWords[0], message->mWords);
            message++;
        }
        if (gull->mOrderFrom >= 0 && gull->mOrderFrom < kGullOrders) {
            message = &flock->mMessages[gull->mOrderFrom];
            if (!(gull->mHits & kGullDead) && !(gull->mHits & kGullAsleep) && !(gull->mHits & kGullDizzy)) {
                GullTakeOrder(gull, gull->mOrder, message->mWords);
                flock->mOrdersTaken[gull->mOrderFrom]++;
            }
        }
    }
}

static void GullTakeOrder(Gull* gull, s32 order, s32* words) {
    switch (order) {
        case 1: fn_7F363B1C(gull, words); break;
        case 2: fn_7F363EF4(gull, words); break;
        case 3: fn_7F364144(gull, words); break;
        case 4: fn_7F3642CC(gull, words); break;
        case 5: fn_7F3643C4(gull, words); break;
        case 12: fn_7F364964(gull, words); break;
        case 6: fn_7F364C48(gull, words); break;
        case 7: fn_7F364F54(gull, words); break;
        case 11: fn_7F3644EC(gull, words); break;
        case 10: fn_7F364694(gull, words); break;
        case 8: fn_7F3657D8(gull, words); break;
        case 9: fn_7F364490(gull, words); break;
        case 14: fn_7F3651C8(gull, words); break;
        case 15: fn_7F3654D0(gull, words); break;
        case 16: fn_7F365834(gull, words); break;
        case 17: fn_7F365A10(gull, words); break;
        case 18: fn_7F365F1C(gull, words); break;
        case 19: fn_7F3660F8(gull, words); break;
        case 20: fn_7F366320(gull, words); break;
        case 21: fn_7F3665E4(gull, words); break;
        case 23: fn_7F3669A8(gull, words); break;
        case 24: fn_7F3668DC(gull, words); break;
        case 26: fn_7F366938(gull, words); break;
        case 27: fn_7F36483C(gull, words); break;
        case 28: fn_7F365C38(gull, words); break;
        case 29: fn_7F365D84(gull, words); break;
        case 31: fn_7F364348(gull, words); break;
        case 32: fn_7F366D78(gull, words); break;
        case 33: fn_7F366ECC(gull, words); break;
        case 34: fn_7F366F28(gull, words); break;
        case 0:
            break;
    }
}
