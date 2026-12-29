#include "Game/Watcher.h"

#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/NameHash.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/CarriedGun.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Gear.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/Situation.h"
#include "Game/Status.h"
#include "Runtime/String.h"

/* Sets up the usual guard: his patrol, his body and gun, what hangs on him, his boxes, and how he was left if Snake was here before.
   Near to the first half of Game/GuardWork.c. */

/* names of models */
enum {
    kModelSnow = 0x26E012,          /* "out_cold" */
    kModelSnow2 = 0xDC0276,         /* "out_cold2" */
    kModelIndoor = 0x23E574,        /* "in_door" */
    kModelGas = 0x112BEC,           /* "in_gus": with a gas mask */
    kModelArmor = 0x914575,         /* "hev_grd" */
    kModelMeryl = 0x1030A2,         /* "mrl_dis": Meryl in a guard's clothes */
    kModelGenome = 0x656E74,
    kGun_191D3 = 0x191D3,
    kGun_38D6E6 = 0x38D6E6,
    kGun_1DA73 = 0x1DA73,
    kGun_1C750 = 0x1C750,
    kGun_6174AD = 0x6174AD
};

enum { kMotions = 393 };

static s32 sMotions[kMotions];

/* The points of a route of a map. */
s32 fn_7F12FCE8(WatcherWay* way, s32 map, s32 number) {
    MapRoutes* routes;
    MapRoute* route;
    MapRoutePoint* point;
    s32 i;

    routes = gMaps->mWays->mRoutes;
    routes += map;
    route = &routes->mRoutes[number];
    way->mCount = route->mCount;
    if (way->mCount <= 0) {
        return -1;
    }
    point = route->mPoints;
    for (i = 0; i < way->mCount; i++) {
        way->mPoints[i].x = point->x;
        way->mPoints[i].y = point->y;
        way->mPoints[i].z = point->z;
        way->mPoints2[i].x = point->mX2;
        way->mPoints2[i].z = point->mY2;        /* y and z are swapped, unlike the next one's */
        way->mPoints2[i].y = point->mZ2;
        way->mCommands[i] = point->mCommand;
        way->x980_[i] = point->x1a_;
        way->mYaws[i] = point->mYaw;
        way->xa80_[i] = point->x1e_;
        way->mMaps[i] = MapBit(point->mMap);
        point++;
    }
    way->mPatrol = number;
    way->mNow = 0;
    return 0;
}

/* The points of a patrol. */
s32 fn_7F12FE0C(WatcherWay* way, s32 number) {
    Patrol* patrol = &gMaps->mWays->mPatrols[number];
    PatrolPoint* point;
    s32 i;

    way->mCount = patrol->mCount;
    if (way->mCount <= 0) {
        return -1;
    }
    point = patrol->mPoints;
    for (i = 0; i < way->mCount; i++) {
        way->mPoints[i].x = point->x;
        way->mPoints[i].y = point->y;
        way->mPoints[i].z = point->z;
        way->mPoints2[i].x = point->mX2;
        way->mPoints2[i].y = point->mY2;
        way->mPoints2[i].z = point->mZ2;
        way->mMaps[i] = MapBit(point->mMap);
        way->mCommands[i] = point->mCommand;
        way->x980_[i] = point->x1a_;
        way->mYaws[i] = point->mYaw;
        way->xa80_[i] = point->x1e_;
        way->xb00_[i] = point->x20_;
        point++;
    }
    way->mPatrol = number;
    way->mNow = 0;
    return 0;
}

static void WatcherPointClear(WatcherPoint* point) {
    point->mAt = lbl_7F493220;
    point->x10_ = -1;
    point->mPlace = -1;
    point->mMap = gCurrentMap;
}

static void WatcherStateClear(WatcherState* state) {
    state->x24_ = lbl_7F493220;
    state->mPlace = -1;
    state->x14_ = -1;
    state->x1c_ = -1;
}

