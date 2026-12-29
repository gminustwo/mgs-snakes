#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Ground.h"
#include "Game/Status.h"
#include "Game/Target.h"
#include "Sdk/MTX.h"

/* The actor that compares all attacks with all targets, once a frame. */
typedef struct Targets {
    ActorListEnd mActor;            /* 0x000  an actor that has no children: their place is used */
    Target* mTargets;               /* 0x020  &mTargetHead */
    Target* mAttacks;               /* 0x024  &mAttackHead */
    Target* mLastTarget;            /* 0x028 */
    Target* mLastAttack;            /* 0x02C  not kept up */
    Target mTargetHead;             /* 0x030  only its mNext counts */
    Target mAttackHead;             /* 0x0F0 */
    s32 mTargetCount;               /* 0x1B0 */
    s32 mAttackCount;               /* 0x1B4 */
    u8 x1b8_[8];
} Targets;
CHECK_SIZEOF(Targets, 0x1C0);

/* Somebody with a pointer to somebody with a pointer to a target. */
struct TargetHolder {
    u8 x00_[0x40];
    struct {
        u8 x0_[0xC];
        Target* mTarget;            /* 0xC */
    }* x40_;                        /* 0x40 */
};

/* What the comparing is done with. */
typedef struct TargetWork {
    Vec4 mFrom;                     /* 0x000  the line's ends; the second moves when something is in its way */
    Vec4 mTo;                       /* 0x010 */
    Vec4 mHit;                      /* 0x020  where the line meets a box */
    Vec4 mLocalHit;                 /* 0x030  the same as a turned box sees it */
    Vec4 mHitBefore;                /* 0x040 */
    Vec4 mNormal;                   /* 0x050  of the side that was hit */
    Vec4 mNearestNormal;            /* 0x060 */
    Vec4 mCorners[2][8];            /* 0x070  of the attack as the target sees it, and the other way round */
    Target mLineBox;                /* 0x170  around the line */
    Target mLocalLineBox;           /* 0x230 */
    Target mBox;                    /* 0x2F0 */
    Target mEdgeBox;                /* 0x3B0 */
    Target* mNearest;               /* 0x470 */
    s32 x474_;                      /* 0x474  only cleared */
} TargetWork;
CHECK_SIZEOF(TargetWork, 0x478);

extern TargetWork sWork;
extern TargetDamage sNoDamage;      /* what attacks without one have while their functions run */
extern Targets* sTargets;
extern s32 sPushesTurned;           /* nobody sets it */
extern s32 sPartHit;

static s32 sEdges[24] = {0, 1, 1, 3, 3, 2, 2, 0, 4, 5, 5, 7, 7, 6, 6, 4, 0, 4, 1, 5, 3, 7, 2, 6};
static s32 sPushes = 1;

f64 atan2(f64 y, f64 x);
s32 fn_7F0E6B1C(Target* a, Target* b);                          /* pushes two targets apart, half of the way each */

/* From the compiler's math.h: the whole module calls this copy. */
INLINE f32 Atan2F(f32 y, f32 x) {
    return (f32)atan2(y, x);
}

#define ABS(x) ((x) >= 0.0f ? (x) : -(x))

static void TargetsReset(void) {
    sTargets->mTargets = &sTargets->mTargetHead;
    sTargets->mAttacks = &sTargets->mAttackHead;
    sTargets->mTargets->mNext = NULL;
    sTargets->mTargets->mNext = NULL;       /* the attacks were meant */
    sTargets->mLastTarget = &sTargets->mTargetHead;
    sTargets->mLastAttack = &sTargets->mAttackHead;
    sTargets->mTargetCount = 0;
    sTargets->mAttackCount = 0;
    MemClear(&sNoDamage, sizeof(TargetDamage));
}

static void TargetListAdd(Target* target) {
    Target* at;

    if (sTargets == NULL) {
        return;
    }
    for (at = sTargets->mTargets->mNext; at != NULL; at = at->mNext) {
        if (at == target) {
            return;
        }
    }
    sTargets->mLastTarget->mNext = target;
    target->mNext = NULL;
    sTargets->mLastTarget = target;
    sTargets->mTargetCount++;
}

static void TargetListAddAttack(Target* attack) {
    Target* head;
    Target* at;

    if (sTargets == NULL) {
        return;
    }
    at = head = sTargets->mAttacks;
    for (at = at->mNext; at != NULL; at = at->mNext) {
        if (at == attack) {
            return;
        }
    }
    attack->mNext = head->mNext;
    head->mNext = attack;
    sTargets->mAttackCount++;
}

void TargetEnd(Target* target) {
    Target* before;
    TargetParts* parts;

    if (sTargets == NULL) {
        for (parts = target->mParts; parts != NULL; parts = parts->mNext) {
            MemoryFreeLater(parts);
        }
        target->mParts = NULL;
        return;
    }
    for (before = sTargets->mTargets; before->mNext != NULL; before = before->mNext) {
        if (before->mNext == target) {
            if (target == sTargets->mLastTarget) {
                sTargets->mLastTarget = before;
            }
            for (parts = target->mParts; parts != NULL; parts = parts->mNext) {
                MemoryFreeLater(parts);
            }
            target->mParts = NULL;
            before->mNext = target->mNext;
            sTargets->mTargetCount--;
            return;
        }
    }
}

