#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/Ground.h"
#include "Game/Gull.h"
#include "Game/GullDrop.h"
#include "Game/Map.h"
#include "Game/MapBoxes.h"
#include "Game/PointTools.h"
#include "Game/Situation.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The flock's own frame, and how a script makes it with all its gulls. */

enum { kMostGulls = 100, kLines = 32, kAreas = 16, kBoxes = 16 };

enum {                              /* where a gull begins: the second byte of a value of option u */
    kAtPlace = 0x100,
    kOnLine = 0x200,
    kInArea = 0x400
};

enum { kSideOne = 1, kSideTwo = 2 };

static Vec4 sAttackSize = {600.0f, 600.0f, 600.0f, 0.0f};
static Vec4 sPeckSize = {200.0f, 50.0f, 200.0f, 0.0f};

static void GullFlockMove(GullFlock* self) {
    Gull* gull = self->mFirst;

    if (gull != NULL) {
        self->mControl.mPosition = gull->mPosition;
        self->mControl.mRotation = gull->mRotation;
    }
}

/* Droppings (a guess): from high above Snake, and from those in the box that the script names. */
static void GullFlockDrop(GullFlock* self) {
    Gull* gull;
    Gull* found = NULL;

    if (self->mDropBox == 0 || gState->x13e_ == 1) {
        return;
    }
    if (self->mDropWait2 == 0) {
        Vec4 min, max;

        min.x = gSnakePosition.x - 1000.0f;
        min.y = 1000.0f + gSnakePosition.y;
        min.z = gSnakePosition.z - 1000.0f;
        min.w = 1.0f;
        max.x = 1000.0f + gSnakePosition.x;
        max.y = 100000.0f + gSnakePosition.y;
        max.z = 1000.0f + gSnakePosition.z;
        max.w = 1.0f;
        for (gull = lbl_805816F0->mFirst; gull != NULL; gull = gull->mNextGull) {
            if (BoxHasPoint(&gull->mPosition, &min, &max)) {
                Vec4 at;

                if (gull->mPosition.y >= 3000.0f) {
                    Matrix matrix;

                    TransformMake(&gSnakePosition, &gSnakeControl->mRotation);
                    TransformGet2(&matrix);
                    at.x = GullRandomBetween(self, -100, 100);
                    at.y = 5000.0f;
                    at.z = GullRandom(self, 150);
                    at.w = 1.0f;
                    MatrixApply(&matrix, &at, &at);
                } else {
                    at = gull->mPosition;
                }
                NewGullDrop(&at);
                self->mDropWait2 = GullRandomBetween(self, 500, 750);
                break;
            }
        }
    } else if (self->mDropWait2 > 0) {
        self->mDropWait2--;
    }
    if (self->mDropWait > 0) {
        self->mDropWait--;
        return;
    }
    for (gull = lbl_805816F0->mFirst; gull != NULL; gull = gull->mNextGull) {
        if (gull->mDropWait != 0) {
            gull->mDropWait--;
        } else if (found == NULL && MapBoxHolds(gull->mGrounds, &gull->mPosition, self->mDropBox)) {
            found = gull;
        }
    }
    if (found != NULL) {
        Vec4 at;

        at.x = 0.0f;
        at.y = -20.0f;
        at.z = -50.0f;
        at.w = 1.0f;
        MatrixApply(&found->mMatrix, &at, &at);
        NewGullDrop(&at);
        self->mDropWait = GullRandomBetween(self, 400, 600);
        found->mDropWait = GullRandomBetween(self, 10, 12);
    }
}