void fn_7F12FFA8(WatcherWay* way, s32 patrol, s32 now) {
    way->xc02_ = 0;
    way->mPatrol = patrol;
    way->mPatrolBefore = patrol;
    fn_7F12FE0C(way, patrol);
    if (now > way->mCount - 1) {
        now = way->mCount - 1;
    }
    way->mNow = now;
}

static void WatcherSetParts(WatcherWork* work, Control* control, WatcherWay* way, WatcherState* state, WatcherActs* acts) {
    work->mControl = control;
    work->mWay = way;
    work->mState = state;
    work->mActs = acts;
    work->x28c_ = 0;
    work->x304_ = 0;
    work->x308_ = 0;
    work->x30c_ = 0;
    work->x314_ = 0;
    work->mAlarm = 0;
    work->x25e_ = 0;
    work->x270_ = 0;
    work->x3ac_ = 0;
}

void fn_7F130040(WatcherLook* look, s32 yaw, s32 width, s32 length, s32 x30, s32 x34) {
    look->mYaw = yaw;
    look->mWidth = width;
    look->mLength = length;
    look->x30_ = x30;
    look->x34_ = x34;
    look->mColor = 1;
}

void fn_7F130060(WatcherThing* thing, Vec4* at, s32* place, s32 r6, s32* map) {
    thing->mAt = at;
    thing->mPlace = place;
    thing->x8_ = r6;
    thing->mMap = map;
    thing->x10_ = 0;
    thing->mSeen = 0;
    thing->x1c_ = 0;
}

void fn_7F130084(WatcherWork* work, Control* control, s32 name) {
    fn_7F022FB4(control, name, 0, 0);
    control->x38_[0] = 750.0f;
    fn_7F023F7C(control, 1200, 450, 500);
    fn_7F023FEC(control);
    fn_7F024034(control);
    fn_7F023FDC(control);
    fn_7F023FCC(control);
    control->x9c_ |= 0x20;
    control->mFlags |= 4;
    control->xb4_ |= 0x2000000;
    fn_7F024060(control, 4);
    work->mControl = control;
    RadarAdd(&work->mRadar, &work->mControl->mPosition, 3, -1);
    fn_7F03C1DC(&work->mRadar, 1000.0f, -800.0f);
    ZoneUserSet(&work->mZoneUser, control, 0, 0, 2);
    ZoneUserAdd(&work->mZoneUser);
}

void fn_7F130190(WatcherWork* work, s32 motions, s32 r5) {
    work->mFiles.mMotions = motions;
    work->mFiles.x14_ = r5;
}

