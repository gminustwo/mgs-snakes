#include "Engine/Channel.h"
#include "Engine/Memory.h"
#include "Engine/Script.h"
#include "Game/BreakPotato.h"
#include "Game/Effects.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/TriangleLine.h"

/* What happens to the box of potatoes and to its potatoes when they are hit. */

static void PotatoBoxHole(Vec4* at, Vec4* from, PotatoBox* box, s32 part, Vec4* low, Vec4* high, s16* normal);

/* Finds a point of the potato and does nothing with it. */
static void PotatoNearest(Object* object, s32 part, Vec4* way, Vec4* push) {
    Vec4 at, direction;

    FindNearestVertex(&at, &direction, object, part, way);
}

void PotatoHit(Target* attack, Target* target, void* data) {
    Potato* potato = data;
    Vec4 way;

    if (!(target->mHit & 1)) {
        return;
    }
    TargetForget(target);
    if (attack->mKind & 2) {
        PotatoNearest(potato->mObject, 0, &target->x80_, &attack->mDamage->x00_);
        PSVEC4Scale(attack->mDamage, &potato->mSpeed, 0.05f);
        potato->mSpeed.y = 30.0f;
        potato->mPitchSpeed = 0.1f * potato->mSpeed.x;
        potato->mYawSpeed = 0.1f * potato->mSpeed.y;
        potato->mOwner->mMoving = 1;
        potato->mAct = PotatoFalls;
        return;
    }
    if (attack->mKind & 0x2300020BE0ULL) {
        PSVEC4Subtract(&target->mPosition, &attack->mPosition, &way);
        if ((s32)(way.x / attack->mSize.x) != 0 || (s32)(way.y / attack->mSize.y) != 0 || (s32)(way.z / attack->mSize.z) != 0 ||
            (s32)(way.x / 3000.0f) != 0 || (s32)(way.y / 3000.0f) != 0 || (s32)(way.z / 3000.0f) != 0) {
            return;
        }
    } else if (!(attack->mKind & 0x000800000004801CULL)) {
        return;
    }
    if (PotatoSetModel(potato, potato->mOwner->mMaps, potato->mOwner->mBrokenModel, 0x22, PotatoBurst) >= 0) {
        if ((potato->mPieces = GV_AllocMemory(potato->mOwner->mBrokenModel->mSkeleton * sizeof(PotatoPiece))) != NULL) {
            PotatoPiece* piece;
            s32 i;
            ModelPart* part;
            ObjectPart* objectPart;

            TargetEnd(&potato->mTarget);
            switch (potato->mOwner->mKind) {
            case 1:
                if (attack->mDamage != NULL) {
                    PSVEC4Scale(attack->mDamage, &way, -0.1f);
                    fn_7F1EDD18(potato, &way, 3);
                }
                SoundPlayAt(0x21E, &potato->mPlace, 1);
                break;
            case 0:
                SoundPlayAt(0x21E, &potato->mPlace, 1);
                break;
            }
            potato->mOwner->mMoving = 1;
            piece = potato->mPieces;
            part = potato->mOwner->mBrokenModel->mLevel->mParts;
            objectPart = potato->mObject->mParts;
            i = potato->mOwner->mBrokenModel->mSkeleton;
            while (--i >= 0) {
                piece->mMatrix = &objectPart->mMatrix;
                piece->mPlace.x = part->x20_.x + potato->mPlace.x;
                piece->mPlace.y = part->x20_.y + potato->mPlace.y;
                piece->mPlace.z = part->x20_.z + potato->mPlace.z;
                piece->mSpeed.x = 0.05f * attack->mDamage->x00_.x + -40.0f * RandomBothWays();
                piece->mSpeed.y = -40.0f * RandomBothWays() + 40.0f;
                piece->mSpeed.z = 0.05f * attack->mDamage->x00_.z + -40.0f * RandomBothWays();
                piece->mPitchSpeed = 0.1f * piece->mSpeed.x;
                piece->mYawSpeed = 0.1f * piece->mSpeed.y;
                piece->mAct = PotatoPieceFalls;
                piece++;
                part++;
                objectPart++;
            }
        } else {
            ObjectHide(potato->mObject);
            ObjectFree(potato->mObject);
        }
    }
}