/* In a frame one gull hits whom it goes for, and one pecks. */
static void GullFlockAttack(GullFlock* self) {
    Gull* gull;
    s32 i;

    {
        Target* attack = &self->mAttack;
        TargetDamage* damage = &self->mAttackDamage;

        gull = self->mAttackers[0];
        if (gull != NULL && gull->mVictim != NULL && gull->mVictimTarget != NULL
            && gull->mPosition.y < 500.0f + gull->mVictim->mPosition.y) {
            Matrix matrix;
            Vec4 push;

            TargetInit(attack, kTargetAttacks, 0, (u32)gull->mVictimTarget->mSide == kSideOne ? kSideOne : kSideTwo, &sAttackSize, &lbl_7F493220);
            TargetSetKind(attack, 0x10000000000LL);
            TransformMake(&gull->mPosition, &gull->mRotation);
            TransformGet2(&matrix);
            TargetSetMatrixPlace(attack, &matrix, gCurrentMap);
            PSVEC4Scale(&matrix.mRow[2], &push, 100.0f);
            TargetSetDamage(attack, damage, 0, 0xFF, 0, 3, &push);
            TargetAdd(attack);
            TargetAimAt(attack, gull->mVictimTarget);
        }
    }
    {
        Target* attack = &self->mAttack2;
        TargetDamage* damage = &self->mAttack2Damage;

        for (i = 0; i < 20 + self->x38_ % 20; i++) {
            gull = self->mPeckers[i % 20];
            if (gull != NULL) {
                Matrix matrix;
                Vec4 push;

                TargetInit(attack, kTargetAttacks, 0, 2, &sPeckSize, &lbl_7F493220);
                TargetSetKind(attack, 0x1000000000000LL);
                TransformMake(&gull->mPosition, &gull->mRotation);
                TransformGet2(&matrix);
                TargetSetMatrixPlace(attack, &matrix, gCurrentMap);
                PSVEC4Scale(&matrix.mRow[2], &push, 100.0f);
                TargetSetDamage(attack, damage, 0, 0xFF, 0, 10, &push);
                TargetAdd(attack);
                break;
            }
        }
    }
    for (i = 0; i < 20; i++) {
        self->mPeckers[i] = NULL;
    }
}

/* Those near Snake are heard, only a few of them in one frame. */
static void GullFlockSound(GullFlock* self) {
    Gull* gull;
    s32 isFull = 0;
    s32 sounds = 0;
    s32 others = 0;
    s32 start, i;

    for (gull = self->mFirst; gull != NULL; gull = gull->mNextGull) {
        Vec4 min, max;

        min.x = gull->mPosition.x - 9000.0f;
        min.y = gull->mPosition.y - 9000.0f;
        min.z = gull->mPosition.z - 9000.0f;
        min.w = 1.0f;
        max.x = 9000.0f + gull->mPosition.x;
        max.y = 9000.0f + gull->mPosition.y;
        max.z = 9000.0f + gull->mPosition.z;
        max.w = 1.0f;
        if (BoxHasPoint(&gSnakePosition, &min, &max)) {
            if (!isFull && !GullFlockAddCaller(gull->mFlock, gull)) {
                isFull = 1;
            }
            if (sounds < 4) {
                if (gull->mSounds & 0x10) {
                    GullSound(gull, self->mCries[sounds], &gull->mPosition, 0);
                    self->mCries[sounds]++;
                    if (self->mCries[sounds] >= 4) {
                        self->mCries[sounds] = 0;
                    }
                    sounds++;
                } else if (gull->mSounds & 0x20) {
                    GullSound(gull, self->mCries[sounds] + 1, &gull->mPosition, 0);
                    self->mCries[sounds]++;
                    if (self->mCries[sounds] >= 4) {
                        self->mCries[sounds] = 0;
                    }
                    sounds++;
                } else if (gull->mSounds & 0x40) {
                    GullSound(gull, rand() % 2 + 8, &gull->mPosition, 0);
                    sounds++;
                }
                gull->mSoundWait = GullRandomBetween(self, 20, 30);
            }
            if (others < 8) {
                if (gull->mSounds & 0x100) {
                    GullSound(gull, 0x19, &gull->mPosition, 0);
                }
                if (gull->mSounds & 0x200) {
                    GullSound(gull, 0x16, &gull->mPosition, 0);
                }
                if (gull->mSounds & 0x400) {
                    if (rand() % 2) {
                        GullSound(gull, 0x17, &gull->mPosition, 0);
                    } else {
                        GullSound(gull, 0x18, &gull->mPosition, 0);
                    }
                }
                others++;
            }
        }
    }
    start = GullRandom(self, 4);
    for (i = 0; i < 4; i++) {
        s32 sound = (start + i) % 4;

        gull = self->mCallers[i];
        if (gull != NULL && gull->mCryWait == 0 && gull->mState < 27 && !(gull->mBody.mFlags & 0x3000)) {
            GullCry(gull, sound + 14, 0);
            gull->mCryWait = GullRandomBetween(self, 140, 180);
        }
    }
    GullFlockForgetCallers(self);
}

