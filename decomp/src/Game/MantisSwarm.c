#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/MantisThing.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* Two groups of five things that move as one. By turns a group bobs up and down facing Snake, shoots at him until it meets a wall, floats
 * there and goes back to where it stood. When a group is hit all of it falls down. See Game/MantisThing.h. */

enum { kSwarms = 2, kSwarmThings = 5 };

enum { kSwarmAims, kSwarmShoots, kSwarmPasses, kSwarmReturns };         /* MantisSwarm.mStates */

enum {
    kSwarm1Name = 0x2B8B18,         /* the first thing's, the others follow */
    kSwarm2Name = 0x2B8F18
};

typedef struct MantisSwarm {
    struct Actor* mNext;            /* 0x00  an Actor's first fields */
    u8 mActor[0x1C];
    ThingInfo* mThings[kSwarms][kSwarmThings];      /* 0x20 */
    s32 mStates[kSwarms];           /* 0x48 */
    s32 mTimes[kSwarms];            /* 0x50 */
    s32 mFlights[kSwarms];          /* 0x58  frames until the wall; on the way back 1: it is there */
    s32 mBobs[kSwarms];             /* 0x60  frames */
    s32 mTurn;                      /* 0x68  even: it is the first group's */
    s32 mTime;                      /* 0x6C */
    s32 mIsHit;                     /* 0x70  made because something hit them: nothing but the fall */
} MantisSwarm;
CHECK_SIZEOF(MantisSwarm, 0x74);


static s32 sWhich;                  /* 1, 2: only that group is there or falls; 0: both */
s32 gMantisSwarm;
s32 gMantisFell1;
s32 gMantisFell2;

/* How far it is to the wall, up to 6 m. */
static s32 SwarmWayFree(ThingInfo* info, Vec4 way) {
    Vec4 line[2];
    Vec4 step;
    s32 distance;

    line[0] = info->mControl->mPosition;
    VecSetLength(&way, &step, VecLength(&way), 6000.0f);
    PSVEC4Add(&step, &line[0], &line[1]);
    distance = 6000;
    if (fn_7F10B744(info->mControl->mMap, &line[0], &line[1], 0xF, 0x80, 0)) {
        fn_7F10B7C4(&line[1]);
        VecSubtract(&line[1], &info->mControl->mPosition, &step);
        distance = VecLength(&step);
    }
    return distance;
}

/* One was hit: all of its group were. */
static void SwarmShareHit(MantisSwarm* self, s32 group) {
    s32 wasHit = 0;
    s32 i;

    for (i = 0; i < kSwarmThings; i++) {
        if (self->mThings[group][i]->mWasHit == 1) {
            wasHit = 1;
            break;
        }
    }
    if (wasHit == 1) {
        for (i = 0; i < kSwarmThings; i++) {
            self->mThings[group][i]->mWasHit = 1;
            self->mThings[group][i]->mWasSmashed = 1;
        }
    }
}

/* 1: it lies on the ground. */
static s32 SwarmFall(ThingInfo* info, s32 time) {
    Vec4 way;
    Vec4 to;
    Vec4 color = {0.0f, 0.0f, 0.0f, 0.0f};

    if (time == 0) {
        f32 x, y, z;

        info->mControl->mStep = lbl_7F493220;
        x = 400.0f * RandomBothWays();
        y = 500.0 + 400.0f * RandomBothWays();
        z = 400.0f * RandomBothWays();
        to.x = info->mControl->mPosition.x + x;
        to.y = info->mControl->mPosition.y + y;
        to.z = info->mControl->mPosition.z + z;
        info->mControl->mRotation.x = Random() & 0xFFF;
        info->mControl->mRotation.y = Random() & 0xFFF;
        info->mControl->mRotation.z = Random() & 0xFFF;
        info->mControl->mTurn.x = (Random() & 0xFF) - 0x80;
        info->mControl->mTurn.y = (Random() & 0x40) - 0x20;
        info->mControl->mTurn.z = (Random() & 0x80) - 0x40;
        VecSubtract(&to, &info->mControl->mPosition, &way);
        VecSetLength(&way, &info->mControl->mStep, VecLength(&way), 20.0f);
        SoundPlaySpaced(0x6DA, &info->mControl->mPosition, 1, 10);
        fn_7F1EDD18(info->mControl, &color, 3);
        fn_7F228CE4(info->mControl);
    }
    info->mControl->mPosition.y -= 2.0;
    if (time > 20) {
        info->mControl->mStep.y = -200.0f;
    }
    if (info->mControl->mPosition.y < 100.0f) {
        info->mStart = info->mControl->mPosition;
        info->mControl->mStep = lbl_7F493220;
        return 1;
    }
    info->mStart = info->mControl->mPosition;
    info->mStartRotation = info->mControl->mRotation;
    return 0;
}

