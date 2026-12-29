#include "Game/BreakObject.h"

#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/PutTools.h"
#include "Runtime/String.h"

/* Making a BreakObject from its script. */

#define PI 3.1415927f
#define TURN(turn) (angle = PI * ((turn) & 0xFFF) / 2048.0f, angle > PI ? angle - 2.0f * PI : angle)

static void MatrixTurn(Matrix* to, const Matrix* from, const Angles* by);

void BreakObjectInitSpot(BreakObject* self) {
    s32 map, zone;

    fn_7F103FE4(&self->mThings->mPlace, &map, &zone);
    SpotInit(&self->mSpot, &self->mThings->mPlace, PlaceMake(map, zone, zone), 1);
    CommonSpotAdd(&self->mSpot);
}

void BreakObjectInitBroken(BreakObject* self) {
    if (ScriptNumber('B', 0) != 0) {
        BreakAll(self);
    }
}

static s32 BreakTargetInit(Target* target, TargetDamage* damage, s32 map, s32 flags, Vec* max, Vec* min, Vec4* place, TargetFunc hit,
                           void* data) {
    Vec4 size, middle, low, high;

    high = (Vec4){max->x, max->y, max->z, 0.0f};
    low = (Vec4){min->x, min->y, min->z, 0.0f};
    PSVEC4Subtract(&high, &low, &size);
    PSVEC4Scale(&size, &size, 0.5f);
    PSVEC4Add(&high, &low, &middle);
    PSVEC4Scale(&middle, &middle, 0.5f);
    TargetInit(target, flags | 0x2000011, map, 3, &size, &middle);
    TargetSetDamage(target, damage, 1, gState->mLife, 0, 0, &lbl_7F493220);
    TargetSetFunc(target, hit, data);
    TargetAdd(target);
    TargetSetPlace(target, place, gCurrentMap);
    return 0;
}

s32 BreakObjectInitBoxes(BreakObject* self, s32 map) {
    s32 number = ScriptNumber('A', 1);

    self->mGrounds = MapsGrounds(map);
    if ((self->mBoxes = fn_7F329F4C(number)) == NULL) {
        return -1;
    }
    return 0;
}

static CollideBox* BreakBaseMakeBox(s32 kind, Vec4* place, Vec* max, Vec* min, Object* object) {
    Vec4 size, middle, low, high;

    high = (Vec4){max->x, max->y, max->z, 0.0f};
    low = (Vec4){min->x, min->y, min->z, 0.0f};
    PSVEC4Subtract(&high, &low, &size);
    PSVEC4Scale(&size, &size, 0.5f);
    PSVEC4Add(&high, &low, &middle);
    PSVEC4Scale(&middle, &middle, 0.5f);
    return fn_7F329FF8(kind | kCollideTurned, &object->mMatrix, NULL, &size, &middle, 0);
}

