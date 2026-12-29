#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Memory.h"
#include "Engine/NameHash.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/Bottles.h"
#include "Game/Ground.h"
#include "Game/PutTools.h"

/* Bottles made from the script: their models, slices, targets, what they stand on, and the splinters for all of them. */

typedef struct BottleKind {
    Model* mWhole;                  /* 0x00 */
    Model* mBroken;                 /* 0x04 */
    char* mWholeName;               /* 0x08  not looked at any more */
    char* mBrokenName;              /* 0x0C */
    s32 mColor;                     /* 0x10  its splinters' (a guess) */
    s32 mSound;                     /* 0x14 */
} BottleKind;
CHECK_SIZEOF(BottleKind, 0x18);

enum { kBottleKinds = 8 };

static BottleKind sBottleKinds[kBottleKinds] = {
    {NULL, NULL, "btl_01", "btl_01brk", 0x271313, 0x204}, {NULL, NULL, "btl_02", "btl_02brk", 0x320303, 0x204},
    {NULL, NULL, "btl_03", "btl_03brk", 0x000F0A, 0x204}, {NULL, NULL, "btl_04", "btl_04brk", 0x0F0F1F, 0x204},
    {NULL, NULL, "btl_05", "btl_05brk", 0x060503, 0x204}, {NULL, NULL, "btl_06", "btl_06brk", 0x031003, 0x204},
    {NULL, NULL, "btl_07", "btl_07brk", 0x1A0413, 0x204}, {NULL, NULL, "gls_03", "gls_03brk", 0x070707, 0x205},
};

void BottlesMakeSpot(Bottles* self) {
    s32 map, zone;

    fn_7F103FE4(&self->mBottles->mPosition, &map, &zone);
    SpotInit(&self->mSpot, &self->mBottles->mPosition, PlaceMake(map, zone, zone), 1);
    CommonSpotAdd(&self->mSpot);
}

s32 BottlesMakeSplinters(Bottles* self, s32 map) {
    s32 count;
    Model* model = ResourceGet(ResourceId(NameHash("btl_piece"), 'k'));
    Instance* inside;
    Instance* outside;
    BottleSplinter* splinter;

    if (model == NULL) {
        return Complain("Cannot find Model (Not in data.cnf) :: NewPutBottleObject\n");
    }
    if ((self->mSplinterInstances = InstancesNew(model->mLevel->mParts[0].mMeshes, 2, kBottleSplinters / 2, 0, model)) == NULL) {
        return Complain("Can't make DG_COMDL (Maybe no memory) :: NewPutBottleObject\n");
    }
    InstancesShow(self->mSplinterInstances);
    self->mSplinterInstances->mGroups = (s32)CurrentTexture(map);
    if ((self->mSplinterInsides = InstancesNew(model->mLevel->mParts[1].mMeshes, 2, kBottleSplinters / 2, 0, model)) == NULL) {
        return Complain("Can't make DG_COMDL (Maybe no memory) :: NewPutBottleObject\n");
    }
    InstancesShow(self->mSplinterInsides);
    self->mSplinterInsides->mGroups = (s32)CurrentTexture(map);
    self->mSplinterInsides->mFlags |= 0xE000;
    self->mSplinterInstances->mFlags |= 0xE000;
    inside = self->mSplinterInsides->mInstances;
    outside = self->mSplinterInstances->mInstances;
    splinter = self->mSplinters;
    count = kBottleSplinters / 2;
    while (--count >= 0) {
        splinter->mInstance = inside;
        splinter->mMoves = 0;
        inside->mMatrix = kIdentity;
        inside->r = inside->g = inside->b = 0x80;
        inside->mAlpha = 0;
        splinter++;
        splinter->mInstance = outside;
        splinter->mMoves = 0;
        outside->mMatrix = kIdentity;
        outside->r = outside->g = outside->b = 0x80;
        outside->mAlpha = 0;
        splinter++;
        inside++;
        outside++;
    }
    self->mNextSplinter = 0;
    return 0;
}

static void AddTo(Vec4* to, const Vec* a, const Vec* b) {
    to->x = a->x + b->x;
    to->y = a->y + b->y;
    to->z = a->z + b->z;
}