static void GullFlockFrames(GullFlock* self) {
    Gull* gull;

    for (gull = self->mFirst; gull != NULL; gull = gull->mNextGull) {
        gull->mFrame(gull);
    }
}

static void GullFlockUpdate(GullFlock* self) {
    gCurrentMap = self->mMap;
    if (self->mFirst == NULL) {
        ActorEnd(self);
        return;
    }
    GullFlockSense(self);
    GullFlockReadOrders(self);
    GullFlockStartle(self);
    GullFlockMove(self);
    GullFlockAttack(self);
    GullFlockDrop(self);
    GullFlockSound(self);
    GullFlockFrames(self);
}

static void GullFlockEnd(GullFlock* self) {
    Gull* gull;
    Gull* next;

    lbl_805816F0 = NULL;
    lbl_80580970 = NULL;
    for (gull = self->mFirst; gull != NULL; gull = next) {
        next = gull->mNextGull;
        GullFlockRemove(self, gull);
    }
    ActorUnlink(&self->mActor);
    fn_7F023E10(&self->mControl);
    MotionPosesEnd(&self->mPoses);
}

/* The gulls by the script's options, a value for each in: n the names; u where it begins (kAtPlace.. and which line or area; p, l and f
 * are the places, lines and areas, in pairs of corners), y the yaw (below 0: any), i in which box it stays (t the map's boxes by name, a
 * others by their corners), m the motion, r the kind. */