void TargetInit(Target* target, s32 flags, u32 map, s32 side, Vec4* size, Vec4* offset) {
    f32 x, y, z;

    if (map == 0) {
        map = gCurrentMap;
    }
    target->mMatrix = kIdentity;
    target->mFlags = flags;
    target->mMap = map;
    target->mSide = side;
    target->mSize = *size;
    target->mOffset = *offset;
    target->mHit = 0;
    target->mKind = 0;
    target->mDamage = NULL;
    target->mTouch = NULL;
    target->mPush = NULL;
    target->xb0_ = 0;
    target->mFunc = NULL;
    target->mParts = NULL;
    x = target->mSize.x * target->mSize.x;
    y = target->mSize.y * target->mSize.y;
    z = target->mSize.z * target->mSize.z;
    target->mSize.w = SqrtAbs(x + y + z);
}

void TargetSetName(Target* target, u32 name) {
    target->mFlags |= kTargetNamed;
    target->mName = name;
}

void TargetAdd(Target* target) {
    if (target->mFlags & kTargetAttacks) {
        TargetListAddAttack(target);
    } else {
        TargetListAdd(target);
    }
}

void TargetSetSize(Target* target, Vec4* size) {
    f32 x, y, z;

    target->mSize = *size;
    x = size->x * size->x;
    y = size->y * size->y;
    z = size->z * size->z;
    target->mSize.w = SqrtAbs(x + y + z);
}

void TargetSetPlace(Target* target, const Vec4* place, s32 map) {
    target->mPosition.x = place->x;
    target->mPosition.y = place->y;
    target->mPosition.z = place->z;
    target->mMap = map;
}

void TargetSetMatrix(Target* target, void* matrix, s32 map) {
    target->mMatrix = *(Matrix*)matrix;
    target->mMatrix.mRow[3].x = 0.0f;
    target->mMatrix.mRow[3].y = 0.0f;
    target->mMatrix.mRow[3].z = 0.0f;
    target->mPosition.x = ((Matrix*)matrix)->mRow[3].x;
    target->mPosition.y = ((Matrix*)matrix)->mRow[3].y;
    target->mPosition.z = ((Matrix*)matrix)->mRow[3].z;
    target->mMap = map;
}

void TargetSetMatrixPlace(Target* target, const Matrix* matrix, s32 map) {
    target->mPosition.x = matrix->mRow[3].x;
    target->mPosition.y = matrix->mRow[3].y;
    target->mPosition.z = matrix->mRow[3].z;
    target->mMatrix = kIdentity;
    target->mMap = map;
}

void TargetSetLine(Target* target, Vec4* from, Vec4* to, s32 map) {
    target->mPosition = *from;
    target->mOffset = *to;
    target->mMap = map;
}

void TargetAddParts(Target* target, Target* targets, s32 count, s32 order) {
    TargetParts* parts;
    TargetParts* at;
    TargetParts* before;

    target->mFlags |= kTargetHasParts;
    parts = GV_AllocMemory(sizeof(TargetParts));
    before = NULL;
    parts->mFlags = 0;
    parts->mCount = count;
    parts->mTargets = targets;
    parts->mOrder = order;
    for (at = target->mParts; at != NULL; at = at->mNext) {
        if (at->mOrder >= order) {
            break;
        }
        before = at;
    }
    if (before == NULL) {
        parts->mNext = target->mParts;
        target->mParts = parts;
    } else {
        parts->mNext = before->mNext;
        before->mNext = parts;
    }
}

void TargetRemoveParts(Target* target, Target* targets) {
    TargetParts* at;
    TargetParts* before = NULL;

    for (at = target->mParts; at != NULL; at = at->mNext) {
        if (at->mTargets == targets) {
            break;
        }
        before = at;
    }
    if (before == NULL) {
        target->mParts = at->mNext;
    } else {
        before->mNext = at->mNext;
    }
    MemoryFreeLater(at);
}

void TargetSetKind(Target* target, u64 kind) {
    target->mKind = kind;
}

void TargetSetFunc(Target* target, TargetFunc fn, void* data) {
    target->mFunc = fn;
    target->mData = data;
}

void TargetSetDamage(Target* target, TargetDamage* damage, s32 x10, u16 life, u16 x16, u16 force, const Vec4* x00) {
    target->mFlags |= 1;
    target->mDamage = damage;
    damage->x10_ = x10;
    damage->mLife = life;
    damage->x16_ = x16;
    damage->mForce = force;
    damage->x00_ = *x00;
}

void TargetSetTouch(Target* target, TargetTouch* touch, s32 x0, s32 x4) {
    target->mFlags |= 2;
    target->mTouch = touch;
    touch->x0_ = x0;
    touch->x4_ = x4;
    touch->mOther = NULL;
    touch->xc_ = 0;
}