void fn_7F13019C(WatcherWork* work, Body* body, s32 model, Control* control, Lighting* lighting) {
    void* file;

    work->mLighting = lighting;
    work->mFiles.mModel = model;
    fn_7F04272C(body, model, 0x1000122);
    switch (model) {
    case kModelIndoor:
    case kModelSnow:
        BodyNothing(body, model, 0x10);
        break;
    }
    fn_7F042B20(body, lighting);
    if (model == kModelGas) {
        work->mFiles.mMotions = NameHash("ingus_09a");
        fn_7F042C2C(body, 3, NameHash("ingus_09a"), 0x20000);
    } else {
        work->mFiles.mMotions = NameHash("gbs");
        fn_7F042C2C(body, 3, NameHash("gbs"), 0x20000);
    }
    fn_7F042B6C(body, &control->mStep);
    fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
    fn_7F042C94(body, 1, 0, 0, 0, 0);
    fn_7F042C94(body, 2, 0, 0, 0, 0);
    fn_7F023E5C(control, body);
    if (work->x330_ & 1) {
        ActorLink(work->mActor, fn_7F2D02B8(body->mObject, 0));
        work->x32c_ |= 0x10;
        work->x32c_ |= 0x1000;
    }
    if (!(work->x32c_ & 0x10)) {
        ActorLink(work->mActor, work->x7c_ = NewShadow(&body->mObject->mParts[16].mMatrix, &body->mObject->mParts[20].mMatrix, control,
                                                         lighting, &work->mHasLaser));
    }
    work->mFace.mStars = 0;
    if (!(work->x32c_ & 0x400)) {
        work->mFace.mStars = 1;
        switch (model) {
        case kModelIndoor:
            if (work->x330_ & 1) {
                ActorLink(work->mActor, fn_7F3828F4(body, &work->mFace.mStars, 11));
            } else {
                ActorLink(work->mActor, fn_7F3828F4(body, &work->mFace.mStars, 4));
            }
            break;
        case kModelSnow:
        case kModelSnow2:
            ActorLink(work->mActor, fn_7F3828F4(body, &work->mFace.mStars, 2));
            break;
        case kModelGas:
            ActorLink(work->mActor, fn_7F3828F4(body, &work->mFace.mStars, 5));
            break;
        case kModelArmor:
            ActorLink(work->mActor, fn_7F3828F4(body, &work->mFace.mStars, 12));
            break;
        case kModelMeryl:
            break;
        default:
            ActorLink(work->mActor, fn_7F3828F4(body, &work->mFace.mStars, 0));
            break;
        }
    }
    work->mFace.xb8_ = work->mFace.xbc_ = 0;
    work->x378_ = 0;
    work->x37c_ = NULL;
    work->mFace.xd0_ = 0;
    if (work->x32c_ & 0x200000) {
        if (lbl_80571100 & 2) {
            ActorLink(work->mActor, fn_7F176E10(body, &gSnakePosition, &work->mFace.xd0_, 0));
        } else {
            ActorLink(work->mActor, fn_7F176E10(body, &gSnakePosition, &work->mFace.xd0_, 1));
        }
    }
    file = NULL;
    switch ((s32)body->mObject->mModel->mResource) {
    case kModelSnow:
        file = ResourceGet(ResourceId(NameHash("out_cold_sh"), 'k'));
        break;
    case kModelSnow2:
        file = ResourceGet(ResourceId(NameHash("out_cold2_sh"), 'k'));
        break;
    }
    if (file != NULL) {
        work->mShadow = ObjectNew(file, 0x20, 0);
        ObjectSetShadow(body->mObject, work->mShadow);
        if (body->mObject->mShadow != work->mShadow) {
            ObjectFree(work->mShadow);
            work->mShadow = NULL;
        }
    } else {
        work->mShadow = NULL;
    }
}

void fn_7F130EC8(WatcherWork* work, Body* body, Body* magazine, s32 name) {
    work->mFiles.mMagazine = name;
    work->mMagazine = magazine;
    if (magazine == NULL) {
        work->mFace.mHasMagazine = 0;
    } else {
        work->mFace.mHasMagazine = 1;
        WeaponActionInit(&work->mFace.mMagazineAction, magazine, body, 6, 0x2F, name);
        ObjectAttach(body->mObject, magazine->mObject);
    }
}

void* fn_7F131130(void* owner, Body* body) {
    return NULL;
}

static void WatcherPose(WatcherWork* work) {
    fn_7F04291C(work->mActs->mBody);
    work->mControl->mHeight = work->mActs->mBody->mHeight;
    fn_7F023170(work->mControl);
    fn_7F0429C4(work->mActs->mBody);
    if (work->mActs->mBody->mShadow != NULL) {
        LightsAt(&work->mControl->mPosition, work->mLighting, (LightSources*)&work->mActs->mBody->mShadow->x5c_[4]);
    } else {
        LightsAt(&work->mControl->mPosition, work->mLighting, &work->mActs->mBody->mObject->mLights);
    }
}

void fn_7F1311D0(WatcherWork* work) {
    WatcherPose(work);
    GunPlace(work->mActs->mBody, work->mGun, work->mGunFlags, work->mFiles.mGun);
}

