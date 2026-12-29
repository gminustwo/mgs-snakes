#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Instances.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/NameHash.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Cases.h"
#include "Game/Control.h"
#include "Game/Ground.h"
#include "Game/JeepSnake.h"
#include "Game/Map.h"
#include "Game/MarkList.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The actor of the empty cases (Game/Cases.h). A stage's script makes it, with how many there may be. */

#define PI 3.1415937f
#define ABS(x) ((x) < 0.0f ? -(x) : (x))

enum { kSoundCase = 0x65 };

typedef struct Cases {
    Actor mActor;                   /* 0x000 */
    Instances* mGroups[kCaseModels];    /* 0x030  one for each model */
    s32 x44_[kCaseModels];          /* 0x044 */
    s32 mModelCount;                /* 0x058 */
    s32 mCount;                     /* 0x05C */
    s32 mUsed;                      /* 0x060 */
    s32 mThrown[kCaseKinds];        /* 0x064  how many of each kind so far */
    f32 mShares[kCaseKinds];        /* 0x0A0  from the script, not used here */
    s32 mBoxFrames;                 /* 0x0DC  not 0: cases inside the marked boxes go */
    Case* mCases;                   /* 0x0E0 */
    Case* mNewest;                  /* 0x0E4 */
    Case* mNewestOfKind[kCaseKinds];    /* 0x0E8 */
} Cases;
CHECK_SIZEOF(Cases, 0x124);

static Cases* sCases;               /* 80580230 */

static Vec4 sScales[kCaseKinds] = {
    {1.0f, 1.0f, 1.0f, 0.0f},
    {1.0f, 1.0f, 1.0f, 0.0f},
    {1.0f, 1.0f, 1.0f, 0.0f},
    {1.0f, 1.0f, 1.0f, 0.0f},
    {1.0f, 0.58f, 1.0f, 0.0f},
    {1.0f, 1.0f, 1.0f, 0.0f},
    {1.0f, 0.866f, 1.0f, 0.0f},
    {1.0f, 0.866f, 1.0f, 0.0f},
    {1.0f, 2.0f, 1.0f, 0.0f},
    {1.0f, 1.0f, 1.0f, 0.0f},
    {1.0f, 1.0f, 1.0f, 0.0f},
    {1.0f, 0.866f, 1.0f, 0.0f},
    {1.0f, 1.0f, 1.0f, 0.0f},
    {0.5f, 0.5f, 0.5f, 0.0f},
    {1.0f, 1.0f, 1.0f, 0.0f},
};
static u8 sModels[kCaseKinds] = {0, 0, 0, 1, 1, 1, 1, 1, 1, 2, 1, 1, 3, 1, 4};
static s32 sScalesKind13 = 1;

static Case* CaseTake(s32 kind) {
    Case* found = NULL;
    Case* one;
    Cases* cases = sCases;
    s32 i, most;

    if (cases == NULL) {
        return NULL;
    }
    if (sModels[kind] >= cases->mModelCount) {
        if (sModels[kind] == 3) {
            sModels[kind] = 1;
        } else {
            return NULL;
        }
    }
    if (++cases->mUsed < cases->mCount) {
        one = cases->mCases;
        for (i = 0; i < cases->mCount; i++) {
            if (!(one->mFlags & kCaseIsUsed)) {
                found = one;
                break;
            }
            one++;
        }
    } else {
        one = cases->mCases;
        most = 0x80000000;
        for (i = 0; i < cases->mCount; i++) {
            if (most < one->mTime) {
                found = one;
                most = one->mTime;
            }
            one++;
        }
    }
    if (found == NULL) {
        return NULL;
    }
    found->mNextOfKind = cases->mNewestOfKind[kind];
    cases->mNewestOfKind[kind] = found;
    found->mNext = cases->mNewest;
    cases->mNewest = found;
    cases->mThrown[kind]++;
    found->mFlags = kCaseIsUsed | kCaseMoves;
    return found;
}

Case* CaseNew(s32 kind, Vec4* at, Vec4* velocity, Angles* turn, Angles* spin, s16 frames) {
    Case* self = CaseTake(kind);

    if (self != NULL) {
        self->mAt = *at;
        self->mVelocity = *velocity;
        self->mSpin = *spin;
        self->mTurn = *turn;
        self->mLife = frames;
        self->mTime = 0;
        self->mKind = kind;
        self->mModel = sModels[kind];
    }
    return self;
}

