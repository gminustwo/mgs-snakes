#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/Ground.h"
#include "Game/MantisThing.h"
#include "Game/PutMagazine.h"
#include "Runtime/String.h"

/* Magazines (PutMagazine.h) made from the script, and what they do when something hits them. */

extern s32 gAllyIsScene1Or2;        /* 80558EBC  Game/MerylAlly.c */
extern s32 lbl_805577EC;            /* Game/MantisBoss.c  1: he is there */

#define kBulletKinds 0x30310000000LL        /* weapons whose hits are heard on the box around all */
#define kShakingKinds 0x32300020BE0LL       /* those that work by coming near */
#define kDirectKinds 0x800000004801ELL

/* Something went through the box around all magazines. */
static void MagazinesHit(Target* attack, Target* target, void* data) {
    if ((target->mHit & 1) && (attack->mKind & kBulletKinds)) {
        SoundPlaySpaced(0x848, &target->mPosition, 1, 30);
    }
}

static void MagazineTargetHit(Target* attack, Target* target, void* data) {
    Magazine* magazine = data;

    if (gAllyIsScene1Or2 != 0) {
        return;
    }
    if (target->mHit & 1) {
        TargetForget(target);
        if (attack->mKind & kShakingKinds) {
            if (lbl_805577EC != 0) {
                return;
            }
            if (fn_7F33C2D4(&target->mPosition, attack) == NULL) {
                return;
            }
            fn_7F33C404(&target->mPosition, attack);
        } else {
            if (!(attack->mKind & kDirectKinds)) {
                return;
            }
        }
        if (magazine->mIsCounted != 1) {
            magazine->mIsCounted = 1;
            magazine->mOwner->mHitCount++;
        }
        MagazineHit(magazine);
    }
}

void MagazinesMakeSpot(PutMagazines* self) {
    s32 map, zone;

    fn_7F103FE4(&self->mMagazines->mTargets[0].mPosition, &map, &zone);
    SpotInit(&self->mSpot, &self->mMagazines->mTargets[0].mPosition, PlaceMake(map, zone, zone), 1);
    CommonSpotAdd(&self->mSpot);
}

void MagazinesScatterFirst(PutMagazines* self) {
    if (ScriptNumber('B', 0) != 0) {
        MagazinesScatter(self);
    }
}

/* The box around two corners, as a target wants it. */
INLINE void BoxToTarget(Vec4* size, Vec4* offset, Vec* max, Vec* min) {
    Vec4 b;
    Vec4 a;

    a = (Vec4){ max->x, max->y, max->z, 0.0f };
    b = (Vec4){ min->x, min->y, min->z, 0.0f };
    PSVEC4Subtract(&a, &b, size);
    PSVEC4Scale(size, size, 0.5f);
    PSVEC4Add(&a, &b, offset);
    PSVEC4Scale(offset, offset, 0.5f);
}

s32 MagazineMakeTarget(Magazine* magazine, Target* target, TargetDamage* damage, s32 map, s32 flags, Vec* min, Vec* max,
                       const Vec4* at) {
    Vec4 size;
    Vec4 offset;

    TargetEnd(target);
    BoxToTarget(&size, &offset, max, min);
    TargetInit(target, flags | 0x2100001, map, 3, &size, &offset);
    TargetSetDamage(target, damage, 1, gState->mLife, 0, 0, &lbl_7F493220);
    TargetSetFunc(target, MagazineTargetHit, magazine);
    TargetAdd(target);
    if (at != NULL) {
        TargetSetPlace(target, at, gCurrentMap);
    }
    return 0;
}

static s32 MagazinesMakeTarget(PutMagazines* self, Target* target, TargetDamage* damage, Vec4* at, s32 x, s32 z, s32 y, s32 map) {
    Vec4 size;

    size.x = x;
    size.y = y;
    size.z = z;
    size.w = 0.0f;
    TargetInit(target, 0x2101001, map, 3, &size, at);
    TargetSetDamage(target, damage, 1, 1, 0, 0, &lbl_7F493220);
    TargetSetFunc(target, MagazinesHit, self);
    TargetAdd(target);
    return 0;
}

