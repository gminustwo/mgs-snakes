#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/NameHash.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/BreakPotato.h"
#include "Game/Ground.h"
#include "Game/LightsScaled.h"
#include "Runtime/String.h"

/* The box of potatoes and its potatoes are made, with what the script says. The file's name is in its messages. */

static void PotatoHolesMake(Prim* prim, Texture* texture, s32 count, u32 color);
static s32 PotatoesPlace(BreakPotato* self, PotatoBox* box, Potato* potato);

s32 PotatoBoxInitSpot(BreakPotato* self) {
    s32 map, zone, place;

    fn_7F103FE4(&self->mBox.mTarget.mPosition, &map, &zone);
    place = PlaceMake(map, zone, zone);
    SpotInit(&self->mSpot, &self->mBox.mTarget.mPosition, place, 1);
    return 0;
}

s32 PotatoBoxInitHoles(BreakPotato* self) {
    s32 i;
    Texture* texture;

    texture = TextureFind(NameHash("dankon2_alp"));
    i = kPotatoFlaps;
    while (--i >= 0) {
        Prim* prim = PrimNew(0xA0202, 5, 16, 0);

        if (prim == NULL) {
            return Complain("Cannot make DG_PRIM2(Maybe no memory) :: brk_potato.c");
        }
        PotatoHolesMake(prim, texture, kPotatoHoles, 0x808080);
        prim->mParent = &self->mBox.mObject->mParts[i].mMatrix;
        self->mBox.mHoles[i] = prim;
    }
    return 0;
}

/* color: red is the lowest byte */
static void PotatoHolesMake(Prim* prim, Texture* texture, s32 count, u32 color) {
    PrimVertex* vertex = prim->mVertices[0];
    Vec4* point = prim->mPoints[0];

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    while (--count >= 0) {
        vertex[0].u = vertex[2].u = 0;
        vertex[1].u = vertex[3].u = 0x1000;
        vertex[0].v = vertex[1].v = 0;
        vertex[2].v = vertex[3].v = 0x1000;
        vertex[0].q = vertex[1].q = vertex[2].q = vertex[3].q = 0x1000;
        vertex[0].mFlags = vertex[1].mFlags = 0x8FFF;
        vertex[2].mFlags = vertex[3].mFlags = 0xFFF;
        vertex[0].r = vertex[1].r = vertex[2].r = vertex[3].r = color & 0xFF;
        vertex[0].g = vertex[1].g = vertex[2].g = vertex[3].g = color >> 8 & 0xFF;
        vertex[0].b = vertex[1].b = vertex[2].b = vertex[3].b = color >> 16 & 0xFF;
        vertex[0].a = vertex[1].a = vertex[2].a = vertex[3].a = color >> 24;
        point[0] = lbl_7F493220;
        point[1] = lbl_7F493220;
        point[2] = lbl_7F493220;
        point[3] = lbl_7F493220;
        vertex += 4;
        point += 4;
    }
}

void PotatoMiddle(Vec4* size, Vec4* middle, Vec* max, Vec* min) {
    Vec4 low, high;

    high = (Vec4){max->x, max->y, max->z, 0.0f};
    low = (Vec4){min->x, min->y, min->z, 0.0f};

    PSVEC4Subtract(&high, &low, size);
    PSVEC4Scale(size, size, 0.5f);
    PSVEC4Add(&high, &low, middle);
    PSVEC4Scale(middle, middle, 0.5f);
}

s32 PotatoBoxInitWalls(BreakPotato* self) {
    self->mWalls = fn_7F329F4C(ScriptNumber('D', 1));
    self->mParts[0] = fn_7F329FF8(0x8001, &self->mBox.mObject->mParts[0].mMatrix, NULL, &self->mBox.mTarget.mSize,
                                  &self->mBox.mTarget.mOffset, 0);
    return 0;
}

s32 PotatoTargetInit(Target* target, TargetDamage* damage, s32 maps, s32 flags, Vec* max, Vec* min, const Vec4* place,
                     TargetFunc func, void* data) {
    Vec4 size, middle;

    PotatoMiddle(&size, &middle, max, min);
    TargetInit(target, flags | 0x2000011, maps, 3, &size, &middle);
    TargetSetDamage(target, damage, 1, gState->mLife, 0, 0, &lbl_7F493220);
    TargetSetFunc(target, func, data);
    TargetAdd(target);
    TargetSetPlace(target, place, gCurrentMap);
    return 0;
}