static void CaseSound(Vec4* velocity, s32 sound, Vec4* at, s32 kind) {
    f32 volume = 1.0f;
    f32 speed = VecLength(velocity);

    if (speed >= 40.0f) {
        if (speed <= 160.0f) {
            speed /= 120.0f;
            volume = speed < 0.5f ? 0.5f : speed > 1.0f ? 1.0f : speed;
        }
        volume *= 3.0f;
    } else {
        volume = 0.3f;
    }
    SoundPlayScaled(sound, at, kind, volume);
}

/* Called when there are new boxes (Game/MarkList.h). */
static void CasesLookAtBoxes(Cases* self) {
    if (GameStatus(0x10000000) == 0) {
        self->mBoxFrames = 2;
    }
}

static void CaseScale(Matrix* matrix, s32 kind) {
    if (kind == 13) {
        if (sScalesKind13) {
            PSVEC4Scale(&matrix->mRow[0], &matrix->mRow[0], sScales[kind].x);
            PSVEC4Scale(&matrix->mRow[1], &matrix->mRow[1], sScales[kind].y);
            PSVEC4Scale(&matrix->mRow[2], &matrix->mRow[2], sScales[kind].z);
        }
    } else {
        PSVEC4Scale(&matrix->mRow[1], &matrix->mRow[1], sScales[kind].y);
    }
}