void TargetSetPush(Target* target, TargetPush* push, f32 share) {
    target->mFlags |= kTargetTouches;
    target->mPush = push;
    push->mShare = share;
    push->mStep = lbl_7F493220;
}

static void DamageLife(TargetDamage* self, TargetDamage* other) {
    switch (self->x10_ & 7) {
    case 0:
        self->mLife = 0;
        break;
    case 1:
        self->mLife -= other->mForce;
        break;
    case 2:
        if (self->mLife <= other->mForce) {
            self->mLife = 0;
        }
        break;
    case 3:
        break;
    }
}

static void TargetTakePush(Target* attack, Target* target) {
    Vec4 way, to, from, offset;
    f32 angle;
    TargetDamage* by = attack->mDamage;
    TargetDamage* damage = target->mDamage;

    if (by == NULL || damage == NULL) {
        return;
    }
    if (by->x10_ & 4) {
        if (target->mFlags & kTargetTurned) {
            MatrixApply(&target->mMatrix, &target->mOffset, &offset);
        } else {
            offset = lbl_7F493220;
        }
        PSVEC4Add(&target->mPosition, &offset, &to);
        if (attack->mFlags & kTargetTurned) {
            MatrixApply(&attack->mMatrix, &attack->mOffset, &offset);
        } else {
            offset = lbl_7F493220;
        }
        PSVEC4Add(&attack->mPosition, &offset, &from);
        PSVEC4Subtract(&to, &from, &way);
        angle = Atan2F(way.x, way.z);
        damage->x00_.x += by->x00_.x * sinf(angle);
        damage->x00_.z += by->x00_.x * cosf(angle);
    } else {
        PSVEC4Add(&damage->x00_, &by->x00_, &damage->x00_);
    }
}

s32 TargetHurt(Target* attack, Target* target) {
    TargetDamage* by = attack->mDamage;
    TargetDamage* damage;

    if (by == NULL) {
        return target->mDamage->mLife;
    }
    damage = target->mDamage;
    damage->mForce += by->mForce;
    damage->x16_ += by->x16_;
    DamageLife(by, by);
    DamageLife(damage, by);
    TargetTakePush(attack, target);
    return damage->mLife;
}

/* 0: they don't touch */
static f32 SpansWay(f32 a, f32 sizeA, f32 b, f32 sizeB) {
    b -= a;
    a = sizeA + sizeB;
    if (b >= 0.0f) {
        a -= b;
        if (a < 0.0f) {
            a = 0.0f;
        }
        return a;
    }
    b += a;
    if (b < 0.0f) {
        b = 0.0f;
    }
    return -b;
}

/* Up or down as far as it takes, and to the side that is nearer. */
s32 TargetsPushApart(Target* a, Target* b) {
    f32 share, x, y, z, wayX, wayZ;

    if (a->mPush == NULL) {
        return 0;
    }
    if (b->mPush == NULL) {
        return 0;
    }
    share = a->mPush->mShare;
    y = SpansWay(b->mPosition.y + b->mOffset.y, b->mSize.y, a->mPosition.y + a->mOffset.y, a->mSize.y);
    b->mPush->mStep.y = -y * share;
    a->mPush->mStep.y = y * (1.0f - share);
    x = SpansWay(b->mPosition.x + b->mOffset.x, b->mSize.x, a->mPosition.x + a->mOffset.x, a->mSize.x);
    if (0.0f == x) {
        return 0;
    }
    z = SpansWay(b->mPosition.z + b->mOffset.z, b->mSize.z, a->mPosition.z + a->mOffset.z, a->mSize.z);
    if (0.0f == z) {
        return 0;
    }
    wayX = ABS(x);
    wayZ = ABS(z);
    if (wayX <= wayZ) {
        b->mPush->mStep.x = -x * share;
        a->mPush->mStep.x = x * (1.0f - share);
    } else {
        b->mPush->mStep.z = -z * share;
        a->mPush->mStep.z = z * (1.0f - share);
    }
    return 1;
}

void TargetsTouch(Target* a, Target* b) {
    b->mTouch->mOther = a->mTouch;
    a->mTouch->mOther = b->mTouch;
}

void TargetForget(Target* target) {
    TargetDamage* damage;

    target->mHit &= ~1;
    target->mKind = 0;
    damage = target->mDamage;
    if (damage != NULL) {
        damage->x00_ = lbl_7F493220;
        damage->mForce = 0;
    }
}

void TargetForgetPush(Target* target) {
    if (target->mPush != NULL) {
        target->mHit &= ~4;
        target->mPush->mStep = lbl_7F493220;
    }
}

void TargetHide(Target* target) {
    target->mFlags |= kTargetOff;
}

void TargetShow(Target* target) {
    target->mFlags &= ~kTargetOff;
}

void TargetMiddle(Vec4* to, Target* target) {
    Vec4 offset;

    if (target->mFlags & kTargetTurned) {
        MatrixApply(&target->mMatrix, &target->mOffset, &offset);
    } else {
        offset = target->mOffset;
    }
    PSVEC4Add(&target->mPosition, &offset, to);
}

