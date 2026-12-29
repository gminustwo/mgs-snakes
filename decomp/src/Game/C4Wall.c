#include "Game/C4Wall.h"
#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/BeamSources.h"
#include "Game/DustCloud.h"
#include "Game/Effects.h"
#include "Game/GlassDust.h"
#include "Game/Situation.h"
#include "Game/Target.h"

/* A wall that C4 can blow up: it is shown whole or, afterwards, broken, by another model. */

enum { kWalls = 10 };

enum { kWallWhole, kWallBroken };           /* C4Wall.mState */

#define kC4 0x200LL                         /* 1 << its weapon number */
#define kGlassTexture 0x8F26BA
#define kGlassSound 0x209

typedef struct C4Wall {
    ActorListEnd mActor;                    /* 0x000 */
    Model* mWhole;                          /* 0x020  "w" */
    Model* mBroken;                         /* 0x024  "f" */
    Object* mObject;                        /* 0x028  one of the two */
    void* mLights;                          /* 0x02C  "l"; nobody uses it here */
    s32 mMap;                               /* 0x030 */
    s32 x34_;                               /* 0x034  1 */
    u8 x38_[8];
    Target mTarget;                         /* 0x040 */
    TargetDamage mDamage;                   /* 0x100 */
    s32 mName;                              /* 0x120 */
    s32 x124_;                              /* 0x124  0 */
    s32 mScript;                            /* 0x128  "b": runs when it breaks */
    s32 mState;                             /* 0x12C  "s" at first */
    s32 x130_;                              /* 0x130  200 */
    Vec4 mMiddle;                           /* 0x134 */
    Vec4 mSize;                             /* 0x144  half of it */
    CollideBox* mBoxes;                     /* 0x154  what the glass bounces on: list "D" */
    s32 mCount;                             /* 0x158  splinters of the first sheet */
    s32 mHasGlass;                          /* 0x15C  "i" */
    Vec4* mFrom;                            /* 0x160  where they fly from */
    Vec4 mWay;                              /* 0x164 */
    Matrix mMatrix;                         /* 0x174 */
    u8 x1b4_[0xC];
} C4Wall;
CHECK_OFFSETOF(C4Wall, mMiddle, 0x134);
CHECK_SIZEOF(C4Wall, 0x1C0);

static s32 sHitCount;                       /* 80581648  walls that a blast has hit in this frame */
static s32 sWallCount;                      /* 8058164C */
static C4Wall* sHit[kWalls];                /* 80581650 */

static void C4WallEnd(C4Wall* self) {
    BeamSourceRemove(&self->mObject->mMatrix.mRow[3]);
    if (self->mObject != NULL) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
    sWallCount--;
}

static void C4WallThrowGlass(C4Wall* self) {
    Vec4 a;
    Vec4 b;
    Vec4 c;
    Vec4 d;
    Vec4 e;

    a.x = 500.0f;
    a.y = -500.0f;
    a.z = 0.0f;
    a.w = 1.0f;
    b.x = -500.0f;
    b.y = -500.0f;
    b.z = 0.0f;
    b.w = 1.0f;
    c.x = 0.0f;
    c.y = 0.0f;
    c.z = 0.0f;
    c.w = 1.0f;
    d.x = -500.0f;
    d.y = 500.0f;
    d.z = 0.0f;
    d.w = 1.0f;
    e.x = 500.0f;
    e.y = 500.0f;
    e.z = 0.0f;
    e.w = 1.0f;
    self->mWay.x = 0.0f;
    self->mWay.y = 0.0f;
    self->mWay.z = -1.0f;
    self->mWay.w = 1.0f;
    self->mFrom = &self->mMiddle;
    self->mCount = 100;
    PSMTX44Identity(&self->mMatrix);
    self->mMatrix.mRow[3] = self->mMiddle;
    fn_7F329E34(self->mBoxes, &self->mMatrix, &a, &b, &c, self->mFrom, &self->mWay, self->mCount, kGlassTexture, kGlassSound);
    fn_7F329E34(self->mBoxes, &self->mMatrix, &a, &d, &c, self->mFrom, &self->mWay, 50, kGlassTexture, kGlassSound);
    fn_7F329E34(self->mBoxes, &self->mMatrix, &b, &e, &c, self->mFrom, &self->mWay, 50, kGlassTexture, kGlassSound);
}