void fn_7F131214(WatcherWork* work, Body* body, Body* gun, s32 model, s32 r7) {
    work->mFiles.mGun = model;
    work->mGun = gun;
    work->mFace.xa8_ = 1;
    work->mFace.xac_ = 1;
    work->mFace.mHasMagazine = 0;
    work->mFace.xdc_ = &work->x28c_;
    work->mGunFlags |= 1;
    work->mGunFlags |= 4;
    if (work->x32c_ & 0x200) {
        work->mGunFlags |= 0x40;
    }
    ActorLink(work->mActor, NewCarriedGun(body, gun, model, &work->mGunFlags, &work->mFace.mGunAction, (work->x3b4_ & 1) != 0));
    work->mGunFlags &= ~4;
    work->mGunFlags &= ~0x40;
    switch (work->mFiles.mModel) {
    case kModelSnow:
    case kModelSnow2:
    case kModelIndoor:
    case kModelGas:
    case kModelArmor:
    case kModelMeryl:
        fn_7F13089C(work->mActor, body, gun, work->mLighting, work->mFiles.mModel);
        break;
    default:
        fn_7F13062C(work->mActor, body, gun, work->mLighting);
        break;
    }
    switch (model) {
    case 0x190AB:
        break;
    case kGun_191D3:
        ActorLink(work->mActor, fn_7F207F3C(&gun->mObject->mMatrix, &work->mHasLamp, 1, &work->mControl->mMap));
        if (!(work->x330_ & 1)) {
            ActorLink(work->mActor, fn_7F275D10(&work->mFace.xa8_, body, gun, 0));
        }
        break;
    case kGun_38D6E6:
        ActorLink(work->mActor, fn_7F207F3C(&gun->mObject->mMatrix, &work->mHasLamp, 1, &work->mControl->mMap));
        ActorLink(work->mActor, fn_7F275D10(&work->mFace.xa8_, body, gun, 12));
        break;
    case kGun_1DA73:
        ActorLink(work->mActor, fn_7F207F3C(&gun->mObject->mMatrix, &work->mHasLamp, 7, &work->mControl->mMap));
        ActorLink(work->mActor, fn_7F275D10(&work->mFace.xa8_, body, gun, 11));
        break;
    case kGun_1C750:
        ActorLink(work->mActor, fn_7F275D10(&work->mFace.xa8_, body, gun, 3));
        break;
    case kGun_6174AD:
        ActorLink(work->mActor, fn_7F207F3C(&gun->mObject->mMatrix, &work->mHasLamp, 6, &work->mControl->mMap));
        ActorLink(work->mActor, fn_7F275D10(&work->mFace.xa8_, body, gun, 1));
        break;
    case 0xEB0B98:
        break;
    }
    if (work->x32c_ & 2) {
        work->mHasLamp = 1;
    } else {
        work->mHasLamp = 0;
    }
    switch (work->mFiles.mModel) {
    case kModelIndoor:
    case kModelMeryl:
    case kModelSnow:
        ActorLink(work->mActor, fn_7F176630(body, NameHash("rad"), &work->mFace.xac_, r7));
        break;
    case kModelGas:
    case kModelGenome:
        break;
    }
    work->mFace.mGoggles = 0;
    if (work->x32c_ & 0xA0) {
        ActorLink(work->mActor, NewHolster(body, NameHash("gbs_nvg2"), NameHash("gbs_nvg1"), &work->mFace.mGoggles));
        work->mFace.mGoggles = work->x32c_ & 0x20 ? 1 : 2;
    }
    if (work->x32c_ & 4) {
        ActorLink(work->mActor, fn_7F206130(body->mObject));
    }
    if (work->x32c_ & 8) {
        work->mFace.xcc_ = 1;
        ActorLink(work->mActor, fn_7F1F642C(body, work->mControl, &work->mFace.xcc_));
    }
    switch (work->mFiles.mModel) {
    case kModelSnow:
        work->mGear = ArcticGear(work->mActor, body);
        break;
    case kModelGas:
    case kModelGenome:
        HazmatGear(work->mActor, body);
        break;
    case kModelArmor:
        ArmorGear(work->mActor, body);
        break;
    case kModelIndoor:
        fn_7F130FA0(work->mActor, body);
        break;
    case kModelMeryl:
        fn_7F131004(work->mActor, body);
        break;
    case kModelSnow2:
        break;
    }
    work->mShots = fn_7F132E24(model);
}