static void CasesUpdate(Cases* self) {
    ControlWall walls[2];
    s32 counts[kCaseModels];
    Instances* groups[kCaseModels];
    Instance* next[kCaseModels];
    Vec4 eye, ahead, to, at, side;
    Vec4* from = &eye;
    s32 kinds[2];
    s32 i, grounds, range;
    Case* one;
    Vec4* velocity;
    s32 hit;
    f32 speed, length, angle;

    grounds = MapsGrounds(gTextureSet);
    self->mBoxFrames--;
    if (self->mBoxFrames < 0) {
        self->mBoxFrames = 0;
    }
    for (i = 0; i < self->mModelCount; i++) {
        counts[i] = 0;
        groups[i] = self->mGroups[i];
        next[i] = groups[i]->mInstances;
        groups[i]->mGroups = (s32)CurrentTexture(gTextureSet);
    }
    eye = gChannels[0].mCamera.mRow[3];
    range = 6000.0f * gChannels[0].mZoom;
    one = self->mCases;
    for (i = 0; i < self->mCount; i++, one++) {
        velocity = &one->mVelocity;
        if (one->mTime != 0x7FFF) {
            one->mTime++;
        }
        if (!(one->mFlags & kCaseIsUsed)) {
            continue;
        }
        if (AbsF(one->mAt.x - from->x) > range || AbsF(one->mAt.y - from->y) > range ||
            AbsF(one->mAt.z - from->z) > range) {
            one->mFlags &= ~kCaseIsUsed;            /* mUsed keeps counting it: the game's mistake */
            continue;
        }
        if (self->mBoxFrames && MarkBoxAt(&one->mAt) >= 0) {
            one->mFlags &= ~kCaseIsUsed;
            self->mUsed--;
            continue;
        }
        if (one->mAt.y > 3500.0f + gSnakePosition.y) {
            one->mFlags &= ~kCaseIsUsed;
            self->mUsed--;
            continue;
        }
        if (one->mTime > one->mLife) {
            one->mFlags |= kCaseIsOld;
        }
        if (one->mFlags & kCaseMoves) {
            velocity->y += kGravity;
            PSVEC4Add(&one->mAt, velocity, &to);
            if (velocity->y < 0.0f) {
                ahead.x = to.x;
                ahead.y = to.y - 10.0f;
                ahead.z = to.z;
            } else {
                ahead.x = to.x;
                ahead.y = 10.0f + to.y;
                ahead.z = to.z;
            }
            hit = fn_7F10B744(grounds, &one->mAt, &ahead, 5, 0x44, 0x844);
            if (hit & 2) {
                fn_7F10B784(walls, kinds);
                /* A floor that isn't level: it bounces off. */
                if (ABS(walls[0].y0 - walls[0].y1) > 0.0 || ABS(walls[0].y0 - walls[0].y2) > 0.0 ||
                    (3.0f != walls[0].mCorners && ABS(walls[0].y0 - walls[0].y3) > 0.0)) {
                    hit = 4;
                    fn_7F10B7C4(&at);
                    to.x = walls[0].x1 - walls[0].x0;
                    to.y = walls[0].y1 - walls[0].y0;
                    to.z = walls[0].z1 - walls[0].z0;
                    side.x = walls[0].x2 - walls[0].x0;
                    side.y = walls[0].y2 - walls[0].y0;
                    side.z = walls[0].z2 - walls[0].z0;
                    fn_7F1156FC(&to, &to, &side);
                    VecNormalize(&to, &to);
                    MirrorDirection(&to, velocity, velocity);
                    PSVEC4Scale(velocity, velocity, 0.5f);
                    if (VecLength(velocity) < 20.0f) {
                        VecNormalize(velocity, velocity);
                        PSVEC4Scale(velocity, velocity, 20.0f);
                        if (VecLength(velocity) < 20.0f) {
                            velocity->y = 20.0f * Random01() + 1.0f;
                        }
                        if (!(Random() >> 8 & 3)) {
                            velocity->x += velocity->y * RandomBothWays();
                            velocity->z += velocity->y * RandomBothWays();
                        }
                    }
                    one->mSpin.x = (Random() & 0x1FF) - 0x100;
                    one->mSpin.y = (Random() & 0x1FF) - 0x100;
                    one->mSpin.z = (Random() & 0x1FF) - 0x100;
                }
            }
            if (hit & 1) {
                CaseSound(velocity, kSoundCase, &one->mAt, 0);
                fn_7F10B7C4(&at);
                fn_7F10B784(walls, kinds);
                to.x = walls[0].z1 - walls[0].z0;
                to.y = 0.0f;
                to.z = walls[0].x0 - walls[0].x1;
                MirrorDirection(&to, velocity, velocity);
                PSVEC4Scale(velocity, velocity, 0.5f);
                one->mAt.x = at.x + velocity->x;
                one->mAt.y = at.y;
                one->mAt.z = at.z + velocity->z;
                one->mSpin.x = (Random() & 0x1FF) - 0x100;
                one->mSpin.y = (Random() & 0x1FF) - 0x100;
                one->mSpin.z = (Random() & 0x1FF) - 0x100;
            }
            if (hit & 2) {
                speed = velocity->y > 0.0f ? velocity->y : -velocity->y;
                fn_7F10B7C4(&at);
                fn_7F10B784(walls, kinds);
                if (speed > 10.0f) {
                    CaseSound(velocity, kSoundCase, &one->mAt, 0);
                }
                if (speed < 2.0f * AbsF(kGravity)) {
                    velocity->x = 0.0f;
                    velocity->y = 0.0f;
                    velocity->z = 0.0f;
                    one->mAt.y = 10.0f + at.y;
                    one->mSpin.x = 0;
                    one->mSpin.y = 0;
                    if (one->mModel == sModels[14]) {
                        one->mSpin.z = 0;
                    } else {
                        one->mSpin.z = 0x400;
                    }
                    one->mTurn.x = 0;
                    one->mTurn.z = 0;
                    one->mFlags &= ~kCaseMoves;
                    if (kinds[0] & 0x20000) {
                        self->mUsed--;
                        one->mFlags &= ~kCaseIsUsed;
                        continue;
                    }
                } else {
                    if (!(Random() >> 8 & 3) && speed > 10.0f) {
                        length = sqrtf(velocity->x * velocity->x + velocity->z * velocity->z);
                        angle = 2.0f * PI * Random01();
                        velocity->x = 0.8f * (length * sinf(angle));
                        velocity->z = 0.8f * (length * cosf(angle));
                    } else {
                        velocity->x *= 0.8f;
                        velocity->z *= 0.8f;
                    }
                    if (!(Random() >> 8 & 0x3F) && speed > 10.0f) {
                        velocity->y = -velocity->y;
                    } else {
                        velocity->y *= -0.5f;
                    }
                    one->mAt.x = at.x;
                    one->mAt.y = 10.0f + (at.y + velocity->y);
                    one->mAt.z = at.z;
                    one->mSpin.x = (Random() & 0x1FF) - 0x100;
                    one->mSpin.y = (Random() & 0x1FF) - 0x100;
                    one->mSpin.z = (Random() & 0x1FF) - 0x100;
                }
            }
            if (hit == 0) {
                one->mAt = to;
            }
            if (one->mSpin.x > 0) {
                one->mSpin.x--;
            } else if (one->mSpin.x < 0) {
                one->mSpin.x++;
            }
            if (one->mSpin.y > 0) {
                one->mSpin.y--;
            } else if (one->mSpin.y < 0) {
                one->mSpin.y++;
            }
            if (one->mSpin.z > 0) {
                one->mSpin.z--;
            } else if (one->mSpin.z < 0) {
                one->mSpin.z++;
            }
            one->mTurn.x += one->mSpin.x;
            one->mTurn.y += one->mSpin.y;
            one->mTurn.z += one->mSpin.z;
        }
        TransformMake(&one->mAt, &one->mTurn);
        TransformGet2(&next[one->mModel]->mMatrix);
        CaseScale(&next[one->mModel]->mMatrix, one->mKind);
        if (one->mKind == 13) {
            JeepSnakeIsThere();
        }
        if (counts[one->mModel] == 0) {
            next[one->mModel]->mAlpha = 0x80;
        }
        counts[one->mModel]++;
        next[one->mModel]++;
    }
    /* A group can't be empty: the one in it isn't seen then. */
    for (i = 0; i < self->mModelCount; i++) {
        groups[i]->mCount = counts[i];
        if (counts[i] == 0) {
            next[i] = groups[i]->mInstances;
            next[i]->mAlpha = 0;
            groups[i]->mCount = 1;
        }
    }
}