s32 MagazinesFindBoxes(PutMagazines* self) {
    self->mBoxesNumber = ScriptNumber('h', 1);
    if ((self->mBoxes = fn_7F329F4C(self->mBoxesNumber)) != NULL) {
        return 0;
    }
    return Complain("Undefined Hazard ID!! :: NewPutMagazineObject\n");
}

s32 MagazinesMakeDust(PutMagazines* self, s32 map) {
    Instance* second;
    Instance* first;
    s32 i;
    Dust* dust;

    if (self->mDustModel != NULL) {
        if ((self->mDust1 = InstancesNew(self->mDustModel->mLevel->mParts[2].mMeshes, 0x302, kDust / 2, 0, self->mDustModel)) == NULL) {
            return Complain("Can't Make DG_COMDL(May be no memory) :: NewPutMagazineObject\n");
        }
        InstancesShow(self->mDust1);
        self->mDust1->mGroups = (s32)CurrentTexture(map);
        self->mDust1->mFlags |= 0xE000;
        if ((self->mDust2 = InstancesNew(self->mDustModel->mLevel->mParts[3].mMeshes, 0x302, kDust / 2, 0, self->mDustModel)) == NULL) {
            return Complain("Can't Make DG_COMDL(May be no memory) :: NewPutMagazineObject\n");
        }
        InstancesShow(self->mDust2);
        self->mDust2->mGroups = (s32)CurrentTexture(map);
        self->mDust2->mFlags |= 0xE000;
        first = self->mDust1->mInstances;
        second = self->mDust2->mInstances;
        dust = self->mDust;
        for (i = kDust / 2; --i >= 0;) {
            dust->mInstance = second++;
            dust->mSheet.mState = kSheetRests;
            dust++;
            dust->mInstance = first++;
            dust->mSheet.mState = kSheetRests;
            dust++;
        }
    }
    self->mDustNext = kNothingMoves;
    return 0;
}

s32 MagazinesMakePages(PutMagazines* self) {
    s32 i;
    MagazinePage* page = self->mPages;

    for (i = kPages; --i >= 0; page++) {
        page->mTime = -11;
        page->mMorph = NULL;
        page->mObject = NULL;
    }
    self->mPageFlags |= kNothingMoves;
    return 0;
}