/* The base, if there is one: option 'b'. */
static s32 BreakBaseInit(BreakObject* self, s32 map) {
    s32 i;
    Model* model;
    BreakBase* base;
    s32 name;
    s32 kind;
    s32 place[4];
    Vec4 at;

    self->mScript = ScriptNumber('C', 0);
    name = ScriptNumber('b', 0);
    if (name == 0) {
        return 1;
    }
    model = ResourceGet(ResourceId(name, 'k'));
    if (model == NULL) {
        return Complain("Model not found :: NewPutBreakObject\n");
    }
    base = GV_AllocMemory(sizeof(BreakBase));
    self->mBase = base;
    if (base == NULL) {
        return Complain("No Memory for <work->box> :: NewPutBreakObject\n");
    }
    memset(&base->mTarget, 0, sizeof(Target));
    base->mBox = NULL;
    base->mObject = NULL;
    if (ScriptFind('g') != NULL) {
        ScriptInts(ScriptMore(), place);
        IntsToVec4(place, &base->mPlace);
        ScriptShorts(ScriptMore(), &base->mAngles.x);
    } else {
        return Complain("Position not specified(-geometry option missing) :: NewPutBreakObject\n");
    }
    if ((base->mObject = ObjectNew(model, kObjectPosed | 2, 0)) == NULL) {
        return Complain("Can't Make DG_OBJS(May be no memory) :: NewPutBreakObject\n");
    }
    MatrixTurn(&base->mObject->mMatrix, &kIdentity, &base->mAngles);
    MatrixMove(&base->mObject->mMatrix, (Vec*)&base->mPlace);
    if (!(self->mFlags & kBreakNoObject)) {
        ObjectShow(base->mObject);
        ObjectSetLighting(base->mObject, &base->mLighting);
        i = base->mObject->mPartCount;
        while (--i >= 0) {
            base->mObject->mParts[i].mMatrix = base->mObject->mMatrix;
            at.x = base->mObject->mModel->mCenter.x + base->mObject->mModel->mLevel->mParts[i].x20_.x;
            at.y = base->mObject->mModel->mCenter.y + base->mObject->mModel->mLevel->mParts[i].x20_.y;
            at.z = base->mObject->mModel->mCenter.z + base->mObject->mModel->mLevel->mParts[i].x20_.z;
            PSVEC4Add(&base->mPlace, &at, &at);
            MatrixMove(&base->mObject->mParts[i].mMatrix, (Vec*)&at);
            base->x024_[i] = base->x02e_[i] = 0;
        }
        model->mMax.x += 500.0f;
        model->mMax.y += 500.0f;
        model->mMax.z += 500.0f;
        model->mMin.x -= 500.0f;
        model->mMin.y -= 500.0f;
        model->mMin.z -= 500.0f;
    }
    if (!(self->mFlags & kBreakNoWall)) {
        BreakTargetInit(&base->mTarget, &base->mDamage, map, self->mFlags & kBreakNoObject ? kTargetOff : 0, &model->mLevel->mParts->mMax, &model->mLevel->mParts->mMin,
                        &base->mPlace, NULL, self);
        kind = kCollideOutside;
        if (self->mCount != 0) {
            kind = kCollideOpenY;
        }
        if ((base->mBox = BreakBaseMakeBox(kind, &base->mPlace, &model->mLevel->mParts->mMax, &model->mLevel->mParts->mMin, base->mObject)) == NULL) {
            return Complain("Put hazard failed :: NewPutBreakObject\n");
        }
    }
    base->x040_ = 3;
    base->x038_ = 0;
    self->mFlags |= kBreakOnBase;
    return 0;
}

static void MatrixTurn(Matrix* to, const Matrix* from, const Angles* by) {
    f32 angle;

    MatrixTurnZ(from, to, TURN(by->z));
    MatrixTurnX(to, to, TURN(by->x));
    MatrixTurnY(to, to, TURN(by->y));
}

s32 BreakThingSetModel(BreakThing* thing, Model* model, s32 flags, BreakThingFunc move) {
    s32 i;
    Object* old = thing->mObject;
    Lighting* lighting = &thing->mOwner->mLighting;

    thing->mStep = lbl_7F493220;
    thing->mTurn = gNoAngles;
    thing->mMove = move;
    if ((thing->mObject = ObjectNew(model, flags, 0)) == NULL) {
        return Complain("Can't Make DG_OBJS(May be no memory) :: NewPutBreakObject\n");
    }
    ObjectShow(thing->mObject);
    ObjectUseTextures(thing->mObject, thing->mOwner->mMap);
    ObjectSetLighting(thing->mObject, lighting);
    MatrixTurn(&thing->mObject->mMatrix, &kIdentity, &thing->mAngles);
    MatrixMove(&thing->mObject->mMatrix, (Vec*)&thing->mPlace);
    LightsAt(&thing->mObject->mMatrix.mRow[3], &thing->mOwner->mLighting, &thing->mObject->mLights);
    if (flags & kObjectPosed) {
        i = thing->mObject->mPartCount;
        while (--i >= 0) {
            Vec4 at;

            thing->mObject->mParts[i].mMatrix = thing->mObject->mMatrix;
            at.x = thing->mObject->mModel->mCenter.x + thing->mObject->mModel->mLevel->mParts[i].x20_.x;
            at.y = thing->mObject->mModel->mCenter.y + thing->mObject->mModel->mLevel->mParts[i].x20_.y;
            at.z = thing->mObject->mModel->mCenter.z + thing->mObject->mModel->mLevel->mParts[i].x20_.z;
            MatrixMove(&thing->mObject->mParts[i].mMatrix, (Vec*)&at);
        }
    }
    if (old != NULL) {
        ObjectHide(old);
        ObjectFree(old);
    }
    return 0;
}