static void C4WallUpdate(C4Wall* self) {
    if (self->mState == kWallBroken) {
        return;
    }
}

static void C4WallBreak(C4Wall* self) {
    Vec4 at;

    TargetForget(&self->mTarget);
    NoiseMake(6, &self->mTarget.mPosition, self->mMap);
    ObjectHide(self->mObject);
    ObjectFree(self->mObject);
    self->mObject = ObjectNew(self->mBroken, 0x11, 0);
    ObjectShow(self->mObject);
    at = (Vec4){self->mMiddle.x, self->mMiddle.y - 0.5 * self->mSize.y, self->mMiddle.z + 2.0f * self->mSize.z, self->mMiddle.w};
    fn_7F23B434(&at, 0, 0, 0, 0, 0, 0);
    at = (Vec4){self->mMiddle.x, self->mMiddle.y + 0.3 * self->mSize.y, self->mMiddle.z + 2.0f * self->mSize.z, self->mMiddle.w};
    fn_7F23B434(&at, 0, 0, 0, 0, 0, 0);
    at = (Vec4){self->mMiddle.x, self->mMiddle.y, self->mMiddle.z, self->mMiddle.w};
    fn_7F23B434(&at, 4, 2500, 2500, 0, 0, 9);
    self->mState = kWallBroken;
    if (self->mHasGlass) {
        Matrix matrix;

        C4WallThrowGlass(self);
        NewDustCloud(&self->mMatrix, 0xC8A4A4A4, 0, 0, 300.0f, 0.9f, 0.0f, 1.0f, 0.0f, 12, 0, 0.05f, 4.25f);
        PSMTX44Identity(&matrix);
        matrix.mRow[3].x = self->mMatrix.mRow[3].x - 500.0f;
        matrix.mRow[3].y = self->mMatrix.mRow[3].y + 600.0f;
        matrix.mRow[3].z = self->mMatrix.mRow[3].z;
        NewDustCloud(&matrix, 0xC8A4A4A4, 0, 0, 300.0f, 0.5f, 0.0f, 1.5f, 0.0f, 12, 0, 0.07f, 3.25f);
        matrix.mRow[3].x = self->mMatrix.mRow[3].x + 400.0f;
        matrix.mRow[3].y = self->mMatrix.mRow[3].y - 300.0f;
        matrix.mRow[3].z = self->mMatrix.mRow[3].z;
        NewDustCloud(&matrix, 0xC8A4A4A4, 0, 0, 300.0f, 0.75f, 0.0f, 1.25f, 0.0f, 12, 0, 0.06f, 3.75f);
    }
    if (self->mScript) {
        ScriptCall(self->mScript, NULL);
    }
}

static f32 C4WallDistance(C4Wall* self, Vec4* place) {
    f32 x = place->x - self->mMiddle.x;
    f32 y = place->y - self->mMiddle.y;
    f32 z = place->z - self->mMiddle.z;

    return sqrtf(x * x + y * y + z * z);
}

/* C4 has gone off there: of the walls it hit the nearest breaks. */
void fn_7F348C1C(Vec4* place) {
    f32 nearest = 3.40282e38f;
    s32 i;
    C4Wall* wall = NULL;

    for (i = 0; i < sHitCount; i++) {
        f32 distance = C4WallDistance(sHit[i], place);

        if (distance < nearest) {
            nearest = distance;
            wall = sHit[i];
        }
    }
    if (wall != NULL) {
        C4WallBreak(wall);
    }
    for (i = 0; i < sHitCount; i++) {
        sHit[i] = NULL;
    }
    sHitCount = 0;
}

static void C4WallHit(Target* attack, Target* target, void* data) {
    C4Wall* self = data;

    if (self->mState != kWallBroken && (target->mHit & 1) && (attack->mKind & kC4)) {
        sHit[sHitCount] = self;
        sHitCount++;
    }
}

static s32 C4WallInitTarget(C4Wall* self, s32 map);