/* Bobs on the place until a round is over (1), and lets the things turn back. */
static s32 SwarmSettle(MantisSwarm* self, ThingInfo* info, s32 time, s32 group) {
    s32 i;
    s32 count = self->mBobs[group];
    s32 frame = count % 16;
    s32 before;
    s32 now;

    self->mBobs[group] = count + 1;
    if (count + 1 == 16) {
        info->mControl->mStep.y = 0.0f;
        info->mControl->mTurn = info->mStartRotation;
        for (i = 0; i < kSwarmThings; i++) {
            self->mThings[group][i]->mControl->mStep.y = 0.0f;
            self->mThings[group][i]->mControl->mTurn = self->mThings[group][i]->mStartRotation;
        }
        return 1;
    }
    before = AngleCos((frame - 1) * 256);
    now = -AngleCos(frame * 256);
    info->mControl->mStep.y = (now + before) * 224 / 4096;
    if (info->mControl->mTurn.x > 0) {
        info->mControl->mTurn.x -= 128;
    }
    for (i = 0; i < kSwarmThings; i++) {
        self->mThings[group][i]->mControl->mStep.y = info->mControl->mStep.y;
        self->mThings[group][i]->mControl->mTurn.x = info->mControl->mTurn.x;
    }
    return 0;
}

static s32 SwarmAim(MantisSwarm* self, ThingInfo* info, s32 time, s32 group) {
    Vec4 way;
    s32 i;
    s32 before;
    s32 now;
    s32 turn;
    s32 frames;
    s32 frame;

    if (time == 0) {
        info->mControl->mPosition.y = info->mStart.y;
        for (i = 0; i < kSwarmThings; i++) {
            self->mThings[group][i]->mControl->mPosition.y = info->mControl->mPosition.y;
        }
    }
    frame = time % 16;
    before = AngleCos((frame - 1) * 256);
    now = -AngleCos(frame * 256);
    info->mControl->mStep.y = (now + before) * 224 / 4096 + 32;
    if (info->mControl->mTurn.x < 0x400) {
        info->mControl->mTurn.x += 0x80;
    }
    VecSubtract(&gSnakePosition, &info->mControl->mPosition, &way);
    turn = AngleWay(info->mControl->mRotation.y, VecYaw(&way));
    if (turn > 0) {
        if (turn > 48) {
            info->mControl->mTurn.y += 48;
        } else {
            info->mControl->mTurn.y += turn;
        }
    } else {
        if (turn < -48) {
            info->mControl->mTurn.y -= 48;
        } else {
            info->mControl->mTurn.y += turn;
        }
    }
    for (i = 0; i < kSwarmThings; i++) {
        self->mThings[group][i]->mControl->mStep.y = info->mControl->mStep.y;
        self->mThings[group][i]->mControl->mTurn.x = info->mControl->mTurn.x;
        self->mThings[group][i]->mControl->mTurn.y = info->mControl->mTurn.y;
    }
    if (time == 16) {
        way.y = 0.0f;
        frames = SwarmWayFree(info, way) / 192;
        self->mFlights[self->mTurn & 1] = frames;
        VecSetLength(&way, &info->mControl->mStep, VecLength(&way), 192.0f);
        if (frames == 0) {
            info->mControl->mStep = lbl_7F493220;
            self->mBobs[self->mTurn & 1] = 0;
        }
        info->mControl->mTurn.y = VecYaw(&way);
        for (i = 0; i < kSwarmThings; i++) {
            self->mThings[group][i]->mControl->mStep = info->mControl->mStep;
            self->mThings[group][i]->mControl->mTurn.y = info->mControl->mTurn.y;
        }
        SoundPlaySpaced(0x6CA, &info->mControl->mPosition, 1, 15);
        return 1;
    }
    return 0;
}

static s32 SwarmShoot(MantisSwarm* self, ThingInfo* info, s32 time, s32 group) {
    s32 turn = self->mTurn & 1;
    s32 i;
    s32 frame;
    s32 before;
    s32 now;

    if (self->mFlights[turn] > 0) {
        if (--self->mFlights[turn] == 0) {
            self->mBobs[turn] = 0;
            info->mControl->mStep = lbl_7F493220;
            for (i = 0; i < kSwarmThings; i++) {
                self->mThings[group][i]->mControl->mStep = info->mControl->mStep;
            }
        }
    } else if (SwarmSettle(self, info, time, turn)) {
        return 1;
    }
    if (self->mFlights[turn] < 24) {
        if (info->mControl->mTurn.x > 0) {
            info->mControl->mTurn.x -= 42;
        }
        for (i = 0; i < kSwarmThings; i++) {
            self->mThings[group][i]->mControl->mTurn = info->mControl->mTurn;
        }
    }
    if (self->mFlights[turn] < 8) {
        EaseFAllBy8(&info->mControl->mStep, &lbl_7F493220, 3);
        for (i = 0; i < kSwarmThings; i++) {
            self->mThings[group][i]->mControl->mStep = info->mControl->mStep;
        }
    }
    frame = self->mBobs[turn] % 16;
    before = AngleCos((frame - 1) * 256);
    now = -AngleCos(frame * 256);
    info->mControl->mStep.y = (now + before) * 128 / 4096;
    for (i = 0; i < kSwarmThings; i++) {
        self->mThings[group][i]->mControl->mStep.y = info->mControl->mStep.y;
    }
    return 0;
}

