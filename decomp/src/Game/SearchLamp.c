#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/BeamSources.h"
#include "Game/Effects.h"
#include "Game/FollowLamp.h"
#include "Game/HelipadLights.h"
#include "Game/HitEffects.h"
#include "Game/LampBurst.h"
#include "Game/SearchLamp.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"
#include "Sdk/MTX.h"

/* One of the helipad's two lamps that look for Snake: it follows its spot on the ground, and can be shot out. */

enum { kLampFollows = 0, kLampBreaks = 3, kLampStill = 4 };

typedef struct SearchLamp {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    Model* mBroken;                 /* 0x020 */
    Model* mModel;                  /* 0x024 */
    Object* mObject;                /* 0x028 */
    s32 mName;                      /* 0x02C */
    s32 x30_;                       /* 0x030  message 0 asks where it is */
    s32 x34_, x38_;                 /* 0x034  the option 'n' */
    s32 mScript;                    /* 0x03C  is called when it breaks, or 0 */
    s32 mLight;                     /* 0x040  the name of the light that goes with it, or 0 */
    s32 mFlags;                     /* 0x044  1: the light knows, 2: hit from the front (a guess) */
    u8 mIsOn;                       /* 0x048 */
    void* mResource;                /* 0x04C  of the option 'l' */
    s32 mMap;                       /* 0x050 */
    s32 mLife;                      /* 0x054 */
    u8 x58_[8];
    Target mTarget;                 /* 0x060 */
    Target mGlass;                  /* 0x120 */
    TargetDamage mDamage;           /* 0x1E0 */
    u8 x200_[4];
    Vec mWay;                       /* 0x204  where it shines */
    Vec mSpot;                      /* 0x210 */
    s32 mState;                     /* 0x21C  kLamp... */
    s32 mNumber;                    /* 0x220  which of the two */
    s32 mTime;                      /* 0x224  until it is still */
    u8 x228_[8];
} SearchLamp;
CHECK_OFFSETOF(SearchLamp, mDamage, 0x1E0);
CHECK_SIZEOF(SearchLamp, 0x230);

static s32 SearchLampTargets(SearchLamp* self, s32 map);

static void SearchLampEnd(SearchLamp* self) {
    BeamSourceRemove(&self->mObject->mMatrix.mRow[3]);
    if (self->mObject != NULL) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
}

static void SplintersThere(Vec4* at, Vec4* way) {
    Angles angles;
    Matrix matrix;

    fn_7F174234(way, &angles);
    TransformMake(at, &angles);
    TransformGet2(&matrix);
    fn_7F1E088C(&matrix);
}

/* Sparks from somewhere on its case. */
static void SearchLampSparks(SearchLamp* self) {
    s32 side = (Random() >> 8) & 1;
    Vec4 way;
    Vec4 at;
    s32 angle;

    at.x = self->mObject->mMatrix.mRow[3].x;
    at.y = self->mObject->mMatrix.mRow[3].y;
    at.z = self->mObject->mMatrix.mRow[3].z;
    at.x = (Random() >> 8) & 1 ? at.x - 160.0f : at.x + 180.0f;
    if ((Random() >> 8) & 1) {
        at.y += (u32)Random() % 300 - 150;      /* the game's mistake: half of these are over 4000000000 */
        at.z = side ? at.z - 180.0f : at.z + 180.0f;
    } else {
        at.y = side ? at.y - 180.0f : at.y + 180.0f;
        at.z += (u32)Random() % 300 - 150;
    }
    SoundPlayAt(0x4E, &at, 1);
    angle = (Random() >> 8) & 0xFFF;
    way.x = 100.0f * fn_7F17438C(angle);
    way.z = 100.0f * fn_7F174330(angle);
    way.y = (u32)((Random() >> 8) & 0x7F);
    SplintersThere(&at, &way);
}

/* Turns it from the direction it has to a place. */
static void LampTurnTo(Matrix* matrix, const Vec* at, Vec* way) {
    Mtx mtx;
    Vec here;
    Vec there;
    Vec up = { 0.0f, 1.0f, 0.0f };
    Vec4 turn;
    Vec4 more;
    Vec4 both;

    here.x = matrix->mRow[3].x;
    here.y = matrix->mRow[3].y;
    here.z = matrix->mRow[3].z;
    PSVECSubtract(at, &here, &there);
    matrix->mRow[3].x = matrix->mRow[3].y = matrix->mRow[3].z = 0.0f;
    MatrixToMtx(matrix, mtx);
    C_QUATMtx(&turn, mtx);
    fn_7F115334(way, &there, &up, &more);
    fn_7F114D04(&more, &turn, &both);
    PSMTXQuat(mtx, &both);
    fn_7F114E84(mtx, matrix);
    matrix->mRow[3].x = here.x;
    matrix->mRow[3].y = here.y;
    matrix->mRow[3].z = here.z;
    *way = there;
}

