#include "Engine/Actor.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Target.h"
#include "Sdk/MTX.h"

/* Five blasts in a line that go off from both its ends to the middle, and two boxes that hurt what is there. Made by the script. */

typedef struct BlastBox {
    s32 mIsOn;                      /* 0x000  until it has hit something */
    u8 x04_[0xC];
    Target mTarget;                 /* 0x010 */
    TargetDamage mDamage;           /* 0x0D0 */
    Vec4 mPosition;                 /* 0x0F0 */
    Vec4 mSize;                     /* 0x100 */
    u8 x110_[0x10];
} BlastBox;
CHECK_SIZEOF(BlastBox, 0x120);

typedef struct BlastPoint {
    Vec4 mPosition;                 /* 0x00 */
    s32 mTime;                      /* 0x10  the frame it goes off in */
} BlastPoint;
CHECK_SIZEOF(BlastPoint, 0x14);

enum { kBlastPoints = 5 };

typedef struct BlastLine {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    s32 mName;                      /* 0x020 */
    s32 mMap;                       /* 0x024 */
    u8 x28_[0x30];
    Vec4 mPosition;                 /* 0x058 */
    u8 x68_[8];
    BlastBox mBoxes[2];             /* 0x070 */
    BlastPoint mPoints[kBlastPoints];       /* 0x2B0 */
    s32 mTime;                      /* 0x314 */
    s32 mLife;                      /* 0x318 */
    s32 mForce;                     /* 0x31C  the option f */
    s32 mStun;                      /* 0x320  the option d (the name is a guess) */
    u8 x324_[4];
    s32 x328_;                      /* 0x328 */
    Vec4 mDirection;                /* 0x32C  the option D */
    f32 mReach;                     /* 0x33C  the option P (the names of these three are guesses) */
    f32 mSpread;                    /* 0x340  G */
    s32 mSpeed;                     /* 0x344  L */
    u8 x348_[8];
} BlastLine;
CHECK_OFFSETOF(BlastLine, mPoints, 0x2B0);
CHECK_SIZEOF(BlastLine, 0x350);

static void BlastLineStart(BlastLine* self);
static s32 BlastBoxUpdate(BlastBox* box);

static void BlastLineUpdate(BlastLine* self) {
    self->x328_ = 20;
    if (self->mLife != 0) {
        self->mLife--;
        BlastBoxUpdate(&self->mBoxes[0]);
        BlastBoxUpdate(&self->mBoxes[1]);
        BlastLineStart(self);
    } else {
        ActorEnd(self);
    }
}

/* Those whose time has come. */
static void BlastLineStart(BlastLine* self) {
    s32 i;

    for (i = 0; i < kBlastPoints; i++) {
        BlastPoint* point = &self->mPoints[i];

        if (self->mTime == point->mTime) {
            fn_7F229414(&point->mPosition, &self->mDirection, self->mReach, 255, self->mSpeed, self->mSpread, 0.8f);
        }
    }
    self->mTime++;
}

static s32 BlastBoxUpdate(BlastBox* box) {
    if (box->mIsOn) {
        TargetSetPlace(&box->mTarget, &box->mPosition, gCurrentMap);
        TargetAdd(&box->mTarget);
    }
    return box->mIsOn;
}

static void BlastBoxEnd(BlastBox* box) {
    TargetEnd(&box->mTarget);
}

static Vec4 sPush = {0.0f, -100.0f, 0.0f, 0.0f};

static void BlastBoxHit(Target* attack, Target* target, void* data);

static void BlastBoxInit(BlastBox* box, const Vec4* position, const Vec4* size, s32 side, s32 stun, s32 force) {
    Vec4 offset = lbl_7F493220;
    Target* target = &box->mTarget;

    box->mIsOn = 1;
    box->mSize = *size;
    box->mPosition = *position;
    offset.y += box->mSize.y;
    TargetInit(target, 0x1000080, 0, side, &box->mSize, &offset);
    TargetSetKind(target, 0x104000000000LL);
    TargetSetPlace(target, &box->mPosition, gCurrentMap);
    TargetSetDamage(target, &box->mDamage, 0, 255, stun, force, &sPush);
    TargetSetFunc(target, BlastBoxHit, box);
}