/* The bottle's target and one for each slice, in one block of memory with the slices. */
static s32 BottleMakeSlices(Bottle* bottle, Model* model, s32 map) {
    u32 number = model->mTurnCount / 2;
    s32 count = number;
    ModelPart* part = &model->mLevel->mParts[number];
    Vec4 size, middle;
    Target* target;
    TargetDamage* damage;
    BottleSlice* slice;

    target = GV_AllocMemory((number + 1) * (sizeof(Target) + sizeof(TargetDamage)) + count * sizeof(BottleSlice));
    if (target == NULL) {
        return -1;
    }
    bottle->mTargets = target;
    damage = (TargetDamage*)(target + count + 1);
    bottle->mDamages = damage;
    slice = (BottleSlice*)(&damage[count] + 1);
    bottle->mSlices = slice;
    bottle->mSpeed = lbl_7F493220;
    bottle->mSpin = gNoAngles;
    bottle->mAct = NULL;
    size.x = 800.0f;
    size.y = 300.0f;
    size.z = 800.0f;
    AddTo(&middle, &model->mMax, &model->mMin);
    PSVEC4Scale(&middle, &middle, 0.5f);
    TargetInit(target, 0x2060001, map, 3, &size, &middle);
    TargetSetDamage(target, damage++, 1, gState->mLife, 0, 0, &lbl_7F493220);
    TargetSetFunc(target, BottleTargetHit, &slice[(u32)Random() % (u32)count]);
    TargetAddParts(target, target + 1, count, 0);
    TargetSetPlace(target, &bottle->mPosition, gCurrentMap);
    TargetAdd(target++);
    while (--count >= 0) {
        VecBetween(&size, (Vec4*)&part->mMax, (Vec4*)&part->mMin);       /* it reads only x, y, z */
        PSVEC4Scale(&size, &size, 0.5f);
        AddTo(&middle, &part->mMax, &part->mMin);
        PSVEC4Scale(&middle, &middle, 0.5f);
        TargetInit(target, 0x2034001, map, 3, &size, &middle);
        TargetSetDamage(target, damage, 1, gState->mLife, 0, 0, &lbl_7F493220);
        TargetSetFunc(target, BottleTargetHit, slice);
        TargetSetPlace(target, &bottle->mPosition, gCurrentMap);
        slice->mBottle = bottle;
        slice->mTarget = target;
        part++;
        damage++;
        target++;
        slice++;
    }
    return 0;
}

/* A box around the model that is always in the picture. */
#define MODEL_ALWAYS_SEEN(model)    \
    (model)->mMin.x = -5000.0f;     \
    (model)->mMin.y = -5000.0f;     \
    (model)->mMin.z = -5000.0f;     \
    (model)->mMax.x = 5000.0f;      \
    (model)->mMax.y = 5000.0f;      \
    (model)->mMax.z = 5000.0f

/* The names aren't used, so it finds nothing. */
void BottlesFindModels(void) {
    s32 count;
    BottleKind* kind = sBottleKinds;

    for (count = kBottleKinds; --count >= 0; kind++) {
        kind->mWhole = ResourceGet(ResourceId(0, 'k'));
        kind->mBroken = ResourceGet(ResourceId(0, 'k'));
        if (kind->mBroken != NULL) {
            MODEL_ALWAYS_SEEN(kind->mBroken);
        }
    }
}

s32 BottleUseModel(Bottle* bottle, s32 map, Model* model, s32 flags) {
    Object* old = bottle->mObject;
    s32 count;
    ObjectPart* part;
    ObjectPart* inside;
    s32 hasSlices = flags & kObjectPosed;
    BottleSlice* slice;

    if (hasSlices) {
        MODEL_ALWAYS_SEEN(model);
    }
    if ((bottle->mObject = ObjectNew(model, flags, 0)) == NULL) {
        return Complain("Can't make DG_OBJS (Maybe no memory) :: NewPutBottleObject\n");
    }
    ObjectUseTextures(bottle->mObject, map);
    MatrixTurnXZY(&bottle->mObject->mMatrix, &kIdentity, &bottle->mRotation);
    MatrixMove(&bottle->mObject->mMatrix, (Vec*)&bottle->mPosition);
    if (hasSlices) {
        inside = bottle->mObject->mParts;
        slice = bottle->mSlices;
        part = &bottle->mObject->mParts[model->mTurnCount / 2];
        for (count = bottle->mObject->mPartCount / 2; --count >= 0;) {
            (slice->mPart = part)->mMatrix = bottle->mObject->mMatrix;
            part++;
            slice->mPosition = bottle->mPosition;
            slice->mSpeed = lbl_7F493220;
            slice->mRotation = bottle->mRotation;
            slice->mSpin = gNoAngles;
            slice->mInside = inside;
            slice++;
            inside++;
        }
    }
    ObjectSetLighting(bottle->mObject, &bottle->mLighting);
    LightsAt((Vec4*)&bottle->mObject->mMatrix.mRow[3], &bottle->mLighting, &bottle->mObject->mLights);
    ObjectShow(bottle->mObject);
    if (old != NULL) {
        ObjectHide(old);
        ObjectFree(old);
    }
    return 0;
}