static Instances* BreakBitsNew(BreakObject* self, s32 part, Model* model, s32 count) {
    Instances* instances = InstancesNew(model->mLevel->mParts[part].mMeshes, 6, count, 0, model);

    if (instances != NULL) {
        InstancesShow(instances);
        instances->mGroups = (s32)CurrentTexture(self->mMap);
        instances->mFlags |= 0xE000;
    }
    return instances;
}

/* The bits: the first two parts of a model that have a mesh, five of each, or ten of the first. */
static s32 BreakBitsInit(BreakObject* self, Model* model, Vec4* place) {
    Vec4 color = {0.5f, 0.5f, 0.5f, 1.0f};
    Lighting lighting;
    Instance* even = NULL;
    Instance* odd = NULL;
    s32 first = -1;
    s32 second = -1;
    s32 i;
    BreakBit* bit;

    for (i = 0; i < (s32)model->mTurnCount; i++) {
        if (model->mLevel->mParts[i].mMeshCount != 0) {
            if (first < 0) {
                first = i;
            } else if (second < 0) {
                second = i;
            }
        }
    }
    if (first >= 0) {
        self->mInstances[0] = BreakBitsNew(self, first, model, kBreakBits / (second < 0 ? 1 : 2));
        odd = self->mInstances[0]->mInstances;
        even = self->mInstances[0]->mInstances;
    }
    if (second >= 0) {
        self->mInstances[1] = BreakBitsNew(self, second, model, kBreakBits / 2);
        even = self->mInstances[1]->mInstances;
    }
    if (odd != NULL && even != NULL) {
        LightsAt(place, &lighting, NULL);
        color.x *= VecLength((Vec4*)lighting.mX);
        color.y *= VecLength((Vec4*)lighting.mY);
        color.z *= VecLength((Vec4*)lighting.mZ);
        MatrixApply(&lighting.mColorRows, &color, &color);
        bit = self->mBits;
        i = kBreakBits / 2;
        while (--i >= 0) {
            bit->mInstance = even;
            bit++;
            bit->mInstance = odd;
            bit++;
            odd->mMatrix.mRow[3].w = even->mMatrix.mRow[3].w = 0.0f;
            odd->r = even->r = (s32)color.x;
            odd->g = even->g = (s32)color.y;
            odd->b = even->b = (s32)color.z;
            even->mAlpha = 0;
            even++;
            odd->mAlpha = 0;
            odd++;
        }
    }
    self->mNextBit = 0;
    return 0;
}