static s32 GullFlockMakeGulls(GullFlock* self) {
    Vec4 ways[kLines];
    Vec4 lineFrom[kLines], lineTo[kLines];
    Vec4 areaMin[kAreas], areaMax[kAreas];
    Vec4 areaSize[kAreas];
    Vec4 boxMin[kBoxes], boxMax[kBoxes];
    Vec4 mapBoxMin[kBoxes], mapBoxMax[kBoxes];
    f32 spread[kLines];
    s32 lengths[kLines];
    s32 yaws[kLines];
    s32 lineCount[kLines], lineMade[kLines];
    s32 areaCount[kAreas], areaMade[kAreas];
    Vec4 place, step;
    Vec4 min, max;
    GroundCell* cell;
    NamedBox* box;
    s32 yaw;
    s32 motion;
    char* places;
    s32 i;
    s32 index;
    char* names;
    char* spots;
    char* yawValues;
    char* boxValues;
    char* motions;
    char* kindValues;
    char* at;
    char* lines;
    char* mapBoxNames;
    char* corners;
    s16 boxes = 0;
    s16 mapBoxes = 0;
    Gull* gull;
    s16 kinds;
    s32 name;
    s32 kind;
    s32 value;

    /* the game's own mistake: twice as many as areaCount and areaMade have; the arrays after them are cleared here too */
    for (i = 0; i < kLines; i++) {
        lineCount[i] = 0;
        lineMade[i] = 0;
        areaCount[i] = 0;
        areaMade[i] = 0;
    }
    names = ScriptFind('n');
    if (names != NULL) {
        at = names;
        for (i = 0; i < kMostGulls; i++) {
            if (at == NULL) {
                break;
            }
            ScriptGoOnAt(at);
            ScriptNextNumber();
            at = ScriptMore();
        }
    }
    spots = ScriptFind('u');
    if (spots != NULL) {
        at = spots;
        for (i = 0; i < kMostGulls; i++) {
            s32 value, kind, index;

            if (at == NULL) {
                break;
            }
            ScriptGoOnAt(at);
            value = ScriptNextNumber();
            at = ScriptMore();
            index = value & 0xFF;
            kind = value & 0xFF00;
            if (kind & kOnLine) {
                lineCount[index]++;
            } else if (kind & kInArea) {
                areaCount[index]++;
            }
        }
    }
    kinds = 0;
    places = ScriptFind('p');
    if (places != NULL) {
        kinds |= kAtPlace;
    }
    lines = ScriptFind('l');
    if (lines != NULL) {
        for (i = 0; i < kLines; i++) {
            if (ScriptVector(lines, &lineFrom[i]) != 0) {
                break;
            }
            if (ScriptVector(lines, &lineTo[i]) != 0) {
                break;
            }
            WayTo(&ways[i], &lengths[i], &yaws[i], &lineFrom[i], &lineTo[i]);
            yaws[i] += 0x400;
            if (lineCount[i] == 0) {
                spread[i] = 0.0f;
            } else {
                spread[i] = 0.6f * (1.0f / lineCount[i]);
            }
            lineMade[i] = 0;
        }
        kinds |= kOnLine;
    }
    places = ScriptFind('f');           /* the game's own mistake: option p is forgotten */
    if (places != NULL) {
        for (i = 0; i < kAreas; i++) {
            if (ScriptVector(places, &areaMin[i]) != 0) {
                break;
            }
            if (ScriptVector(places, &areaMax[i]) != 0) {
                break;
            }
            PSVEC4Subtract(&areaMax[i], &areaMin[i], &areaSize[i]);
            if (areaCount[i] != 0) {
                SqrtAbs(areaCount[i]);
            }
        }
        kinds |= kInArea;
    }
    yawValues = ScriptFind('y');
    mapBoxNames = ScriptFind('t');
    if (mapBoxNames != NULL) {
        for (i = 0; i < kBoxes; i++) {
            s32 name;

            if (mapBoxNames == NULL) {
                break;
            }
            ScriptGoOnAt(mapBoxNames);
            name = ScriptNextNumber();
            mapBoxNames = ScriptMore();
            MapBoxFind(MapsGrounds(self->mMap), name, &cell, &box);
            mapBoxMin[i].x = cell->mX + box->mMinX;
            mapBoxMin[i].y = cell->mY + box->mMinY;
            mapBoxMin[i].z = cell->mZ + box->mMinZ;
            mapBoxMax[i].x = cell->mX + box->mMaxX;
            mapBoxMax[i].y = cell->mY + box->mMaxY;
            mapBoxMax[i].z = cell->mZ + box->mMaxZ;
            mapBoxes++;
        }
    }
    corners = ScriptFind('a');
    if (corners != NULL) {
        for (i = 0; i < kBoxes; i++) {
            if (ScriptVector(corners, &boxMin[i]) != 0) {
                break;
            }
            if (ScriptVector(corners, &boxMax[i]) != 0) {
                break;
            }
            boxes++;
        }
    }
    boxValues = ScriptFind('i');
    motions = ScriptFind('m');
    kindValues = ScriptFind('r');
    self->mMade = 0;
    for (i = 0; i < kMostGulls; i++) {

        if (names == NULL) {
            break;
        }
        ScriptGoOnAt(names);
        name = ScriptNextNumber();
        names = ScriptMore();
        if (spots != NULL) {
            ScriptGoOnAt(spots);
            value = ScriptNextNumber();
            spots = ScriptMore();
        } else {
            value = 0;
        }
        kind = value & 0xFF00;
        index = value & 0xFF;
        if (kind == 0) {
            kind = kinds;
        }
        yaw = 0;
        if (kind & kAtPlace) {
            if (places != NULL) {
                ScriptGoOnAt(places);
                ScriptVector(places, &place);
                places = ScriptMore();
            }
            if (yawValues != NULL) {
                ScriptGoOnAt(yawValues);
                yaw = ScriptNextNumber();
                if (yaw < 0) {
                    yaw = GullRandomBetween(self, 0, 4096);
                }
                yawValues = ScriptMore();
            } else {
                yaw = GullRandomBetween(self, 0, 4096);
            }
        } else if (kind & kOnLine) {
            s32 made = lineMade[index];
            f32 part, share;

            if (made > 0 && made < lineCount[index]) {
                part = spread[index] * RandomNextBothWays(&self->mSeed);
            } else {
                part = 0.0f;
            }
            if (lineCount[index] != 0) {
                share = part + (f32)made / lineCount[index];
            } else {
                share = 0.0f;
            }
            PSVEC4Scale(&ways[index], &step, share * lengths[index]);
            PSVEC4Add(&lineFrom[index], &step, &place);
            if (yawValues != NULL) {
                ScriptGoOnAt(yawValues);
                yaw = ScriptNextNumber();
                if (yaw < 0) {
                    s32 side = GullRandom(self, 2) == 0 ? 0x400 : 0xC00;

                    yaw = yaws[index] + GullRandomBetween(self, -400, 400) + side;
                }
                yawValues = ScriptMore();
            } else {
                s32 side = GullRandom(self, 2) == 0 ? 0x400 : 0xC00;

                yaw = yaws[index] + GullRandomBetween(self, -400, 400) + side;
            }
            lineMade[index]++;
        } else if (kind & kInArea) {
            place.x = GullRandomBetween(self, areaMin[index].x, areaMax[index].x);
            place.y = GullRandomBetween(self, areaMin[index].y, areaMax[index].y);
            place.z = GullRandomBetween(self, areaMin[index].z, areaMax[index].z);
            place.w = 1.0f;
            if (yawValues != NULL) {
                ScriptGoOnAt(yawValues);
                yaw = ScriptNextNumber();
                if (yaw < 0) {
                    yaw = GullRandomBetween(self, 0, 4096);
                }
                yawValues = ScriptMore();
            } else {
                yaw = GullRandomBetween(self, 0, 4096);
            }
            areaMade[index]++;
        }
        if (boxValues != NULL) {
            ScriptGoOnAt(boxValues);
            value = ScriptNextNumber();
            boxValues = ScriptMore();
            index = value & 0xFF;
            if (value & 0x100) {
                min = mapBoxMin[index];
                max = mapBoxMax[index];
            } else if (value & 0x200) {
                min = boxMin[index];
                max = boxMax[index];
            } else if (mapBoxes != 0) {
                min = mapBoxMin[0];
                max = mapBoxMax[0];
            } else if (boxes != 0) {
                min = boxMin[index];
                max = boxMax[index];
            } else {
                min.x = place.x - 500.0f;
                min.y = place.y - 500.0f;
                min.z = place.z - 500.0f;
                max.x = 500.0f + place.x;
                max.y = 500.0f + place.y;
                max.z = 500.0f + place.z;
            }
        } else if (mapBoxes != 0) {
            min = mapBoxMin[0];
            max = mapBoxMax[0];
        } else if (boxes != 0) {
            min = boxMin[0];
            max = boxMax[0];
        } else {
            min.x = place.x - 500.0f;
            min.y = place.y - 500.0f;
            min.z = place.z - 500.0f;
            max.x = 500.0f + place.x;
            max.y = 500.0f + place.y;
            max.z = 500.0f + place.z;
        }
        if (motions != NULL) {
            ScriptGoOnAt(motions);
            motion = ScriptNextNumber();
            motions = ScriptMore();
        } else {
            motion = 0;
        }
        if (kindValues != NULL) {
            ScriptGoOnAt(kindValues);
            value = ScriptNextNumber();
            kindValues = ScriptMore();
        } else {
            value = 0;
        }
        gull = NewGull(name, self->mMap, &place, yaw, motion, value, self, self->mMade, &min, &max);
        ActorLink(self, gull);
        if (gull == NULL) {
            return -1;
        }
        GullFlockAdd(self, gull);
        self->mMade++;
    }
    self->mCount = self->mMade;
    return 0;
}