s32 MagazinesMake(PutMagazines* self, s32 map) {
    s32 numbers[4];
    Vec4 offset;
    s16 angles[4];
    s32 i;
    Magazine* magazine;
    s32 name;
    s32 x, z, y;
    s32 option;
    Model* model;

    self->mHitFunc = ScriptNumber('C', 0);
    self->mManyFunc = ScriptNumber('e', 0);
    if (ScriptFind('b') == NULL) {
        return Complain("-break option maybe missing :: NewPutMagazineObject\n");
    }
    name = ScriptNextNumber();
    if ((self->mPageModel = ResourceGet(ResourceId(name, 'k'))) == NULL) {
        return Complain("No Page KMS-MODEL<%d> (not in data.cnf) :: NewPutMagazineObject\n", name);
    }
    if ((self->mPageShapes = ResourceGet(ResourceId(name, 'c'))) == NULL) {
        return Complain("No Page CV2-MODEL<%d> (not in data.cnf) :: NewPutMagazineObject\n", name);
    }
    name = ScriptNextNumber();
    if ((self->mDustModel = ResourceGet(ResourceId(name, 'k'))) == NULL) {
        return Complain("No Dust KMS-MODEL<%d> (not in data.cnf) :: NewPutMagazineObject\n", name);
    }
    self->mPageModel->mTurnCount = 1;
    self->mPageModel->mSkeleton = 1;
    if ((self->mCount = ScriptNumber('n', 0)) == 0) {
        return Complain("number must not be Zero(-number option maybe missing) :: NewPutMagazineObject\n");
    }
    if ((magazine = self->mMagazines = GV_AllocMemory(self->mCount * sizeof(Magazine))) == NULL) {
        return Complain("No memory for <work->magazine> :: NewPutMagazineObject\n");
    }
    for (i = self->mCount; --i >= 0; magazine++) {
        magazine->mSheet.mPlace = lbl_7F493220;
        magazine->mSheet.mSpeed = lbl_7F493220;
        magazine->mSheet.mRoll = magazine->mSheet.mYaw = 0;
        magazine->mSheet.mRollSpeed = magazine->mSheet.mYawSpeed = 0;
        magazine->mObject = NULL;
        magazine->mTitle = 0;
        magazine->mHeight = 8.0f * (i % 5);
        magazine->mCopies[0].mMemory[0] = magazine->mCopies[1].mMemory[0] = magazine->mCopies[2].mMemory[0] = NULL;
        magazine->mSheet.mState = kMagazineNew;
        magazine->mWait = 0;
        magazine->mOwner = self;
        magazine->mIsCounted = 0;
        magazine->mOwner->mHitCount = 0;
        memset(magazine->mTargets, 0, sizeof(magazine->mTargets));
    }
    self->mWay.x = 1.0f;
    self->mWay.y = 0.0f;
    self->mWay.z = 0.0f;
    if (ScriptFind('K') != NULL) {
        ScriptInts(ScriptMore(), numbers);
        IntsToVec4(numbers, &self->mWay);
        VecNormalize(&self->mWay, &self->mWay);
    }
    if (ScriptFind('a') != NULL) {
        if (ScriptValue(ScriptMore()) != 0) {
            self->mIsMessy = 1;
        } else {
            self->mIsMessy = 0;
        }
    }
    magazine = self->mMagazines;
    while ((option = ScriptNextOption()) != 0) {
        switch (option) {
        case 'm':
            name = ScriptNextNumber();
            if ((model = ResourceGet(ResourceId(name, 'k'))) == NULL) {
                return Complain("No Magazine KMS-MODEL<%d> (not in data.cnf) :: NewPutMagazineObject\n", name);
            }
            if ((magazine->mObject = ObjectNew(model, 0x11, 0)) == NULL) {
                return Complain("Can't initialize DG_OBJS(Maybe no memory) :: NewPutMagazineObject\n");
            }
            ObjectShow(magazine->mObject);
            ObjectUseTextures(magazine->mObject, map);
            name = ScriptNextNumber();
            if ((magazine->mOpenModel = ResourceGet(ResourceId(name, 'k'))) == NULL) {
                return Complain("No OpenMagazine KMS-MODEL<%d> (not in data.cnf) :: NewPutMagazineObject\n", name);
            }
            break;
        case 'H':
            magazine->mHeight = 33.0f;
            break;
        case 'r':
            ScriptShorts(ScriptMore(), angles);
            magazine->mSheet.mRoll = angles[0];
            magazine->mSheet.mYaw = angles[1];
            break;
        case 'p':
            ScriptInts(ScriptMore(), numbers);
            IntsToVec4(numbers, &magazine->mSheet.mPlace);
            break;
        case 't':
            magazine->mTitle = ScriptNextNumber();
            if (magazine->mTitle < 0 || magazine->mTitle >= 9) {
                magazine->mTitle = 0;
            }
            MagazineMoveTexture(magazine, 0);
            break;
        case 'l':
            MatrixTurnZY(&magazine->mObject->mMatrix, &kIdentity, magazine->mSheet.mRoll, magazine->mSheet.mYaw);
            MatrixMoveBy(&magazine->mObject->mMatrix, &magazine->mSheet.mPlace);
            MagazineMakeTarget(magazine, &magazine->mTargets[0], &magazine->mDamages[0], self->mMap, 0x4000, &magazine->mObject->mModel->mMin,
                               &magazine->mObject->mModel->mMax, &magazine->mSheet.mPlace);
            TargetSetMatrix(&magazine->mTargets[0], &magazine->mObject->mMatrix, gCurrentMap);
            magazine++;
            break;
        case 's':
            break;
        }
    }
    self->mCount |= kNothingMoves;
    if (ScriptFind('s') != NULL) {
        ScriptInts(ScriptMore(), numbers);
        IntsToVec4(numbers, &offset);
        x = ScriptNextNumber();
        z = ScriptNextNumber();
        y = ScriptNextNumber();
        MagazinesMakeTarget(self, &self->mTarget, &self->mDamage, &offset, x, z, y, map);
    }
    return 0;
}