s32 BreakObjectInitThings(BreakObject* self, s32 map) {
    s32 i;
    BreakThing* thing;
    Model* whole;
    Model* bits = NULL;
    Model* broken;
    s32 name;
    s32 place[4];
    Vec4 middle;                    /* begins with whatever is on the stack: the game's mistake */

    if (ScriptFind('m') != NULL) {
        name = ScriptNextNumber();
        whole = ResourceGet(ResourceId(name, 'k'));
        if (whole == NULL) {
            return Complain("Model<%d> not found !! (before break KMS missing) :: NewPutBreakObject\n", name);
        }
        name = ScriptNextNumber();
        broken = ResourceGet(ResourceId(name, 'k'));
        if (broken == NULL) {
            return Complain("Break Model<%d> not found !! (after break KMS missing) :: NewPutBreakObject\n", name);
        }
        if (ScriptMore() != NULL) {
            name = ScriptNextNumber();
            bits = ResourceGet(ResourceId(name, 'k'));
            if (bits == NULL) {
                return Complain("CoModel<%d> not found !! (dust KMS missing) :: NewPutBreakObject\n", name);
            }
        }
        broken->mMax.x = 300000.0f;
        broken->mMin.x = -300000.0f;
        broken->mMax.y = 300000.0f;
        broken->mMin.y = -300000.0f;
        broken->mMax.z = 300000.0f;
        broken->mMin.z = -300000.0f;
        self->mBrokenModel = broken;
    } else {
        return Complain("No models specified!! (-m option missing) :: NewPutBreakObject\n");
    }
    self->mBreakSound = ScriptNumber('E', 0x221);
    self->mFallSound = ScriptNumber('S', 0x222);
    self->mSpill = ScriptNumber('d', -1);
    self->mFlags = ScriptNumber('f', 0);
    self->x038_ = ScriptNumber('s', 50);
    self->mSpares = ScriptNumber('h', 0);
    self->mCount = ScriptNumber('n', 0);
    if (!(self->mFlags & kBreakBurst)) {
        self->mSize.x = 0.5f * (whole->mMax.x - whole->mMin.x);
        self->mSize.y = 0.5f * (whole->mMax.y - whole->mMin.y);
        self->mSize.z = 0.5f * (whole->mMax.z - whole->mMin.z);
    } else {
        self->mSize.z = self->mSize.y = self->mSize.x = 40.0f;
    }
    if (ScriptFind('e') != NULL) {
        self->mPush = ScriptNextNumber() / 10.0f;
        self->mPushUp = ScriptNextNumber();
    } else {
        self->mPush = 1.0f;
        self->mPushUp = 30.0f;
    }
    if (BreakBaseInit(self, map) < 0) {
        return -1;
    }
    if ((self->mThings = GV_AllocMemory((self->mCount + self->mSpares * 2) * sizeof(BreakThing))) == NULL) {
        return Complain("Cannot alloc memory (work->obj) :: NewPutBreakObject\n");
    }
    i = self->mCount;
    thing = self->mThings;
    while (--i >= 0) {
        thing->mObject = NULL;
        thing++;
    }
    if (ScriptFind('p') != NULL) {
        i = self->mCount;
        thing = self->mThings;
        while (--i >= 0) {
            char* at = ScriptMore();

            if (at == NULL) {
                return Complain("No position data (-p option):: NewPutBreakObject\n");
            }
            ScriptInts(at, place);
            IntsToVec4(place, &thing->mPlace);
            at = ScriptMore();
            if (at == NULL) {
                return Complain("No rotation data (-p option):: NewPutBreakObject\n");
            }
            ScriptShorts(at, &thing->mAngles.x);
            if (self->mFlags & kBreakOnBase) {
                thing->mAngles.x += self->mBase->mAngles.x;
                thing->mAngles.y += self->mBase->mAngles.y;
                thing->mAngles.z += self->mBase->mAngles.z;
                thing->mPlace.w = 1.0f;
                MatrixApply(&self->mBase->mObject->mMatrix, &thing->mPlace, &thing->mPlace);
            }
            PSVEC4Add(&middle, &thing->mPlace, &middle);
            thing->mPieceCount = 0;
            thing->mOwner = self;
            if (BreakThingSetModel(thing, whole, 0x12, BreakThingFalls) != 0) {
                return Complain("InitObject Error :: NewPutBreakObject\n");
            }
            BreakTargetInit(&thing->mTarget, &thing->mDamage, map, 0, &whole->mMax, &whole->mMin, &thing->mPlace, BreakThingHit, thing);
            if (!(self->mFlags & kBreakNoObject)) {
                thing->mObject->mFlags |= 0x3000;
            }
            thing++;
        }
    } else {
        return Complain("No position specified!! (-p option missing) :: NewPutBreakObject\n");
    }
    self->mSpareThings = thing;
    if (self->mCount != 0) {
        PSVEC4Scale(&middle, &middle, 1.0f / self->mCount);
        LightsAtStill(&middle, &self->mLighting, NULL);
    }
    if (bits != NULL) {
        if (BreakBitsInit(self, bits, &middle) != 0) {
            return Complain("InitPieces Error :: NewPutBreakObject\n");
        }
    }
    return 0;
}