void TargetForgetKind(Target* attack, Target* target) {
    if (target->mKind == attack->mKind) {
        TargetForget(target);
    }
    target->mKind &= ~attack->mKind;
}

s32 TargetsAreApart(Target* a, Target* b, s32 r5, s32 r6, s32 r7) {
    Vec4 from, to;

    TargetMiddle(&from, a);
    TargetMiddle(&to, b);
    return fn_7F10B744(gShownGrounds, &from, &to, r5, r6, r7) != 0;
}

#define ALONG(n)                            \
    a = from->n;                            \
    b = to->n;                              \
    size = (a - b) / 2.0f;                  \
    box->mPosition.n = (a + b) / 2.0f;      \
    box->mSize.n = ABS(size)

static void BoxAround(const Vec4* from, const Vec4* to, Target* box) {
    f32 size, a, b;

    ALONG(x);
    ALONG(y);
    ALONG(z);
    box->mOffset = lbl_7F493220;
}

/* Where a line enters a box that isn't turned: tries the sides across x, then y, then z. Several of the comparisons that choose the
 * normal have the wrong numbers in them (y for z, x for y): they are the game's. */
static s32 LineMeetsBox(Vec4* from, Vec4* to, Target* box, Vec4* hit) {
    f32 x = box->mPosition.x + box->mOffset.x;
    f32 y = box->mPosition.y + box->mOffset.y;
    f32 z = box->mPosition.z + box->mOffset.z;
    f32 sizeX = box->mSize.x;
    f32 sizeY = box->mSize.y;
    f32 sizeZ = box->mSize.z;
    f32 dx, dz, dy, atX, atY, atZ, fromX, fromY, fromZ, toX, toY, toZ;

    sWork.mNormal = lbl_7F493220;
    fromX = from->x;
    toX = to->x;
    dx = toX - fromX;
    if (0.0f != dx) {
        if (x < fromX) {
            atX = x + sizeX;
            if (atX > fromX) {
                atX = fromX;
            }
        } else {
            atX = x - sizeX;
            if (atX < fromX) {
                atX = fromX;
            }
        }
        atY = from->y + (to->y - from->y) * (atX - fromX) / dx;
        if (!(atY < y - sizeY) && !(atY > y + sizeY)) {
            atZ = from->z + (to->z - from->z) * (atX - fromX) / dx;
            if (!(atZ < z - sizeZ) && !(atZ > z + sizeZ)) {
                hit->x = atX;
                hit->y = atY;
                hit->z = atZ;
                if (atX == x - sizeX) {
                    sWork.mNormal.x = 1.0f;
                } else if (atX == x + sizeX) {
                    sWork.mNormal.x = -1.0f;
                } else if (atY == y + sizeY) {
                    sWork.mNormal.y = 1.0f;
                } else if (atY == y - sizeY) {
                    sWork.mNormal.y = -1.0f;
                } else if (atZ == y + sizeZ) {
                    sWork.mNormal.z = 1.0f;
                } else if (atZ == y - sizeZ) {
                    sWork.mNormal.z = -1.0f;
                }
                return 1;
            }
        }
    }
    fromY = from->y;
    toY = to->y;
    dy = toY - fromY;
    if (0.0f != dy) {
        if (y < fromY) {
            atY = y + sizeY;
            if (atY > fromY) {
                atY = fromY;
            }
        } else {
            atY = y - sizeY;
            if (atY < fromY) {
                atY = fromY;
            }
        }
        atZ = from->z + (to->z - from->z) * (atY - fromY) / dy;
        if (!(atZ < z - sizeZ) && !(atZ > z + sizeZ)) {
            atX = from->x + (to->x - from->x) * (atY - fromY) / dy;
            if (!(atX < x - sizeX) && !(atX > x + sizeX)) {
                hit->y = atY;
                hit->z = atZ;
                hit->x = atX;
                if (atY == y - sizeY) {
                    sWork.mNormal.y = 1.0f;
                } else if (x == x + sizeY) {
                    sWork.mNormal.y = -1.0f;
                } else if (atZ == y + sizeZ) {
                    sWork.mNormal.z = 1.0f;
                } else if (atZ == y - sizeZ) {
                    sWork.mNormal.z = -1.0f;
                } else if (atX == y + sizeX) {
                    sWork.mNormal.x = 1.0f;
                } else if (atX == y - sizeX) {
                    sWork.mNormal.x = -1.0f;
                }
                return 1;
            }
        }
    }
    fromZ = from->z;
    toZ = to->z;
    dz = toZ - fromZ;
    if (0.0f != dz) {
        if (z < fromZ) {
            atZ = z + sizeZ;
            if (atZ > fromZ) {
                atZ = fromZ;
            }
        } else {
            atZ = z - sizeZ;
            if (atZ < fromZ) {
                atZ = fromZ;
            }
        }
        atX = from->x + (to->x - from->x) * (atZ - fromZ) / dz;
        if (!(atX < x - sizeX) && !(atX > x + sizeX)) {
            atY = from->y + (to->y - from->y) * (atZ - fromZ) / dz;
            if (!(atY < y - sizeY) && !(atY > y + sizeY)) {
                hit->z = atZ;
                hit->x = atX;
                hit->y = atY;
                if (atZ == z - sizeZ) {
                    sWork.mNormal.z = 1.0f;
                } else if (x == z + sizeZ) {
                    sWork.mNormal.z = -1.0f;
                } else if (atX == x + sizeX) {
                    sWork.mNormal.x = 1.0f;
                } else if (atX == x - sizeX) {
                    sWork.mNormal.x = -1.0f;
                } else if (atY == y + sizeY) {
                    sWork.mNormal.y = 1.0f;
                } else if (atY == y - sizeY) {
                    sWork.mNormal.y = -1.0f;
                }
                return 1;
            }
        }
    }
    return 0;
}