/* A shot goes through the box: a hole in each side that it meets. */
static void PotatoBoxHoles(PotatoBox* box, Target* attack, Target* target) {
    ObjectPart* part;
    s32 meshes;
    s32 i = kPotatoFlaps;
    ModelMesh* mesh;
    s32 k, n;
    Matrix inverse;
    Vec4 at, from, way;
    Vec4 low, high;                 /* never set */
    s16 a[4], b[4], c[4], normal[4];

    while (--i >= 0) {
        part = &box->mObject->mParts[i];

        way = attack->mDamage->x00_;
        at = target->x80_;
        at.w = 1.0f;
        way.w = 0.0f;
        MatrixInvert(&part->mMatrix, &inverse);
        MatrixApply(&inverse, &way, &way);
        MatrixApply(&inverse, &at, &at);
        from = at;
        mesh = part->mModel->mMeshes;
        meshes = part->mModel->mMeshCount;
        while (--meshes >= 0) {
            for (k = 0; k < mesh->mStripCount; k++) {
                for (n = 2; n < mesh->mStrips[k].mPointCount; n++) {
                    u16* x0 = &mesh->mStrips[k].x0_[n];
                    u16* x8 = &mesh->mStrips[k].x8_[n];
                    s16* p0 = &((s16*)box->mObject->mModel->mPositions)[x0[-2] * 3];
                    s16* p1 = &((s16*)box->mObject->mModel->mPositions)[x0[-1] * 3];
                    s16* p2 = &((s16*)box->mObject->mModel->mPositions)[x0[0] * 3];
                    u8* direction = &((u8*)box->mObject->mModel->mNormals)[x8[0] * 3];        /* they have a sign, which is lost here */

                    a[0] = p0[0];
                    a[1] = p0[1];
                    a[2] = p0[2];
                    a[3] = 0x1000;
                    b[0] = p1[0];
                    b[1] = p1[1];
                    b[2] = p1[2];
                    b[3] = 0x1000;
                    c[0] = p2[0];
                    c[1] = p2[1];
                    c[2] = p2[2];
                    c[3] = 0x1000;
                    normal[0] = direction[0];
                    normal[1] = direction[1];
                    normal[2] = direction[2];
                    normal[3] = 0x1000;
                    if (fn_7F33B6F8(&from, &way, a, b, c)) {
                        PotatoBoxHole(&at, &from, box, i, &low, &high, normal);
                    }
                }
            }
            mesh++;
        }
    }
}

static void PotatoBoxHole(Vec4* at, Vec4* from, PotatoBox* box, s32 part, Vec4* low, Vec4* high, s16* normal) {
    Vec4* points;
    PrimVertex* vertices;
    Vec4 a, b;

    vertices = box->mHoles[part]->mVertices[0];
    points = box->mHoles[part]->mPoints[0];
    vertices += box->mNextHole[part] * 4;
    points += box->mNextHole[part] * 4;
    if (++box->mNextHole[part] >= kPotatoHoles) {
        box->mNextHole[part] = 0;
    }
    b.x = a.x = normal[0] >> 10 ? 0.0f : 30.0f;
    b.y = a.y = normal[1] >> 10 ? 0.0f : 30.0f;
    b.z = a.z = normal[2] >> 10 ? 0.0f : 30.0f;
    b.x *= normal[1] >> 10 ? -1.0f : 1.0f;
    b.y *= normal[2] >> 10 ? -1.0f : 1.0f;
    b.z *= normal[0] >> 10 ? -1.0f : 1.0f;
    vertices[0].a = vertices[1].a = vertices[2].a = vertices[3].a = 0x50;
    PSVEC4Add(from, &b, &points[0]);
    PSVEC4Add(from, &a, &points[1]);
    PSVEC4Subtract(from, &a, &points[2]);
    PSVEC4Subtract(from, &b, &points[3]);
    BoxExtend(low, high, points);
    *from = *at;
}