s32 PotatoSetModel(Potato* potato, s32 maps, Model* model, s32 flags, PotatoFunc act) {
    Object* old = potato->mObject;

    if (potato->mAct == PotatoFollows) {
        return -1;
    }
    potato->mRestTime = 0;
    potato->mPlace.w = potato->mSpeed.x = potato->mSpeed.y = potato->mSpeed.z = 0.0f;
    potato->mPitchSpeed = potato->mYawSpeed = 0;
    potato->mPitch = Random() & 0xFFF;
    potato->mYaw = Random() & 0xFFF;
    potato->mAct = act;
    if ((potato->mObject = ObjectNew(model, flags, 0)) == NULL) {
        return Complain("Can't make DG_OBJS(no memory) :: brk_potato\n");
    }
    ObjectSetLighting(potato->mObject, &potato->mLighting);
    ObjectShow(potato->mObject);
    ObjectUseTextures(potato->mObject, maps);
    MatrixTurnXY(&potato->mObject->mMatrix, &kIdentity, potato->mPitch, potato->mYaw);
    MatrixMove(&potato->mObject->mMatrix, (Vec*)&potato->mPlace);
    if (flags & kObjectPosed) {
        s32 i;
        ObjectPart* part;

        potato->mPieceCount = potato->mObject->mPartCount;
        part = potato->mObject->mParts;
        i = potato->mPieceCount;
        while (--i >= 0) {
            part->mFlags |= 0xE000;
            part->mMatrix = potato->mObject->mMatrix;
            part++;
        }
    }
    if (old != NULL) {
        ObjectHide(old);
        ObjectFree(old);
    }
    return 0;
}

s32 PotatoBoxInit(BreakPotato* self, s32 maps) {
    PotatoBox* box = &self->mBox;
    Model* model;
    s32 i;
    s32 ints[4];
    Vec4 spread = {1000.0f, 1000.0f, 1000.0f, 0.0f};

    self->mScript = ScriptNumber('C', 0);
    i = ScriptNumber('b', 0);
    if (i != 0) {
        model = ResourceGet(ResourceId(i, 'k'));
    } else {
        return Complain("No Model ID (-b option missing) :: brk_potato\n");
    }
    if (ScriptFind('p')) {
        ScriptInts(ScriptMore(), ints);
        IntsToVec4(ints, &box->mPlace);
    } else {
        return Complain("No Position (-p option missing) :: brk_potato\n");
    }
    if (ScriptFind('r')) {
        box->mTurn.y = ScriptNextNumber();
        box->mMostYaw = ScriptNextNumber();
        box->mLeastYaw = ScriptNextNumber();
    }
    box->x1c0_ = ScriptNumber('f', 0);
    if ((box->mObject = ObjectNew(model, 0x22, 0)) == NULL) {
        return Complain("Can't initialize DG_OBJS(Maybe box model missing) :: brk_potato\n");
    }
    ObjectShow(box->mObject);
    ObjectUseTextures(box->mObject, maps);
    fn_7F33BF50(&box->mPlace, &box->mLighting, 1.0f, self->mMaps);
    ObjectSetLighting(box->mObject, &box->mLighting);
    PotatoTargetInit(&box->mTarget, &box->mDamage, maps, 0x4000, &box->mObject->mModel->mLevel->mParts[0].mMax,
                     &box->mObject->mModel->mLevel->mParts[0].mMin, &box->mPlace, PotatoBoxHit, self);
    MatrixTurnXYZ(&box->mObject->mMatrix, &kIdentity, &box->mTurn);
    MatrixMove(&box->mObject->mMatrix, (Vec*)&box->mPlace);
    i = box->mObject->mPartCount;
    while (--i >= 0) {
        Matrix* matrix = &box->mObject->mParts[i].mMatrix;

        matrix->mRow[3].x = box->mObject->mModel->mLevel->mParts[i].x20_.x;
        matrix->mRow[3].y = box->mObject->mModel->mLevel->mParts[i].x20_.y;
        matrix->mRow[3].z = box->mObject->mModel->mLevel->mParts[i].x20_.z;
        PSMTX44Concat(matrix, &box->mObject->mMatrix, matrix);
        box->mFlaps[i] = box->mFlapSpeeds[i] = 0;
    }
    box->mGround = box->mPlace.y;
    box->mLife = 3;
    box->mAct = NULL;
    box->mWait = 0;
    box->mNextHole[0] = box->mNextHole[1] = box->mNextHole[2] = box->mNextHole[3] = box->mNextHole[4] = 0;
    PSVEC4Add(&box->mObject->mMax, &spread, &box->mObject->mMax);
    PSVEC4Subtract(&box->mObject->mMin, &spread, &box->mObject->mMin);
    return 0;
}