static s32 SpansMeet(f32 a, f32 sizeA, f32 b, f32 sizeB);

/* neither of them turned */
static s32 BoxesMeet(Target* a, Target* b) {
    s32 meet = 0;

    if (SpansMeet(a->mPosition.x + a->mOffset.x, a->mSize.x, b->mPosition.x + b->mOffset.x, b->mSize.x)
        && SpansMeet(a->mPosition.y + a->mOffset.y, a->mSize.y, b->mPosition.y + b->mOffset.y, b->mSize.y)
        && SpansMeet(a->mPosition.z + a->mOffset.z, a->mSize.z, b->mPosition.z + b->mOffset.z, b->mSize.z)) {
        meet = 1;
    }
    return meet;
}

static s32 SpansMeet(f32 a, f32 sizeA, f32 b, f32 sizeB) {
    s32 meet = 0;
    f32 size = sizeA + sizeB;

    if (a - size <= b && b - size <= a) {
        meet = 1;
    }
    return meet;
}

/* A corner of one is in the other, or an edge of one goes through the other. */
static s32 TurnedBoxesMeet(Target* attack, Target* target, Vec4* middle) {
    Matrix back;
    Vec4 targetMiddle;
    f32 size[4];
    Vec4 point, local, corner, low, high, offset, hit;
    s32 i;
    s32 isTurned = target->mFlags & kTargetTurned;

    targetMiddle = target->mPosition;
    if (isTurned) {
        MatrixApply(&target->mMatrix, &target->mOffset, &offset);
    } else {
        offset = target->mOffset;
    }
    PSVEC4Add(&targetMiddle, &offset, &targetMiddle);
    if (VecDistance(middle, &targetMiddle) > attack->mSize.w + target->mSize.w) {
        return 0;
    }
    high = target->mSize;
    PSVEC4Subtract(&lbl_7F493220, &high, &low);
    MTX44Transpose(&target->mMatrix, &back);
    *(Vec4*)size = attack->mSize;
    size[3] = 1.0f;
    TransformSet(&attack->mMatrix);
    for (i = 0; i < 8; i++) {
        corner.x = i & 1 ? size[0] : -size[0];
        corner.y = i & 2 ? size[1] : -size[1];
        corner.z = i & 4 ? size[2] : -size[2];
        TransformPoints(&corner, &corner, 1);
        PSVEC4Add(middle, &corner, &point);
        PSVEC4Subtract(&point, &targetMiddle, &local);
        local.w = 1.0f;
        point.w = 1.0f;
        MatrixApply(&back, &local, &local);
        if (BoxHolds(&local, &low, &high)) {
            return 1;
        }
        sWork.mCorners[0][i] = local;
    }
    high = attack->mSize;
    PSVEC4Scale(&high, &low, -1.0f);
    MTX44Transpose(&attack->mMatrix, &back);
    *(Vec4*)size = target->mSize;
    size[3] = 1.0f;
    TransformSet(&target->mMatrix);
    for (i = 0; i < 8; i++) {
        corner.x = i & 1 ? size[0] : -size[0];
        corner.y = i & 2 ? size[1] : -size[1];
        corner.z = i & 4 ? size[2] : -size[2];
        TransformPoints(&corner, &corner, 1);
        PSVEC4Add(&targetMiddle, &corner, &point);
        PSVEC4Subtract(&point, middle, &point);
        point.w = 1.0f;
        MatrixApply(&back, &point, &point);
        if (BoxHolds(&point, &low, &high)) {
            return 1;
        }
        sWork.mCorners[1][i] = point;
    }
    sWork.mBox.mOffset = sWork.mBox.mPosition = lbl_7F493220;
    sWork.mBox.mSize = target->mSize;
    for (i = 0; i < 24; i += 2) {
        BoxAround(&sWork.mCorners[0][sEdges[i]], &sWork.mCorners[0][sEdges[i + 1]], &sWork.mEdgeBox);
        if (BoxesMeet(&sWork.mEdgeBox, &sWork.mBox)) {
            if (LineMeetsBox(&sWork.mCorners[0][sEdges[i]], &sWork.mCorners[0][sEdges[i + 1]], &sWork.mBox, &hit)) {
                return 1;
            }
        }
    }
    sWork.mBox.mSize = attack->mSize;
    for (i = 0; i < 24; i += 2) {
        BoxAround(&sWork.mCorners[1][sEdges[i]], &sWork.mCorners[1][sEdges[i + 1]], &sWork.mEdgeBox);
        if (BoxesMeet(&sWork.mEdgeBox, &sWork.mBox)) {
            if (LineMeetsBox(&sWork.mCorners[1][sEdges[i]], &sWork.mCorners[1][sEdges[i + 1]], &sWork.mBox, &hit)) {
                return 1;
            }
        }
    }
    return 0;
}