void fn_7F1317C0(WatcherWork* work, WatcherActs* acts, Control* control, Body* body, s32 life, s32 faint, s32 wake, s32* motions) {
    char* text;
    s32 i;
    s32 which;
    char* block;

    fn_7F1157F0(acts, control, body);
    acts->mWorkFlags1 = &work->x32c_;
    acts->mWorkFlags2 = &work->x330_;
    acts->mWorkFlags0 = &work->x320_;
    acts->mFiles = &work->mFiles;
    acts->mFace = &work->mFace;
    acts->mLighting = work->mLighting;
    fn_7F115910(&acts->mHits, life, faint, wake);
    if (motions == NULL) {
        for (i = 0; i < kMotions; i++) {
            sMotions[i] = i;
        }
        fn_7F115994(acts, 0, sMotions);
    } else {
        fn_7F115994(acts, 0, motions);
    }
    fn_7F11599C(acts, fn_7F1263C4);
    acts->mNumbers[0] = 0;
    fn_7F042C94(acts->mBody, 0, acts->mMotionList[0], 0, 0xFFFFFF, 0);
    if (!(work->x32c_ & 0x200) && !(work->x330_ & 0x20)) {
        acts->mScars = fn_7F2D8CF0(body->mObject, work->mFiles.mModel);
    }
    acts->mShake = fn_7F2D2410(control, body);
    acts->x131c_ = 0;
    if (!(work->x32c_ & 0x200)) {
        if (ScriptFind('q') != NULL) {
            fn_7F14AFB0(&acts->mPocket, control->mName);
        } else {
            acts->mPocket.mCount = acts->mPocket.mMost = 0;
        }
    }
    if (!(work->x32c_ & 0x200)) {
        if (ScriptFind('a') != NULL) {
            fn_7F14AFB0(&acts->mPocket2, control->mName);
        } else {
            acts->mPocket2.mCount = acts->mPocket2.mMost = 0;
        }
    }
    work->mFace.mTagIsShown = 0;
    work->x164_ = NULL;
    if (!(work->x32c_ & 0x200)) {
        if (ScriptFind('j') != NULL) {
            which = 0;
            switch (gState->mDifficulty) {
            case 10:
                break;
            case 20:
                which = 1;
                break;
            case 30:
                which = 2;
                break;
            case 40:
                which = 3;
                break;
            case 50:
                which = 4;
                break;
            }
            ScriptMore();
            acts->mTagPocket.mScripts[0] = ScriptNextNumber();
            block = ScriptNextBlock();
            for (i = 0; i < which; i++) {
                block = ScriptNextBlock();
            }
            ScriptGoOnAt(block);
            acts->mTag = ScriptNextNumber();
            acts->mTagPocket.mName = ScriptNextString();
            text = ScriptNextString();
            ScriptNextNumber();
            acts->mTagPocket.mChances[0] = 100;
            acts->mTagPocket.mMost = 1;
            acts->mTagPocket.mCount = 0;
            if (fn_7F37CE50(acts->mTag)) {
                acts->mTagPocket.mCount = 1;
            } else {
                ActorLink(work->mActor, fn_7F17D79C(body, &work->mFace.mTagIsShown));
                ActorLink(work->mActor, fn_7F2136D0(body, 0x938048, &lbl_7F493220, &work->mFace.mTagIsShown));
            }
            strcmp(text, "0");
        } else {
            acts->mTag = -1;
            acts->mTagPocket.mMost = 0;
            acts->mTagPocket.mCount = 0;
        }
    }
    if (!(work->x32c_ & 0x2000)) {
        ActorLink(work->mActor, acts->mMarks = fn_7F22DD68(&body->mObject->mParts[12], &acts->mTarget, control));
    }
}