/* Nothing is left of what it did. */
static void fn_7F0DC8E0(BlastBox* box, s32 r4, s32 r5, s32 r6) {
}

static void BlastBoxHit(Target* attack, Target* target, void* data) {
    BlastBox* box = data;

    if (box->mIsOn) {
        box->mIsOn = 0;
    }
}

static void BlastLineEnd(BlastLine* self) {
    BlastBoxEnd(&self->mBoxes[0]);
    BlastBoxEnd(&self->mBoxes[1]);
}

static void BlastLinePlace(BlastLine* self, Vec4* from, Vec4* to) {
    BlastPoint* first;
    BlastPoint* last;
    Vec4 step;
    Vec4 at = *from;
    s32 i;

    VecSubtract(to, from, &step);
    PSVEC4Scale(&step, &step, 0.25f);
    for (i = 0; i < kBlastPoints; i++) {
        self->mPoints[i].mPosition = at;
        VecAdd(&at, &step, &at);
    }
    first = &self->mPoints[0];
    last = &self->mPoints[kBlastPoints - 1];
    for (i = 0; i < 3; i++, first++, last--) {
        first->mTime = i;
        last->mTime = i;
    }
}

static void BlastReadVector(Vec4* to) {
    Ints4 v;

    ScriptInts(ScriptMore(), &v.x);
    v.w = 1;
    IntsToVec4(&v.x, to);
}

static s32 BlastLineInit(BlastLine* self, s32 name, s32 map) {
    s32 result = 0;
    Ints4 v;
    Vec4 position;
    Vec4 size;
    Vec4 from;
    Vec4 to;

    self->mName = name;
    self->mMap = map;
    self->mLife = 130;
    self->mTime = 0;
    if (ScriptFind('D') != NULL) {
        ScriptInts(ScriptMore(), &v.x);
        IntsToVec4(&v.x, &self->mDirection);
        self->mDirection.w = 1.0f;
    } else {
        Vec4 down = {0.008f, -1.0f, 0.008f, 0.0f};

        self->mDirection = down;
    }
    self->mReach = ScriptNumber('P', 1200);
    self->mSpread = ScriptNumber('G', 100);
    self->mSpread = self->mSpread / 100.0f;
    self->mSpeed = ScriptNumber('L', 400);
    self->mStun = ScriptNumber('d', 100);
    self->mForce = ScriptNumber('f', 0);
    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), &v.x);
        IntsToVec4(&v.x, &self->mPosition);
        self->mPosition.w = 1.0f;
        IntsToVec4(&v.x, &position);
    } else {
        result = -1;
    }
    if (ScriptFind('t') != NULL) {
        ScriptInts(ScriptMore(), &v.x);
        IntsToVec4(&v.x, &size);
    } else {
        result = -1;
    }
    if (ScriptFind('s') != NULL) {
        BlastReadVector(&from);         /* the first of the three isn't used */
        BlastReadVector(&from);
        BlastReadVector(&to);
        BlastLinePlace(self, &from, &to);
    } else {
        result = -1;
    }
    if (result == 0) {
        BlastBoxInit(&self->mBoxes[0], &position, &size, 1, self->mStun, self->mForce);
        fn_7F0DC8E0(&self->mBoxes[0], 0, 30, 250);
        BlastBoxInit(&self->mBoxes[1], &position, &size, 2, self->mStun, self->mForce);
        fn_7F0DC8E0(&self->mBoxes[1], 0, 250, 30);
    }
    return result;
}

void* NewBlastLine(s32 name, s32 map) {
    BlastLine* self = ActorNew(8, 0x2000, sizeof(BlastLine), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BlastLineUpdate, (ActorFunc)BlastLineEnd);
        if (BlastLineInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