/* The normal of the side of a box that a place is on (within a millimeter). */
#define FIND_NORMAL(at, lowX, highX, lowY, highY, lowZ, highZ)      \
    if (AbsF((at).x lowX) < 1.0f) {                                 \
        sWork.mNormal.x = 1.0f;                                     \
    } else if (AbsF((at).x highX) < 1.0f) {                         \
        sWork.mNormal.x = -1.0f;                                    \
    } else if (AbsF((at).y lowY) < 1.0f) {                          \
        sWork.mNormal.y = 1.0f;                                     \
    } else if (AbsF((at).y highY) < 1.0f) {                         \
        sWork.mNormal.y = -1.0f;                                    \
    } else if (AbsF((at).z lowZ) < 1.0f) {                          \
        sWork.mNormal.z = 1.0f;                                     \
    } else if (AbsF((at).z highZ) < 1.0f) {                         \
        sWork.mNormal.z = -1.0f;                                    \
    }

static s32 LineMeetsTurnedBox(Target* attack, Target* target) {
    Target box __attribute__((aligned(16)));
    Matrix back;
    Vec4 offset, middle, from, to;
    Matrix* matrix = &target->mMatrix;

    MatrixApply(matrix, &target->mOffset, &offset);
    PSVEC4Add(&target->mPosition, &offset, &middle);
    PSVEC4Subtract(&sWork.mFrom, &middle, &from);
    PSVEC4Subtract(&sWork.mTo, &middle, &to);
    PSMTX44Identity(&back);
    MTX44Transpose(matrix, &back);
    MatrixApply(&back, &from, &from);
    MatrixApply(&back, &to, &to);
    box.mPosition = lbl_7F493220;
    box.mOffset = lbl_7F493220;
    box.mSize = target->mSize;
    BoxAround(&from, &to, &sWork.mLocalLineBox);
    if (!BoxesMeet(&sWork.mLocalLineBox, &box)) {
        return 0;
    }
    if (!LineMeetsBox(&from, &to, &box, &sWork.mLocalHit)) {
        return 0;
    }
    if (attack->mFlags & kTargetWantsNormal) {
        sWork.mNormal = lbl_7F493220;
        FIND_NORMAL(sWork.mLocalHit, + box.mSize.x, - box.mSize.x, + box.mSize.y, - box.mSize.y, + box.mSize.z, - box.mSize.z)
        MatrixApply(matrix, &sWork.mNormal, &sWork.mNormal);
    }
    MatrixApply(matrix, &sWork.mLocalHit, &sWork.mLocalHit);
    PSVEC4Add(&sWork.mLocalHit, &middle, &sWork.mHit);
    return 1;
}

/* 1: the line has its effect on the target now; one that looks for the nearest only remembers it. */
static s32 LineMeetsTarget(Target* attack, Target* target) {
    Vec4 low, high, middle;

    sWork.mHitBefore = sWork.mHit;
    if (target->mFlags & kTargetTurned) {
        if (!LineMeetsTurnedBox(attack, target)) {
            return 0;
        }
    } else {
        if (!BoxesMeet(&sWork.mLineBox, target)) {
            return 0;
        }
        if (!LineMeetsBox(&sWork.mFrom, &sWork.mTo, target, &sWork.mHit)) {
            return 0;
        }
        if (attack->mFlags & kTargetWantsNormal) {
            sWork.mNormal = lbl_7F493220;
            TargetMiddle(&middle, target);
            PSVEC4Subtract(&middle, &target->mSize, &low);
            PSVEC4Add(&middle, &target->mSize, &high);
            FIND_NORMAL(sWork.mHit, - low.x, - high.x, - low.y, - high.y, - low.z, - high.z)
        }
    }
    if (((attack->mFlags & kTargetHasParts) && (target->mFlags & kTargetHasParts) && !(attack->mFlags & kTargetWhole))
        || (target->mFlags & kTargetPartsAlways)) {
        sWork.mHit = sWork.mHitBefore;
        return 1;
    }
    if (!(target->mFlags & kTargetPasses)) {
        if (attack->mFlags & kTargetNearest) {
            BoxAround(&sWork.mFrom, &sWork.mHit, &sWork.mLineBox);
            sWork.mTo = sWork.mHit;
            sWork.mNearestNormal = sWork.mNormal;
            sWork.mNearest = target;
            return 0;
        }
        target->x80_ = sWork.mHit;
        attack->x80_ = sWork.mHit;
        attack->mSize = sWork.mNormal;
        return 1;
    }
    target->x80_ = sWork.mHit;
    sWork.mHit = sWork.mHitBefore;
    return 1;
}