static void SearchLampFollow(SearchLamp* self) {
    Vec at;

    at.x = lbl_7F47F4D8[self->mNumber].x;
    at.y = lbl_7F47F4D8[self->mNumber].y;
    at.z = lbl_7F47F4D8[self->mNumber].z;
    LampTurnTo(&self->mObject->mMatrix, &at, &self->mWay);
    if (self->mLight != 0) {
        fn_7F34A04C(self->mLight, (s32)&self->mObject->mMatrix);
    }
}

/* It sinks its head. */
static void SearchLampBreaks(SearchLamp* self) {
    if (--self->mTime > 0) {
        if ((gFrames & 0x31) == 0) {
            SearchLampSparks(self);
        }
        self->mSpot.y -= 200.0f;
        LampTurnTo(&self->mObject->mMatrix, &self->mSpot, &self->mWay);
    } else {
        self->mState = kLampStill;
    }
}

static void SearchLampUpdate(SearchLamp* self) {
    Target* target = &self->mTarget;
    Message* message;
    s32 count;

    for (count = MessagesFor(self->mName, &message); count > 0; count--, message++) {
        if (message->mWords[0] == 0) {
            *(s32**)message->mWords[1] = &self->x30_;
        }
    }
    if (!(self->mFlags & 1) && self->mLight != 0) {
        fn_7F34A00C(self->mLight);
        self->mFlags |= 1;
    }
    switch (self->mState) {
    case kLampStill:
        break;
    case kLampFollows:
    case 1:
    case 2:
        SearchLampFollow(self);
        break;
    case kLampBreaks:
        SearchLampBreaks(self);
        break;
    }
    TargetSetMatrix(target, &self->mObject->mMatrix, gCurrentMap);
}

static void SearchLampHit(Target* attack, Target* target, void* data) {
    SearchLamp* self = data;
    Vec4 way = { -19500.0f, 14500.0f, -15000.0f, 0.0f };
    Object* old;

    if (!(target->mHit & 1)) {
        return;
    }
    TargetForget(target);
    if (!(attack->mKind & 0x80000000683FELL) || self->mLife <= 0) {
        return;
    }
    fn_7F33B7CC(attack, target);
    if (--self->mLife > 0) {
        NoiseMake(6, &self->mTarget.mPosition, self->mMap);
        SoundPlayAt(0x1FC, &self->mTarget.mPosition, 1);
        return;
    }
    old = self->mObject;
    LightsPutOut(&self->mTarget.mPosition, 4000.0f);
    if ((self->mObject = ObjectNew(self->mBroken, 0x11, 0)) == NULL) {
        return;
    }
    SoundPlayAt(self->mFlags & 2 ? 0x6B4 : 0x1FB, &self->mTarget.mPosition, 1);
    NoiseMake(9, &self->mTarget.mPosition, self->mMap);
    if (self->mLight != 0) {
        fn_7F349FCC(self->mLight);
    }
    if (self->mScript != 0) {
        ScriptCall(self->mScript, NULL);
    }
    self->mTime = 50;
    self->mState = kLampBreaks;
    self->mIsOn = 0;
    self->mSpot.x = lbl_7F47F4D8[self->mNumber].x;
    self->mSpot.y = lbl_7F47F4D8[self->mNumber].y;
    self->mSpot.z = lbl_7F47F4D8[self->mNumber].z;
    self->mObject->mMatrix = old->mMatrix;
    ObjectShow(self->mObject);
    ObjectHide(old);
    ObjectFree(old);
    NewLampBurst(&way, &way, self->mMap);
    way.z += 50.0f;
    way.y += 100.0f;
    NewLampBurst(&way, &way, self->mMap);
    way.z += 100.0f;
    NewLampBurst(&way, &way, self->mMap);
}

static void SearchLampGlassHit(Target* attack, Target* target, void* data) {
    SearchLamp* self = data;

    if (target->mHit & 1) {
        self->mFlags |= 2;
        SearchLampHit(attack, target, self);
    }
}

