#include "Engine/Instances.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/Bullet.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/SceneBullet.h"
#include "Game/SceneFx.h"
#include "Game/Walls.h"

/* Grains for a cutscene: small models that fly out of a matrix, fall, and bounce once off a wall or a floor. */
typedef struct Grain {
    Vec4 mPlace;                    /* 0x00 */
    Angles mTurn;                   /* 0x10 */
    Vec4 mSize;                     /* 0x18 */
    Vec4 mVelocity;                 /* 0x28 */
    Angles mSpin;                   /* 0x38 */
    s32 mLife;                      /* 0x40  0: it isn't used */
    s32 mBounces;                   /* 0x44 */
    u8 x48_[4];
} Grain;
CHECK_SIZEOF(Grain, 0x4C);

typedef struct SceneGrains {
    Actor mActor;                   /* 0x00 */
    Matrix* mSource;                /* 0x30  they come from here */
    Matrix mAt;                     /* 0x34  what the scene says; not used */
    Instances* mInstances;          /* 0x74 */
    Grain* mGrains;                 /* 0x78 */
    f32 mFall;                      /* 0x7C */
    f32 mSizeMin, mSizeMax;         /* 0x80 */
    f32 mLifeMin, mLifeMax;         /* 0x88 */
    f32 mSpeedMin, mSpeedMax;       /* 0x90 */
    f32 mTime;                      /* 0x98  since the last ones */
    s32 mCount;                     /* 0x9C */
    s32 mAngleX, mAngleY, xa8_;     /* 0xA0  which way they fly, */
    s32 mSpreadX, mSpreadY, xb4_;   /* 0xAC  and how much it varies */
    s32 mBurst;                     /* 0xB8  how many at once */
    s32 mPeriod;                    /* 0xBC */
    s32 xc0_;
    Vec4 mWidth;                    /* 0xC4  they begin that far away from the source, w isn't used */
    s32 mLeft;                      /* 0xD4  new ones come so long: 300 a second */
} SceneGrains;
CHECK_SIZEOF(SceneGrains, 0xD8);


static void SceneGrainsBurst(SceneGrains* self) {
    s32 i;
    s32 made;
    Grain* grain;
    Vec4 offset = {0.0f, -400.0f, -380.0f, 0.0f};
    Vec4 at;
    Angles way;

    made = 0;
    grain = self->mGrains;
    for (i = 0; i < self->mCount; i++) {
        if (grain->mLife != 0) {
            grain++;
            continue;
        }
        grain->mTurn.x = 2048.0f * Random01();
        grain->mTurn.y = 2048.0f * Random01();
        grain->mTurn.z = 2048.0f * Random01();
        grain->mSize.x = self->mSizeMin + (self->mSizeMax - self->mSizeMin) * Random01();
        grain->mSize.y = self->mSizeMin + (self->mSizeMax - self->mSizeMin) * Random01();
        grain->mSize.z = self->mSizeMin + (self->mSizeMax - self->mSizeMin) * Random01();
        grain->mSize.w = 1.0f;
        grain->mLife = self->mLifeMin + (self->mLifeMax - self->mLifeMin) * Random01();
        grain->mBounces = 0;
        grain->mSpin.x = 16.0f * Random01();
        grain->mSpin.y = 16.0f * Random01();
        grain->mSpin.z = 16.0f * Random01();
        at.x = self->mWidth.x * RandomBothWays();
        at.y = self->mWidth.y * RandomBothWays();
        at.z = self->mWidth.z * RandomBothWays();
        at.w = 1.0f;
        PSVEC4Add(&offset, &at, &at);
        at.w = 1.0f;
        TransformSet(self->mSource);
        TransformPoints(&at, &grain->mPlace, 1);
        way.x = self->mAngleX + (u32)Random() % self->mSpreadX;
        if (way.x >= 0x1000) {
            way.x -= 0x1000;
        }
        way.y = self->mAngleY + (u32)Random() % self->mSpreadY;
        if (way.y >= 0x1000) {
            way.y -= 0x1000;
        }
        way.z = 0;
        TransformSet(self->mSource);
        TransformTurn(&way);
        grain->mVelocity.y = grain->mVelocity.x = 0.0f;
        grain->mVelocity.z = self->mSpeedMin + (self->mSpeedMax - self->mSpeedMin) * Random01();
        grain->mVelocity.w = 0.0f;
        TransformDirections(&grain->mVelocity, &grain->mVelocity, 1);
        grain->mVelocity.w = 0.0f;
        grain++;
        made++;
        if (made >= self->mBurst) {
            break;
        }
    }
}

#define TURN_WRAP(angle)    \
    if (angle >= 0x1000) {  \
        angle -= 0x1000;    \
    }