/* The same for a part of a target. */
static s32 LineMeetsPart(Target* attack, Target* target) {
    Vec4 low, high, middle;

    sWork.mHitBefore = sWork.mHit;
    if (target->mFlags & kTargetTurned) {
        if (!LineMeetsTurnedBox(attack, target)) {
            return 0;
        }
    } else {
        if (!BoxesMeet(&sWork.mLineBox, target)) {
            return 0;
        }
        if (!LineMeetsBox(&sWork.mFrom, &sWork.mTo, target, &sWork.mHit)) {
            return 0;
        }
        if (attack->mFlags & kTargetWantsNormal) {
            sWork.mNormal = lbl_7F493220;
            TargetMiddle(&middle, target);
            PSVEC4Subtract(&middle, &target->mSize, &low);
            PSVEC4Add(&middle, &target->mSize, &high);
            FIND_NORMAL(sWork.mHit, - low.x, - high.x, - low.y, - high.y, - low.z, - high.z)
        }
    }
    sPartHit = 1;
    if (!(target->mFlags & kTargetPasses)) {
        if (attack->mFlags & kTargetNearest) {
            BoxAround(&sWork.mFrom, &sWork.mHit, &sWork.mLineBox);
            sWork.mNearest = target;
            sWork.mNearestNormal = sWork.mNormal;
            sWork.mTo = sWork.mHit;
            return 0;
        }
        attack->x80_ = sWork.mHit;
        attack->mSize = sWork.mNormal;
        target->x80_ = sWork.mHit;
        return 1;
    }
    target->x80_ = sWork.mHit;
    sWork.mHit = sWork.mHitBefore;
    return 1;
}

static void TargetHit(Target* attack, Target* target) {
    s32 kinds = attack->mFlags & kTargetKinds;
    s32 noDamage = 0;

    if (!(attack->mFlags & kTargetPasses) || (target->mFlags & kTargetTakesPassing)) {
        target->mHit |= kinds;
        target->mKind |= attack->mKind;
    }
    if (attack->mDamage == NULL) {
        noDamage = 1;
        attack->mDamage = &sNoDamage;
    }
    if (!(target->mFlags & kTargetPasses)) {
        if ((kinds & kTargetTouches) && sPushes) {
            fn_7F0E6B1C(sPushesTurned ? attack : target, sPushesTurned ? target : attack);
        }
        attack->mHit |= kinds;
        if (attack->mFunc != NULL) {
            attack->mFunc(attack, target, attack->mData);
        }
    }
    if (!(attack->mFlags & kTargetPasses) || (target->mFlags & kTargetTakesPassing)) {
        if ((target->mHit & kinds) != 0 && (target->mKind & attack->mKind) != 0) {
            if (target->mFunc != NULL) {
                target->mFunc(attack, target, target->mData);
            }
        }
    }
    if (noDamage == 1) {
        attack->mDamage = NULL;
    }
}

static void TargetsCompare(s32 attackCount, s32 targetCount, Target* attacks, Target* targets);
static s32 TargetKindsMeet(s32 attack, s32 target);
static void AttacksClear(Targets* self);

static void TargetsUpdate(Targets* self) {
    s32 count = self->mAttackCount;

    if (count == 0) {
        return;
    }
    if (fn_7F2BBBE0() || gPause) {
        AttacksClear(self);
        return;
    }
    if (self->mTargetCount != 0) {
        TargetsCompare(count, self->mTargetCount, self->mAttacks, self->mTargets);
    }
    AttacksClear(self);
}

/* While GameStatus(0x2000000), only one named attack and one named target count. */
enum { kOnlyAttack = 0xB23BC2, kOnlyTarget = 0xF6D542 };