static s32 SwarmReturn(MantisSwarm* self, ThingInfo* info, s32 time, s32 group) {
    Vec4 way;
    s32 i;
    s32 distance;
    s32 turn;
    s32 yaw;

    info->mFlags |= kThingIsFree;
    VecSubtract(&info->mStart, &info->mControl->mPosition, &way);
    way.y = 0.0f;
    distance = VecLength(&way);
    if (time == 0) {
        SoundPlaySpaced(0x6CA, &info->mControl->mPosition, 1, 15);
        yaw = VecYaw(&way);
        info->mControl->mTurn.y = yaw;
        info->mControl->mTurn.x = 0x400;
        VecSetLength(&way, &info->mControl->mStep, distance, 192.0f);
        for (i = 0; i < kSwarmThings; i++) {
            self->mThings[group][i]->mControl->mStep = info->mControl->mStep;
            self->mThings[group][i]->mControl->mTurn = info->mControl->mTurn;
        }
        self->mFlights[self->mTurn & 1] = 0;
    }
    turn = self->mTurn & 1;
    switch (self->mFlights[turn]) {
    case 0:
        if (distance < 192) {
            info->mControl->mStep = lbl_7F493220;
            info->mControl->mPosition = info->mStart;
            self->mFlights[turn]++;
            self->mBobs[turn] = 0;
            for (i = 0; i < kSwarmThings; i++) {
                self->mThings[group][i]->mControl->mStep = info->mControl->mStep;
                self->mThings[group][i]->mControl->mPosition = self->mThings[group][i]->mStart;
            }
        }
        break;
    case 1:
        if (SwarmSettle(self, info, time, turn)) {
            SoundPlaySpaced(0x6CB, &info->mControl->mPosition, 1, 15);
            info->mControl->mPosition = info->mStart;
            for (i = 0; i < kSwarmThings; i++) {
                self->mThings[group][i]->mControl->mPosition = self->mThings[group][i]->mStart;
            }
            return 1;
        }
        break;
    }
    return 0;
}

static void SwarmUpdate(MantisSwarm* self) {
    s32 turn;
    s32 frame;
    s32 before;
    s32 now;
    s32 i;
    s32 time;
    s32 k;
    s32 state;
    s32 count;
    ThingInfo* info;

    if (gMantisSwarm < 0) {
        ActorEnd(self);
        return;
    }
    turn = self->mTurn & 1;
    for (i = 0; i < kSwarms; i++) {
        state = self->mStates[i];
        info = self->mThings[i][0];
        time = 0;
        SwarmShareHit(self, i);
        if (info->mWasHit != 0 && (i == 0 && gMantisFell1 == 0 || i == 1 && gMantisFell2 == 0)) {
            /* the fall in one frame; the count isn't begun again, so that five that lie are enough, whichever they are */
            count = 0;
            do {
                for (k = 0; k < kSwarmThings; k++) {
                    if (SwarmFall(self->mThings[i][k], time)) {
                        count++;
                    }
                }
                time++;
            } while (count < kSwarmThings);
            if (i == 0 && (sWhich == 1 || sWhich == 0)) {
                gMantisFell1 = 1;
            } else if (sWhich != 1) {
                gMantisFell2 = 1;
            }
        }
        time = self->mTimes[i];
        if (turn == i) {
            self->mTimes[i] = time + 1;
            switch (state) {
            case kSwarmAims:
                if (info->mWasHit != 0 || self->mIsHit == 1) {
                    self->mStates[turn]++;
                    self->mTimes[turn] = 0;
                } else if (SwarmAim(self, info, time, i)) {
                    self->mStates[turn]++;
                    self->mTimes[turn] = 0;
                }
                break;
            case kSwarmShoots:
                if (info->mWasHit != 0 || self->mIsHit == 1) {
                    info->mControl->mStep = lbl_7F493220;
                    self->mStates[turn]++;
                    self->mTimes[turn] = 0;
                } else if (SwarmShoot(self, info, time, i)) {
                    info->mControl->mStep = lbl_7F493220;
                    for (k = 0; k < kSwarmThings; k++) {
                        self->mThings[i][k]->mControl->mStep = info->mControl->mStep;
                    }
                    self->mStates[turn]++;
                    self->mTimes[turn] = 0;
                }
                break;
            case kSwarmPasses:
                self->mTurn++;
                if (info->mWasHit != 0 || self->mIsHit == 1) {
                    self->mStates[i]++;
                    self->mTurn--;
                } else if (self->mTurn > 4) {
                    self->mStates[turn]++;
                } else {
                    self->mStates[turn] = kSwarmAims;
                }
                self->mTimes[turn] = 0;
                break;
            case kSwarmReturns:
                if (info->mWasHit != 0 || self->mIsHit == 1) {
                    info->mControl->mStep = lbl_7F493220;
                    self->mStates[turn]++;
                    self->mTimes[turn] = 0;
                    self->mTurn++;
                } else if (SwarmReturn(self, info, time, i)) {
                    self->mStates[turn]++;
                    self->mTimes[turn] = 0;
                    self->mTurn++;
                }
                break;
            case 4:
            default:
                self->mTurn++;
                if (self->mThings[0][0]->mWasHit != 0 && self->mThings[1][0]->mWasHit != 0) {
                    ActorEnd(self);
                } else if (self->mThings[0][0]->mWasHit != 0) {
                    if (turn == 1) {
                        ActorEnd(self);
                    }
                } else if (self->mThings[1][0]->mWasHit != 0) {
                    if (turn == 0) {
                        ActorEnd(self);
                    }
                } else if (turn == 0) {
                    ActorEnd(self);
                }
                break;
            }
        } else if (info->mWasHit == 0 && self->mIsHit != 1 && self->mTurn != 0 && self->mTurn <= 6) {
            frame = self->mTime % 32;
            before = AngleCos((frame - 1) * 128);
            now = -AngleCos(frame * 128);
            info->mControl->mStep.y = (now + before) * 224 / 4096;
            for (k = 0; k < kSwarmThings; k++) {
                self->mThings[i][k]->mControl->mStep.y = info->mControl->mStep.y;
            }
        }
    }
    self->mTime++;
}