s32 fn_7F131B48(WatcherWork* work, Control* control, WatcherWay* way, WatcherState* state, WatcherActs* acts, s32 patrol, s32 now) {
    s32 i;

    if (work->x330_ & 4) {
        fn_7F115900(acts, 0x800000);
    }
    if (work->x330_ & 8) {
        fn_7F115900(acts, 0x1000000);
    }
    if (work->x330_ & 0x10) {
        fn_7F115900(acts, 0x2000000);
    }
    fn_7F12FFA8(way, patrol, 0);
    WatcherStateClear(state);
    WatcherPointClear(&work->mGoal);
    WatcherSetParts(work, control, way, state, acts);
    control->mPosition = way->mPoints[now];
    way->mNow = now;
    work->mLookYaw = control->mRotation.y = control->mTurn.y = way->mYaws[now];
    work->mLookLengthMost = 15000;
    fn_7F023FB4(control, 750.0f, 100.0f + control->mPosition.y);
    fn_7F023EA8(control);
    if (work->mActs->mTraits & 0x4000) {
        fn_7F024060(control, control->mMode | 0x20);
    }
    if (work->x32c_ & 0x8000) {
        work->mActs->mTraits |= 0x400;
    }
    work->mStart = control->mPosition;
    work->mStartMap = control->mMap;
    fn_7F12D9E0(&work->mGoal, &control->mPosition, control->mMap);
    fn_7F1025F8(control->mMap, &control->mPosition, -1);
    for (i = 0; i < 4; i++) {
        work->mPlaces[i] = control->mPlace;
    }
    work->mFiles.x18_[0] = work->x130_;
    work->mFiles.x18_[1] = work->x132_;
    work->mFiles.x18_[2] = work->mNumber;
    work->mFiles.x18_[3] = work->x26c_;
    work->mFiles.x20_ = work->x138_;
    work->mFiles.mName = work->mControl->mName;
    if (work->mActs->mTraits & 0x1800000) {
        fn_7F022078();
    }
    work->mBreath = NULL;
    return 0;
}

/* Puts him where he was when Snake left. */
void fn_7F131D74(WatcherWork* work) {
    WatcherRecord* record = fn_7F14AED8(gStageNow, work->mControl->mName);
    WatcherActs* acts;
    Vec4 at;

    if (record == NULL) {
        return;
    }
    acts = work->mActs;
    acts->mLife = record->mLife;
    acts->mFaint = record->mFaint;
    acts->mPocket.mCount = record->mPockets & 0xF;
    acts->mPocket2.mCount = record->mPockets >> 4 & 0xF;
    if (record->mState == 0) {
        if (acts->mLife <= 0) {
            acts->mLife = 10;
        }
        if (acts->mFaint <= 0) {
            acts->mFaint = 1;
        }
        return;
    }
    at.x = record->x;
    at.y = record->y;
    at.z = record->z;
    acts->mControl->mHeight = 0.0f;
    fn_7F024198(work->mControl, &at, record->mMap);
    work->mControl->mRotation.y = work->mControl->mTurn.y = record->mYaw;
    acts->mControl->mTurn.x = fn_7F173600(&acts->mControl->mPosition, &acts->mControl->mRotation, acts->mControl->mMap, 15,
                                          acts->mControl->xb4_, 1000.0f);
    acts->mControl->mRotation.x = acts->mControl->mTurn.x;
    acts->mControl->mFlags |= 0x80;
    switch (record->mState) {
    case 4:
    default:
        break;
    case 1:
    case 2:
        fn_7F163064(work->mActs, record->mState, record->mSleepTime, record->mLies);
        fn_7F163D8C(work);
        break;
    case 3:
        fn_7F163064(work->mActs, record->mState, record->mSleepTime, record->mLies);
        fn_7F163ED4(work);
        fn_7F1252E8(work);
        work->x13c_ = work->x138_;
        work->x138_ = work->mFiles.x20_ = fn_7F17036C();
        break;
    }
    work->mActs->mBody->mHeight = MotionStartHeight(work->mActs->mBody->mMotion, work->mActs->mNumbers[0]);
    fn_7F04291C(work->mActs->mBody);
    work->mGunFlags |= 4;
}