static void CasesEnd(Cases* self) {
    s32 i;

    for (i = 0; i < kCaseModels; i++) {
        if (self->mGroups[i] != NULL) {
            InstancesHide(self->mGroups[i]);
            InstancesFree(self->mGroups[i]);
        }
    }
    if (self->mCases != NULL) {
        MemoryFreeLater(self->mCases);
    }
    sCases = NULL;
}

/* color: alpha is the highest byte, red the lowest */
static void CasesSetColor(Instances* group, s32 count, u32 color) {
    Instance* one = group->mInstances;
    s32 i;

    for (i = 0; i < count; i++) {
        one->r = color & 0xFF;
        one->g = color >> 8 & 0xFF;
        one->b = color >> 16 & 0xFF;
        one->mAlpha = color >> 24;
        one++;
    }
}

static s32 CasesInit(Cases* self) {
    s32 names[kCaseModels];
    s32 i, k;
    Instances* group;
    Model* model;
    s32 number;

    names[0] = NameHash("scm_emb");
    names[1] = NameHash("fms_emb");
    names[2] = NameHash("fms_emb");
    names[3] = NameHash("fms_emb");
    names[4] = NameHash("rub_shell_amo");
    self->mModelCount = kCaseModels;
    self->mCount = ScriptNumber('n', 1);
    if (self->mCount == 0) {
        return -1;
    }
    if (ScriptNextOption() != 'r') {
        return -1;
    }
    for (i = 0; i < kCaseKinds; i++) {
        number = ScriptNextNumber();
        self->mThrown[i] = 0;
        self->mShares[i] = (f32)number / (f32)self->mCount;
        self->mNewestOfKind[i] = NULL;
    }
    MarkAdd(CasesLookAtBoxes, self);
    for (i = 0; i < self->mModelCount; i++) {
        model = ResourceGet(ResourceId(names[i], 'k'));
        if (i < 2 && model == NULL) {
            return -1;
        }
        if (i == 2 && model == NULL) {
            model = ResourceGet(ResourceId(names[1], 'k'));
            if (model == NULL) {
                return -1;
            }
        } else if (i == 3 && model == NULL) {
            self->mModelCount = 3;
            break;
        } else if (i == 4 && model == NULL) {
            self->mModelCount = 4;
            break;
        } else if (model == NULL) {
            return -1;
        }
        for (k = 0; k < model->mTurnCount; k++) {
            if (model->mLevel->mParts[k].mMeshes != NULL) {
                group = self->mGroups[i] = InstancesNew(model->mLevel->mParts[k].mMeshes, 2, self->mCount, 0, model);
                if (group == NULL) {
                    return -1;
                }
                CasesSetColor(group, self->mCount, 0x80808080);
                group->mCount = 1;
                group->mInstances[0].mMatrix = kIdentity;
                group->mInstances[0].mAlpha = 0;
                self->x44_[i] = 0;
                InstancesShow(group);
            }
        }
    }
    self->mCases = GV_AllocMemory(self->mCount * sizeof(Case));
    memset(self->mCases, 0, self->mCount * sizeof(Case));
    return 0;
}

/* The script's command: 'n' how many cases, 'r' fifteen numbers, one for each kind. */
s32 CasesCommand(char* at) {
    Cases* self;

    if (sCases != NULL) {
        return 1;
    }
    self = ActorNew(9, 0x2000, sizeof(Cases), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CasesUpdate, (ActorFunc)CasesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (CasesInit(self) < 0) {
            ActorEnd(self);
            return 0;
        }
        sCases = self;
    }
    return (s32)self;
}