void PotatoBoxHit(Target* attack, Target* target, void* data) {
    BreakPotato* self = data;
    PotatoBox* box = &self->mBox;
    Vec4* push;
    Potato* potato;
    s32 i;
    f32 x, z;
    Vec4 along, way, middle;

    if (attack->mFlags & 0x10) {
        fn_7F33B7CC(attack, target);
    }
    if (!(target->mHit & 1)) {
        return;
    }
    TargetForget(target);
    if (box->mWait != 0) {
        return;
    }
    if (attack->mKind & 0x32300020BE0ULL) {
        push = fn_7F33C2D4(&target->mPosition, attack);
        if (push == NULL) {
            return;
        }
        fn_7F33C404(&target->mPosition, attack);
    } else if (attack->mKind & 0x000800000004801EULL) {
        PotatoBoxHoles(box, attack, target);
        SoundPlayAt(0x21B, &target->x80_, 1);
        push = &attack->mDamage->x00_;
    } else {
        return;
    }
    box->mWait = 8;
    MatrixApply(&target->mMatrix, &target->mOffset, &middle);
    PSVEC4Add(&middle, &target->mPosition, &middle);
    PSVEC4Subtract(&middle, &target->x80_, &middle);
    VecNormalize(&middle, &way);
    PSVEC4Scale(&way, &along, PSVECDotProduct(&way, push));
    PSVEC4Subtract(push, &along, &way);
    x = way.x * way.x;
    z = way.z * way.z;
    way.w = 0.0005f * (x + z);
    if (box->mLife <= 0) {
        box->mTurnSpeed.x = 0.05f * along.x;
        box->mTurnSpeed.z = 0.05f * along.z;
        box->mTurnSpeed.y = 0;
        box->mAct = PotatoBoxLies;
        i = box->mObject->mPartCount;
        while (--i > 0) {
            box->mFlaps[i] += (Random() & 0x3FF) - 0x200;
        }
        return;
    }
    box->mTurnSpeed.x = 0.1f * along.x;
    box->mTurnSpeed.z = 0.1f * along.z;
    box->mTurnSpeed.y = middle.x * way.z - middle.z * way.x > 0.0f ? way.w : -way.w;
    box->mAct = PotatoBoxRocks;
    if (box->mLife > 2) {
        box->mLife--;
        return;
    }
    i = self->mPotatoCount;
    potato = self->mPotatoes;
    while (--i >= 0) {
        if (PotatoSetModel(potato, self->mMaps, self->mPotatoModel, 0x12, PotatoFalls) < 0) {
            break;
        }
        potato->mObject->mFlags |= 3 * kObjectNotIn;
        potato++;
    }
    if (i < 15) {
        box->mTurnSpeed.z += (s32)(0.1f * along.x);
        if (self->mMoving & 1) {
            box->mTurnSpeed.z += (s32)(0.1f * along.z);
        } else {
            box->mTurnSpeed.x = 60;
        }
        i = box->mObject->mPartCount;
        while (--i > 0) {
            ModelPart* part = &box->mObject->mModel->mLevel->mParts[i];
            Vec4 size, center;

            PotatoMiddle(&size, &center, &part->mMax, &part->mMin);
            self->mParts[i] = fn_7F329FF8(0x8001, &box->mObject->mParts[i].mMatrix, NULL, &size, &center, 0);
        }
        self->mParts[0]->mFlags = 0x8008;
        box->mLife--;
        box->mAct = PotatoBoxFalls;
        if (self->mScript != 0) {
            ScriptCall(self->mScript, NULL);
        }
        SoundPlayAt(0x220, &box->mPlace, 1);
        NoiseMake(9, &box->mPlace, self->mMaps);
        self->mSpot.mValue = 8;
        CommonSpotAdd(&self->mSpot);
    } else {
        i = self->mPotatoCount;
        potato = self->mPotatoes;
        while (--i >= 0 && potato->mObject != NULL) {
            if (potato->mObject != NULL) {
                TargetEnd(&potato->mTarget);
                ObjectHide(potato->mObject);
                ObjectFree(potato->mObject);
                potato->mObject = NULL;
            }
            potato++;
        }
    }
}