/* two corners into a middle and a size */
#define READ_BOX(kind)                                      \
    ScriptNextVector(at);                                   \
    IntsToVec4(at, &barrier->mMiddle);                      \
    ScriptNextVector(at);                                   \
    IntsToVec4(at, &barrier->mSize);                        \
    PSVEC4Subtract(&barrier->mSize, &barrier->mMiddle, &size);     \
    PSVEC4Scale(&size, &size, 0.5f);                        \
    PSVEC4Add(&barrier->mSize, &barrier->mMiddle, &middle); \
    PSVEC4Scale(&middle, &barrier->mMiddle, 0.5f);          \
    barrier->mSize.x = AbsF(size.x);                        \
    barrier->mSize.y = AbsF(size.y);                        \
    barrier->mSize.z = AbsF(size.z);                        \
    barrier->mMiddle.w = (kind)

s32 BottlesReadBarriers(Bottles* self, s32 map) {
    s32 at[4];
    Vec4 size, middle;
    BottleBarrier* barrier;
    char* option;
    s32 count;

    self->mBoxesNumber = ScriptNumber('h', 1);
    self->mBoxes = fn_7F329F4C(self->mBoxesNumber);
    count = ScriptNumber('s', 0);
    barrier = self->mBarriers = GV_AllocMemory((count + 1) * sizeof(Vec4));
    if (count != 0) {
        while ((option = ScriptMore()) != NULL) {
            switch (ScriptValue(option)) {
            case 0:
                barrier->mMiddle.w = ScriptNextNumber();
                barrier->mMiddle.x = ScriptNextNumber();
                barrier->mMiddle.y = ScriptNextNumber();
                barrier->mMiddle.z = ScriptNextNumber();
                barrier = (BottleBarrier*)&barrier->mSize;
                break;
            case 1:
                READ_BOX(-1.0f);
                barrier++;
                break;
            case 2:
                READ_BOX(-2.0f);
                barrier->mSize.w = ScriptNextNumber();
                barrier++;
                break;
            }
        }
    }
    barrier->mMiddle.w = -255.0f;
    return 0;
}

s32 BottlesMake(Bottles* self, s32 map) {
    s32 at[4];
    Bottle* bottle;
    char* option;
    s32 name;

    if ((self->mCount = ScriptNumber('n', 0)) == 0) {
        return Complain("No number of bottles (-n option missing) :: NewPutBottleObject\n");
    }
    if ((self->mBottles = GV_AllocMemory(self->mCount * sizeof(Bottle))) == NULL) {
        return Complain("Cannot allocate memory for <work->bottle> :: NewPutBottleObject\n");
    }
    if (ScriptFind('p') == NULL) {
        return Complain("No Position (-p option missing) :: NewPutBottleObject\n");
    }
    bottle = self->mBottles;
    while ((option = ScriptMore()) != NULL) {
        ScriptShorts(option, &bottle->mRotation.x);
        ScriptInts(ScriptMore(), at);
        bottle->mColor = ScriptNextNumber();
        bottle->mObject = NULL;
        IntsToVec4(at, &bottle->mPosition);
        bottle++;
    }
    if (ScriptFind('C') != NULL) {
        if (ScriptMore() != NULL) {
            self->mQuarterScript = ScriptNextNumber();
        }
        if (ScriptMore() != NULL) {
            self->mHalfScript = ScriptNextNumber();
        }
    }
    if (ScriptFind('m') == NULL) {
        return Complain("No Model ID (-m option missing) :: NewPutBottleObject\n");
    }
    for (bottle = self->mBottles; ScriptMore() != NULL; bottle++) {
        name = ScriptNextNumber();
        bottle->mWhole = ResourceGet(ResourceId(name, 'k'));
        if (bottle->mWhole == NULL) {
            return Complain("No BeforeBreak Model<%d> :: NewPutBottleObject\n", name);
        }
        name = ScriptNextNumber();
        bottle->mBroken = ResourceGet(ResourceId(name, 'k'));
        if (bottle->mBroken == NULL) {
            return Complain("No AfterBreak Model<%d> :: NewPutBottleObject\n", name);
        }
        if (BottleUseModel(bottle, map, bottle->mWhole, 0x11) != 0) {
            return -1;
        }
        if (BottleMakeSlices(bottle, bottle->mBroken, map) != 0) {
            return -1;
        }
        bottle->mOwner = self;
    }
    self->mCount |= kBottlesBit;
    return 0;
}