static s32 GullFlockInit(GullFlock* self, s32 name, s32 map) {
    char* at;
    s32 i;
    Control* control;

    self->mName = name;
    self->mMap = map;
    self->x38_ = 0;
    self->mFlagsBefore = 0;
    self->mFlags = 0;
    self->x3c_ = ScriptNumber('q', 0);
    if (ScriptFind('s') != NULL) {
        self->mHasSeed = 1;
        self->mSeed = ScriptNextNumber();
    } else {
        self->mHasSeed = 0;
        self->mSeed = rand();
    }
    if (ScriptFind('b') != NULL) {
        self->mKind = ScriptNextNumber();
    } else {
        self->mKind = 0;
    }
    if (ScriptFind('z') != NULL) {
        self->mSpeed = ScriptNextNumber();
    } else {
        self->mSpeed = 30.0f;
    }
    self->mReach = 800;
    if (ScriptFind('g') != NULL) {
        self->mFallSpeed = ScriptNextNumber();
    } else {
        self->mFallSpeed = 250;
    }
    if (ScriptFind('e') != NULL) {
        self->mWaterY = ScriptNextNumber();
    } else {
        self->mWaterY = lbl_80556DEC;
    }
    self->mScript = ScriptNumber('w', 0);
    self->mFar = ScriptNumber('x', 10000);
    at = ScriptFind('d');
    if (at != NULL) {
        for (i = 0; i < 4; i++) {
            if (at != NULL) {
                ScriptGoOnAt(at);
                self->mModels[i] = ScriptNextNumber();
                at = ScriptMore();
                if (self->mModels[i] == 0x2159F8) {
                    self->mModels[i] = 0x879675;
                }
            } else {
                self->mModels[i] = 0;
            }
        }
    } else {
        for (i = 0; i < 4; i++) {
            self->mModels[i] = 0x2136B1;
        }
    }
    self->mDropBox = ScriptNumber('c', 0);
    self->mDropWait = GullRandomBetween(self, 90, 120);
    self->mDropWait2 = GullRandomBetween(self, 90, 120);
    control = &self->mControl;
    fn_7F022FB4(control, name, 0, 0);
    control->x38_[0] = 750.0f;
    control->mHeight = 1049.0f;
    fn_7F023F7C(control, 1200, 450, 500);
    fn_7F023FEC(control);
    fn_7F024034(control);
    fn_7F023FDC(control);
    fn_7F023FCC(control);
    control->x9c_ |= 0x20;
    control->mFlags |= 4;
    if (MotionPosesInit(&self->mPoses, 0x484AE1, self->mModels[0]) < 0) {    /* "kamome" */
        return -1;
    }
    self->mLast = NULL;
    self->mFirst = NULL;
    if (GullFlockMakeGulls(self) < 0) {
        return -1;
    }
    GullFlockForgetCallers(self);
    self->mSnakeStill = 0;
    self->mGathered = 0;
    self->x4a8_ = 0;
    self->mPecks = 0;
    GullFlockReadOrders(self);
    lbl_805816F0 = self;
    lbl_80580970 = GullsNear;
    return 0;
}

void* NewGullFlock(s32 name, s32 map) {
    GullFlock* self = ActorNew(6, 0x2000, sizeof(GullFlock), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GullFlockUpdate, (ActorFunc)GullFlockEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GullFlockInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