/* The options: l lights, s whether it is broken already, w and f the two models, p the place, b what runs when it breaks, i with
 * glass, D what its splinters bounce on */
static s32 C4WallInit(C4Wall* self, s32 name, s32 map) {
    s32 place[4];                           /* the last one is never set */
    s32 lights;

    if (sWallCount >= kWalls) {
        return -1;
    }
    lights = ScriptNumber('l', 0);
    if (lights) {
        self->mLights = ResourceGet(ResourceId(lights, 'l'));
    } else {
        return -1;
    }
    if (ScriptFind('s') != NULL) {
        self->mState = ScriptNextNumber();
    }
    if (ScriptFind('w') != NULL) {
        self->mWhole = ResourceGet(ResourceId(ScriptNextNumber(), 'k'));
        if (self->mWhole == NULL) {
            return -1;
        }
        if (self->mState == kWallWhole) {
            self->mObject = ObjectNew(self->mWhole, 0x11, 0);
            ObjectShow(self->mObject);
        }
    } else {
        return -1;
    }
    if (ScriptFind('f') != NULL) {
        self->mBroken = ResourceGet(ResourceId(ScriptNextNumber(), 'k'));
        if (self->mBroken == NULL) {
            return -1;
        }
        if (self->mState == kWallBroken) {
            self->mObject = ObjectNew(self->mBroken, 0x11, 0);
            ObjectShow(self->mObject);
        }
    } else {
        return -1;
    }
    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), place);
        IntsToVec4(place, &self->mObject->mMatrix.mRow[3]);
        self->mObject->mMatrix.mRow[3].w = 1.0f;
    }
    self->mScript = ScriptNumber('b', 0);
    if (ScriptFind('i') != NULL) {
        self->mHasGlass = 1;
        self->mBoxes = fn_7F329F4C(ScriptNumber('D', 1));
    }
    C4WallInitTarget(self, map);
    self->x34_ = 1;
    self->mName = name;
    self->mMap = map;
    self->x124_ = 0;
    self->x130_ = 200;
    sWallCount++;
    return 0;
}

static s32 C4WallInitTarget(C4Wall* self, s32 map) {
    Vec4 size;
    Vec4 middle;
    Vec4 high;
    Vec4 low;
    Target* target = &self->mTarget;

    high = (Vec4){self->mWhole->mMax.x, self->mWhole->mMax.y, self->mWhole->mMax.z};
    low = (Vec4){self->mWhole->mMin.x, self->mWhole->mMin.y, self->mWhole->mMin.z};
    MatrixApply(&self->mObject->mMatrix, &high, &high);
    MatrixApply(&self->mObject->mMatrix, &low, &low);
    size.x = 0.5f * AbsF(high.x - low.x);
    size.y = 0.5f * AbsF(high.y - low.y);
    size.z = 0.5f * AbsF(high.z - low.z);
    PSVEC4Add(&high, &low, &middle);
    PSVEC4Scale(&middle, &middle, 0.5f);
    middle.x += self->mWhole->mCenter.x;
    middle.y += self->mWhole->mCenter.y;
    middle.z += self->mWhole->mCenter.z;
    middle.y *= 0.5f;
    PSVEC4Add(&middle, &self->mObject->mMatrix.mRow[3], &middle);
    PSVEC4Scale(&size, &size, 0.5f);
    TargetInit(target, 0x2001001, map, 3, &size, &lbl_7F493220);
    TargetSetDamage(target, &self->mDamage, 1, gState->mLife, 0, 0, &lbl_7F493220);
    TargetSetFunc(target, C4WallHit, self);
    TargetSetPlace(target, &middle, gCurrentMap);
    TargetAdd(target);
    self->mMiddle = (Vec4){middle.x, middle.y, middle.z, middle.w};
    self->mSize = (Vec4){size.x, size.y, size.z, size.w};
    return 0;
}

void* NewC4Wall(s32 name, s32 map) {
    C4Wall* self = ActorNew(6, 0x2000, sizeof(C4Wall), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)C4WallUpdate, (ActorFunc)C4WallEnd);
        if (C4WallInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