static void SceneGrainsUpdate(SceneGrains* self) {
    s32 grounds;
    Grain* grain;
    Instances* instances;
    s32 i;
    ControlWall walls[2];
    Vec4 next;
    Vec4 hit;
    Vec4 normal;
    Vec4 step;
    s32 kinds[2];

    if (self->mLeft > 0) {
        self->mLeft -= (gFrameTicks + 1) * 5;
        self->mTime += lbl_7F47E5D0;
        if (self->mTime >= self->mPeriod) {
            self->mTime = 0.0f;
            SceneGrainsBurst(self);
        }
    }
    instances = self->mInstances;
    grain = self->mGrains;
    grounds = MapsGrounds(gTextureSet);
    for (i = 0; i < self->mCount; grain++, i++) {
        if (grain->mLife > 0) {
            grain->mLife = grain->mLife - lbl_7F47E5D0;
            if ((f32)grain->mLife <= 0.0f) {
                grain->mLife = 0;
            }
            instances->mInstances[i].mAlpha = 255;
            grain->mVelocity.y += self->mFall * lbl_7F47E5D0;
            PSVEC4Scale(&grain->mVelocity, &step, lbl_7F47E5D0);
            PSVEC4Add(&grain->mPlace, &step, &next);
            if (grain->mBounces == 0) {
                u16 what = fn_7F10B744(grounds, &grain->mPlace, &next, 5, 0x44, 0x44);

                if ((what & 1) || (what & 2)) {
                    ControlWall* wall;

                    grain->mBounces++;
                    fn_7F10B7C4(&hit);
                    fn_7F10B784(walls, kinds);
                    wall = walls;
                    WallNormal(&normal, wall++);       /* as in Game/Scatter.c */
                    MirrorDirection(&normal, &grain->mVelocity, &grain->mVelocity);
                    step.x = walls[0].z1 - walls[0].z0;
                    step.y = 0.0f;
                    step.z = walls[0].x0 - walls[0].x1;
                    grain->mVelocity.x *= 0.6f;
                    grain->mVelocity.y *= 0.6f;
                    grain->mVelocity.z *= 0.6f;
                    grain->mSpin.x = 64.0f * Random01();
                    grain->mSpin.y = 64.0f * Random01();
                    grain->mSpin.z = 64.0f * Random01();
                }
            }
            PSVEC4Scale(&grain->mVelocity, &step, lbl_7F47E5D0);
            PSVEC4Add(&step, &grain->mPlace, &grain->mPlace);
            /* the game's mistake: the angles are s16, not floats */
            PSVEC4Scale(&grain->mSpin, &step, lbl_7F47E5D0);
            PSVEC4Add(&grain->mTurn, &step, &grain->mTurn);
            TURN_WRAP(grain->mTurn.x);
            TURN_WRAP(grain->mTurn.y);
            TURN_WRAP(grain->mTurn.z);
            TransformMake(&grain->mPlace, &grain->mTurn);
            TransformScale(&grain->mSize);
            TransformGet2(&instances->mInstances[i].mMatrix);
        } else {
            instances->mInstances[i].mAlpha = 0;
        }
    }
}

static void SceneGrainsEnd(SceneGrains* self) {
    if (self->mGrains != NULL) {
        MemoryFreeLater(self->mGrains);
    }
    if (self->mInstances != NULL) {
        InstancesHide(self->mInstances);
        InstancesFree(self->mInstances);
    }
}

static s32 SceneGrainsInit(SceneGrains* self) {
    Model* model;
    s32 i;

    model = ResourceGet(ResourceId(0x613C63, 'k'));
    if (model == NULL) {
        return -1;
    }
    self->mInstances = InstancesNew(model->mLevel->mParts->mMeshes, 2, self->mCount, 0, model);
    if (self->mInstances == NULL) {
        return -1;
    }
    self->mGrains = GV_AllocMemory(self->mCount * sizeof(Grain));
    if (self->mGrains == NULL) {
        return -1;
    }
    InstancesShow(self->mInstances);
    self->mInstances->mGroups = (s32)CurrentTexture(gTextureSet);
    self->mInstances->mFlags &= 0xF;
    self->xc0_ = 0;
    for (i = 0; i < self->mCount; i++) {
        self->mGrains[i].mLife = 0;
        self->mInstances->mInstances[i].mMatrix = kIdentity;
        self->mInstances->mInstances[i].r = 255;
        self->mInstances->mInstances[i].g = 255;
        self->mInstances->mInstances[i].b = 255;
        self->mInstances->mInstances[i].mAlpha = 0;
    }
    return 0;
}

/* 0: some more come out; 0x8000: value is where a matrix is */
static s32 SceneGrainsMessage(SceneGrains* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        fn_7F2666C8(13, self->mSource, 0, 0);
        self->mBurst = 1;
        self->mPeriod = 1;
        self->mTime = 0.0f;
        self->mLifeMin = 200.0f;
        self->mLifeMax = 300.0f;
        self->mSpeedMin = -1.0f;
        self->mSpeedMax = -2.0f;
        self->mLeft = 20;
        self->mAngleX = 0xFFF;
        self->mAngleY = 0xFFF;
        self->xa8_ = 0;
        self->mSpreadX = 2;
        self->mSpreadY = 2;
        self->xb4_ = 1;
        if (self->mSpreadX == 0) {
            self->mSpreadX = 1;
        }
        if (self->mSpreadY == 0) {
            self->mSpreadY = 1;
        }
        SceneGrainsBurst(self);
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneGrains(Matrix* at) {
    SceneGrains* self = ActorNew(8, 0x2000, sizeof(SceneGrains), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneGrainsUpdate, (ActorFunc)SceneGrainsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mSource = at;
        self->mAt = *at;
        self->mCount = 0x200;
        self->mWidth.x = 50.0f;
        self->mWidth.y = 50.0f;
        self->mWidth.z = 50.0f;
        self->mSizeMin = 2.0f;
        self->mSizeMax = 2.0f;
        self->mFall = -0.5f;
        self->mLeft = 0;
        if (SceneGrainsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneGrainsMessage);
    }
    return self;
}