/* His boxes' function: he is hurt. */
void fn_7F131F58(Target* attack, Target* target, void* data) {
    WatcherWork* work = data;

    if (target->mHit & 1 && attack->mFlags & 1) {
        target->mDamage->x00_ = lbl_7F493220;
        TargetHurt(attack, target);
        work->mActs->mHitFrom = attack->mPosition;
    }
}

/* The same for one whom some weapons can't hurt (a guess). */
void fn_7F13200C(Target* attack, Target* target, void* data) {
    WatcherWork* work = data;

    if (target->mHit & 1 && attack->mFlags & 1) {
        if (target->mKind & 0x800 || target->mKind & 0x400000000000ULL) {
            if (lbl_80571100 & 0x100 && gGameStatus & 0x78000040) {
                TargetForget(target);
            }
        } else {
            target->mDamage->x00_ = lbl_7F493220;
            TargetHurt(attack, target);
            work->mActs->mHitFrom = attack->mPosition;
        }
    }
}

/* He was touched. */
void fn_7F132138(Target* attack, Target* target, void* data) {
    if (target->mHit & 0x80 && attack->mFlags & 0x80) {
        target->x80_ = attack->mPosition;
    }
}

s32 fn_7F132190(WatcherWork* work, Control* control, Body* body, WatcherActs* acts) {
    WatcherHits* hits = &acts->mHits;
    Target* target = &hits->mTarget;
    Target* touch;
    Target* targets1;
    Target* targets2;
    Target* targets3;
    Target* target4;
    TargetDamage* damage1;
    TargetDamage* damage2;
    TargetDamage* damage3;
    TargetDamage* damage4;
    s32 i;
    Vec4 size;
    Vec4 offset;

    targets1 = hits->mTargets1;
    damage1 = hits->mDamage1;
    targets2 = hits->mTargets2;
    damage2 = hits->mDamage2;
    targets3 = hits->mTargets3;
    damage3 = hits->mDamage3;
    target4 = hits->mTargets4;
    damage4 = hits->mDamage4;
    size = gWatcherSizes[0];
    TargetInit(target, 0x2000010, 1, 2, &size, &lbl_7F493220);
    TargetSetKind(target, 0);
    TargetSetDamage(target, &hits->mDamage, 1, 5, 3, 3, &lbl_7F493220);
    if (work->x32c_ & 0x40000) {
        target->mFlags &= ~2;
    } else {
        TargetSetTouch(target, &hits->mTouch, (s32)control, (s32)body);
    }
    TargetAdd(target);
    for (i = 0; i < 3; i++) {
        switch (i) {
        case 0:
            size.x = 15.0f;
            size.y = 50.0f;
            size.z = 15.0f;
            offset.x = -120.0f;
            offset.y = -15.0f;
            offset.z = -100.0f;
            break;
        case 1:
            size.x = 50.0f;
            size.y = 40.0f;
            size.z = 60.0f;
            offset.x = 0.0f;
            offset.y = 190.0f;
            offset.z = 80.0f;
            break;
        case 2:
            size.x = 50.0f;
            size.y = 40.0f;
            size.z = 50.0f;
            offset.x = 0.0f;
            offset.y = 80.0f;
            offset.z = -80.0f;
            break;
        }
        TargetInit(targets1, 0x2004011, 1, 2, &size, &offset);
        TargetSetKind(targets1, 0);
        TargetSetDamage(targets1, damage1, 1, 5, 3, 3, &lbl_7F493220);
        TargetSetFunc(targets1, fn_7F131F58, work);
        targets1->mFlags |= kTargetOff;
        targets1++;
        damage1++;
    }
    TargetAddParts(target, hits->mTargets1, 3, 0);
    for (i = 0; i < 3; i++) {
        switch (i) {
        case 0:
            size.x = size.z = 96.0f;
            size.y = 130.0f;
            offset.x = offset.z = 0.0f;
            offset.y = 30.0f;
            break;
        case 1:
            size.x = 50.0f;
            size.z = 165.0f;
            size.y = 65.0f;
            offset.x = 100.0f;
            offset.z = 0.0f;
            offset.y = 100.0f;
            break;
        case 2:
            size.x = 100.0f;
            size.z = 150.0f;
            size.y = 65.0f;
            offset.x = offset.z = 0.0f;
            offset.y = -150.0f;
            break;
        }
        TargetInit(targets2, 0x2004011, 1, 2, &size, &offset);
        TargetSetKind(targets2, 0);
        TargetSetDamage(targets2, damage2, 1, 5, 3, 3, &lbl_7F493220);
        TargetSetFunc(targets2, fn_7F131F58, work);
        targets2++;
        damage2++;
    }
    TargetAddParts(target, hits->mTargets2, 3, 1);
    for (i = 0; i < 8; i++) {
        switch (i) {
        case 0:
        case 1:
        case 2:
        case 3:
            size.x = size.z = 75.0f;
            size.y = 150.0f;
            offset.x = offset.z = 0.0f;
            offset.y = -130.0f;
            break;
        case 4:
        case 6:
            size.x = 85.0f;
            size.z = 120.0f;
            size.y = 200.0f;
            offset.x = offset.z = -10.0f;
            offset.y = -200.0f;
            break;
        case 5:
        case 7:
            size.x = 85.0f;
            size.z = 120.0f;
            size.y = 250.0f;
            offset.x = offset.z = -20.0f;
            offset.y = -250.0f;
            break;
        }
        TargetInit(targets3, 0x2004011, 1, 2, &size, &offset);
        TargetSetKind(targets3, 0);
        TargetSetDamage(targets3, damage3, 1, 5, 3, 3, &lbl_7F493220);
        TargetSetFunc(targets3, fn_7F131F58, work);
        targets3++;
        damage3++;
    }
    TargetAddParts(target, hits->mTargets3, 8, 2);
    for (i = 0; i < 1; i++) {
        size.z = size.x = 200.0f;
        size.y = 300.0f;
        offset.y = offset.x = offset.z = 0.0f;
        TargetInit(target4, 0x2004011, 1, 2, &size, &offset);
        TargetSetKind(target4, 0);
        TargetSetDamage(target4, damage4, 1, 5, 3, 3, &lbl_7F493220);
        TargetSetFunc(target4, fn_7F131F58, work);
        target4++;
        damage4++;
    }
    TargetAddParts(target, hits->mTargets4, 1, 3);
    size = gWatcherSizes[6];
    touch = &hits->mTouchBox;
    TargetInit(touch, 0x2000080, 1, 2, &size, &lbl_7F493220);
    TargetSetKind(touch, 0);
    TargetSetFunc(touch, fn_7F132138, work);
    TargetAdd(touch);
    if (work->x330_ & 0x400) {
        touch->mName = 0xB04ED9;
    }
    AimTargetSet(&work->mAim, &body->mObject->mParts[2].mMatrix, body, &control->mMap, control, 2);
    AimTargetSetTarget(&work->mAim, target);
    AimTargetAdd(&work->mAim);
    return 0;
}