static void SwarmEnd(MantisSwarm* self) {
    ThingInfo* info;
    s32 i, k;

    for (i = 0; i < kSwarms; i++) {
        for (k = 0; k < kSwarmThings; k++) {
            info = self->mThings[i][k];
            if (info != NULL && info->mControl != NULL) {
                info->mFlags &= ~(kThingIsFree | kThingKeepsLife | kThingStands | kThingFlies | 8);
                info->mControl->mStep = lbl_7F493220;
                info->mControl->mPosition = info->mStart;
                info->mControl->mTurn = info->mStartRotation;
            }
        }
    }
    gMantisSwarm = 0;
}

static s32 SwarmInit(MantisSwarm* self, s32 which) {
    s32 i, k;
    ThingInfo* info;

    for (i = 0; i < kSwarms; i++) {
        for (k = 0; k < kSwarmThings; k++) {
            if (which == 1) {
                info = ThingFind(kSwarm1Name + k);
            } else if (which == 2) {
                info = ThingFind(kSwarm2Name + k);
            } else if (i == 0) {
                if ((info = ThingFind(kSwarm1Name + k)) == NULL) {
                    sWhich = 2;
                    which = 2;
                    info = ThingFind(kSwarm2Name + k);
                }
            } else if (i == 1) {
                if ((info = ThingFind(kSwarm2Name + k)) == NULL) {
                    sWhich = 1;
                    which = 1;
                    info = ThingFind(kSwarm1Name + k);
                }
            }
            if (info == NULL) {
                return -1;
            }
            if (info != NULL) {
                info->mFlags &= ~kThingIsPushed;
                info->mFlags |= kThingKeepsLife | kThingStands | kThingFlies | 8;
                self->mThings[i][k] = info;
            }
        }
        self->mStates[i] = kSwarmAims;
        self->mTimes[i] = 0;
        SoundPlaySpaced(0x6CB, &info->mControl->mPosition, 1, 15);
    }
    self->mTurn = 0;
    self->mTime = 0;
    gMantisSwarm = 1;
    return 0;
}

void* NewMantisSwarm(s32 which) {
    MantisSwarm* self;

    if (gMantisSwarm > 0) {
        return NULL;
    }
    self = ActorNew(8, 0x2000, sizeof(MantisSwarm), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SwarmUpdate, (ActorFunc)SwarmEnd);
        if (SwarmInit(self, which) < 0) {
            ActorEnd(self);
            return NULL;
        }
        if (which != 0) {
            self->mIsHit = 1;
            if (which == 1) {
                sWhich = 1;
            }
            if (which == 2) {
                sWhich = 2;
            }
        } else {
            sWhich = 0;
        }
    }
    return self;
}