/* Fills the box in layers, with gaps here and there. */
static s32 PotatoesPlace(BreakPotato* self, PotatoBox* box, Potato* potato) {
    s32 countX, countZ;
    s32 count = 0;
    f32 y = 53.0f + box->mTarget.mSize.y + 8.0f;
    f32 x, stepX, z, stepZ;

    for (;;) {
        f32 width = 2.0f * box->mTarget.mSize.x;

        countX = width / 106.0f;
        stepX = 106.0f + (width - 106.0f * countX - 20.0f) / countX;
        x = -box->mTarget.mSize.x + 0.5f * stepX + 10.0f;

        while (--countX >= 0) {
            f32 depth = 2.0f * box->mTarget.mSize.z;

            countZ = depth / 106.0f;
            stepZ = 106.0f + (depth - 106.0f * countZ - 20.0f) / countZ;
            z = -box->mTarget.mSize.z + 0.5f * stepZ + 10.0f;

            while (--countZ >= 0) {
                if (Random() & 0x1101) {
                    if (++count > self->mPotatoCount) {
                        return 0;
                    }
                    potato->mPlace.x = x + RandomBothWays();
                    potato->mPlace.y = y + RandomBothWays();
                    potato->mPlace.z = z + RandomBothWays();
                    potato++;
                }
                z += stepZ;
            }
            x += stepX;
        }
        y += 107.0f;
    }
}

void PotatoBoxInitFallen(BreakPotato* self) {
    if (ScriptNumber('B', 0)) {
        fn_7F337D5C(self);
    }
}

s32 PotatoesInit(BreakPotato* self, s32 maps) {
    s32 i;
    Potato* potato;

    if (ScriptFind('m')) {
        if ((self->mPotatoModel = ResourceGet(ResourceId(ScriptNextNumber(), 'k'))) == NULL) {
            return Complain("Cannnot find POTATO KMS-MODEL( not in data.cnf ) :: brk_potato.c\n");
        }
        if ((self->mBrokenModel = ResourceGet(ResourceId(ScriptNextNumber(), 'k'))) == NULL) {
            return Complain("Cannnot find BROKEN POTATO KMS-MODEL( not in data.cnf ) :: brk_potato.c\n");
        }
        self->mBrokenModel->mMax.x = 300000.0f;
        self->mBrokenModel->mMin.x = -300000.0f;
        self->mBrokenModel->mMax.y = 300000.0f;
        self->mBrokenModel->mMin.y = -300000.0f;
        self->mBrokenModel->mMax.z = 300000.0f;
        self->mBrokenModel->mMin.z = -300000.0f;
    } else {
        return Complain("No Potato Model :: brk_potato.c\n");
    }
    self->mKind = ScriptNumber('t', 0);
    self->mMostFigures = ScriptNumber('h', 0);
    if ((self->mPotatoCount = ScriptNumber('n', 0)) == 0) {
        return Complain("The number of potato need more than one (-n option maybe missing) :: brk_potato.c\n");
    }
    potato = self->mPotatoes = GV_AllocMemory((self->mPotatoCount + self->mMostFigures * 2) * sizeof(Potato));
    if (potato == NULL) {
        return Complain("Cannot allocate memory for <work->potato>  :: brk_potato.c\n");
    }
    PotatoesPlace(self, &self->mBox, potato);
    i = self->mPotatoCount;
    while (--i >= 0) {
        potato->mObject = NULL;
        potato->mAct = NULL;
        potato->mPieceCount = 0;
        potato->mOwner = self;
        memset(&potato->mTarget, 0, sizeof(Target));
        potato++;
    }
    self->mFeet = potato;
    self->mFootCount = 0;
    return 0;
}