static void TargetsCompare(s32 attackCount, s32 targetCount, Target* attacks, Target* targets) {
    Vec4 middle, offset;
    s32 isWhole, hasParts, isOnce;
    Target* lineBox = &sWork.mLineBox;
    s32 isLine;
    Target* attack;
    Target* target;
    Target* nextAttack;
    Target* nextTarget;
    s32 flags;

    nextAttack = attacks->mNext;
    while (nextAttack != NULL) {
        attack = nextAttack;
        nextAttack = nextAttack->mNext;
        if (GameStatus(0x2000000)) {
            if ((attack->mFlags & kTargetNamed) && attack->mName != kOnlyAttack) {
                continue;
            }
            if (!(attack->mFlags & kTargetNamed)) {
                continue;
            }
        }
        flags = attack->mFlags;
        isLine = flags & kTargetLine;
        if (isLine) {
            BoxAround(&attack->mPosition, &attack->mOffset, lineBox);
            sWork.mFrom = attack->mPosition;
            sWork.mHit = sWork.mTo = attack->mOffset;
            sWork.x474_ = 0;
            sWork.mNearest = NULL;
        }
        if (flags & kTargetTurned) {
            MatrixApply(&attack->mMatrix, &attack->mOffset, &offset);
            PSVEC4Add(&attack->mPosition, &offset, &middle);
        } else {
            PSVEC4Add(&attack->mPosition, &attack->mOffset, &middle);
        }
        nextTarget = targets->mNext;
        isWhole = flags & kTargetWhole;
        hasParts = flags & kTargetHasParts;
        isOnce = flags & kTargetOnce;
        while (nextTarget != NULL) {
            target = nextTarget;
            nextTarget = nextTarget->mNext;
            if (GameStatus(0x2000000)) {
                if ((target->mFlags & kTargetNamed) && target->mName != kOnlyTarget) {
                    continue;
                }
                if (!(target->mFlags & kTargetNamed)) {
                    continue;
                }
            }
            if (attack->mFlags & kTargetAimed) {
                if (!(attack->mOnly->mFlags & kTargetOff)) {
                    TargetHit(attack, attack->mOnly);
                }
                break;
            }
            if (!(target->mMap & attack->mMap)) {
                continue;
            }
            if (!(target->mMap & attack->mMap) && (!(target->mMap & gTextureSet) || !(attack->mMap & gTextureSet))) {
                continue;
            }
            if (!(attack->mSide & target->mSide)) {
                continue;
            }
            if (!TargetKindsMeet(flags, target->mFlags)) {
                continue;
            }
            if ((attack->mFlags & kTargetOnlyName) && (attack->mFlags & kTargetNamed)) {
                if (!(target->mFlags & kTargetOnlyName) || !(target->mFlags & kTargetNamed)) {
                    continue;
                }
                if (attack->mName != target->mName) {
                    continue;
                }
            } else {
                if ((target->mFlags & kTargetOnlyName) && (target->mFlags & kTargetNamed)) {
                    continue;
                }
                if ((attack->mFlags & kTargetNamed) && (target->mFlags & kTargetNamed) && attack->mName == target->mName) {
                    continue;
                }
            }
            if (isLine) {
                if (!LineMeetsTarget(attack, target)) {
                    continue;
                }
            } else if ((attack->mFlags & kTargetTurned) || (target->mFlags & kTargetTurned)) {
                if (!TurnedBoxesMeet(attack, target, &middle)) {
                    continue;
                }
            } else {
                if (!BoxesMeet(attack, target)) {
                    continue;
                }
            }
            if (((!isWhole && hasParts) || (target->mFlags & kTargetPartsAlways)) && (target->mFlags & kTargetHasParts) && isLine) {
                TargetParts* parts;

                sPartHit = 0;
                for (parts = target->mParts; parts != NULL; parts = parts->mNext) {
                    if (!(parts->mFlags & kTargetOff)) {
                        Target* part;
                        s32 i;

                        i = parts->mCount;
                        part = parts->mTargets;
                        while (--i >= 0) {
                            if (TargetKindsMeet(flags, part->mFlags)) {
                                if (LineMeetsPart(attack, part)) {
                                    TargetHit(attack, part);
                                }
                            }
                            part++;
                        }
                        if (sPartHit) {
                            break;
                        }
                    }
                }
            } else {
                TargetHit(attack, target);
                if (isOnce) {
                    break;
                }
            }
        }
        if ((flags & kTargetNearest) && sWork.mNearest != NULL) {
            attack->x80_ = sWork.mHit;
            attack->mSize = sWork.mNearestNormal;
            sWork.mNearest->x80_ = sWork.mHit;
            TargetHit(attack, sWork.mNearest);
        }
    }
}

static s32 TargetKindsMeet(s32 attack, s32 target) {
    return target & kTargetOff ? 0 : attack & kTargetKinds & target;
}

/* Attacks count for one frame. */
static void AttacksClear(Targets* self) {
    self->mAttackCount = 0;
    self->mAttacks->mNext = NULL;
    self->mLastAttack = self->mAttacks;
}

static void TargetsEnd(void* self) {
    sTargets = NULL;
}

void* NewTargets(void) {
    Targets* self = ActorNew(10, 0x2000, sizeof(Targets), 0xFE);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TargetsUpdate, TargetsEnd);
        ActorSetGroups(self, 7);
        sTargets = self;
        TargetsReset();
    }
    return self;
}

Target* TargetsFirst(void) {
    if (sTargets == NULL) {
        return NULL;
    }
    return sTargets->mTargets->mNext;
}

void TargetAimAt(Target* attack, Target* target) {
    attack->mFlags |= kTargetAimed;
    attack->mOnly = target;
}

/* r5 is asked for here and in the next one, but both ways are the same. */
void TargetSetSide(Target* target, s32 side, s32 r5) {
    if (r5 == 0) {
        target->mSide = side;
    } else {
        target->mSide = side;
    }
}

void TargetAimAtHeld(struct TargetHolder* holder, Target* attack, s32 r5) {
    Target* target;

    if (r5 == 0) {
        if (holder->x40_ == NULL) {
            return;
        }
        target = holder->x40_->mTarget;
    } else {
        if (holder->x40_ == NULL) {
            return;
        }
        target = holder->x40_->mTarget;
    }
    if (target != NULL) {
        TargetAimAt(attack, target);
        TargetAdd(attack);
    }
}