static s32 SearchLampInit(SearchLamp* self, s32 name, s32 map) {
    s32 number;
    s32 ints[4];

    if ((number = ScriptNumber('l', 0)) != 0) {
        self->mResource = ResourceGet(ResourceId(number, 'l'));
    } else {
        return -1;
    }
    if (ScriptFind('m') != NULL) {
        s32 model = ScriptNextNumber();
        s32 broken = ScriptNextNumber();

        self->mModel = ResourceGet(ResourceId(model, 'k'));
        self->mBroken = ResourceGet(ResourceId(broken, 'k'));
        self->mObject = ObjectNew(self->mModel, 0x11, 0);
        ObjectShow(self->mObject);
    } else {
        return -1;
    }
    if (ScriptFind('n') != NULL) {
        self->x34_ = ScriptNextNumber();
        self->x38_ = ScriptNextNumber();
    }
    if ((number = ScriptNumber('E', 0)) != 0) {
        self->mIsOn = number;
    } else {
        self->mIsOn = 1;
    }
    self->mState = self->mIsOn != 0 ? 0 : 4;
    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), ints);
        IntsToVec4(ints, &self->mObject->mMatrix.mRow[3]);
        self->mObject->mMatrix.mRow[3].w = 1.0f;
    }
    if (ScriptFind('i') != NULL) {
        self->mNumber = ScriptNextNumber();
    } else {
        return -1;
    }
    self->mScript = ScriptNumber('b', 0);
    if (ScriptFind('f') != NULL) {
        self->mLight = ScriptNextNumber();
    } else {
        self->mLight = 0;
    }
    if (ScriptFind('o') != NULL) {
        number = ScriptNextNumber();
        if (self->mObject != NULL) {
            self->mObject->mName = number;
        }
    }
    SearchLampTargets(self, map);
    self->mLife = 1;
    self->mName = name;
    self->mMap = map;
    self->x30_ = 0;
    self->mFlags = 0;
    self->mState = kLampFollows;    /* the game's mistake: 'E' has no effect */
    self->mWay.x = 0.0f;
    self->mWay.y = 0.0f;
    self->mWay.z = 1.0f;
    self->mTime = 200;
    return 0;
}

/* The glass, and the whole of it. */
static s32 SearchLampTargets(SearchLamp* self, s32 map) {
    Target* target;

    {
        Vec4 size;
        Vec4 middle;
        Vec4 offset = { 0.0f, -65.0f, 0.0f, 0.0f };
        Vec4 a = { -150.2f, -135.5f, 332.0f, 0.0f };
        Vec4 b = { 150.2f, 151.8f, 325.0f, 0.0f };

        target = &self->mGlass;
        MatrixApply(&self->mObject->mMatrix, &a, &a);
        MatrixApply(&self->mObject->mMatrix, &b, &b);
        size.x = 0.5f * AbsF(a.x - b.x);
        size.y = 0.5f * AbsF(a.y - b.y);
        size.z = 0.5f * AbsF(a.z - b.z);
        PSVEC4Add(&a, &b, &middle);
        PSVEC4Scale(&middle, &middle, 0.5f);
        middle.x += self->mBroken->mCenter.x;
        middle.y += self->mBroken->mCenter.y;
        middle.z += self->mBroken->mCenter.z;
        PSVEC4Add(&middle, &self->mObject->mMatrix.mRow[3], &middle);
        TargetInit(target, 0x2001001, map, 3, &size, &offset);
        TargetSetDamage(target, &self->mDamage, 1, gState->mLife, 0, 0, &lbl_7F493220);
        TargetSetFunc(target, SearchLampGlassHit, self);
        TargetSetPlace(target, &middle, gCurrentMap);
        TargetAdd(target);
    }
    {
        Vec4 size;
        Vec4 middle;
        Vec4 a;
        Vec4 b;

        target = &self->mTarget;
        {
            Vec4 max = { 0.0f, 0.0f, 0.0f, 0.0f };

            max.x = self->mBroken->mMax.x;
            max.y = self->mBroken->mMax.y;
            max.z = self->mBroken->mMax.z;
            a = max;
        }
        {
            Vec4 min = { 0.0f, 0.0f, 0.0f, 0.0f };

            min.x = self->mBroken->mMin.x;
            min.y = self->mBroken->mMin.y;
            min.z = self->mBroken->mMin.z;
            b = min;
        }
        MatrixApply(&self->mObject->mMatrix, &a, &a);
        MatrixApply(&self->mObject->mMatrix, &b, &b);
        size.x = 0.5f * AbsF(a.x - b.x);
        size.y = 0.5f * AbsF(a.y - b.y);
        size.z = 0.5f * AbsF(a.z - b.z);
        PSVEC4Add(&a, &b, &middle);
        PSVEC4Scale(&middle, &middle, 0.5f);
        middle.x += self->mBroken->mCenter.x;
        middle.y += self->mBroken->mCenter.y;
        middle.z += self->mBroken->mCenter.z;
        PSVEC4Add(&middle, &self->mObject->mMatrix.mRow[3], &middle);
        TargetInit(target, 0x2001001, map, 3, &size, &lbl_7F493220);
        TargetSetDamage(target, &self->mDamage, 1, gState->mLife, 0, 0, &lbl_7F493220);
        TargetSetFunc(target, SearchLampHit, self);
        TargetSetPlace(target, &middle, gCurrentMap);
        TargetAdd(target);
    }
    return 0;
}

void* NewSearchLamp(s32 name, s32 map) {
    SearchLamp* self = ActorNew(6, 0x2000, sizeof(SearchLamp), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SearchLampUpdate, (ActorFunc)SearchLampEnd);
        if (SearchLampInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
