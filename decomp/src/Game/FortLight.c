#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/AxisMatrix.h"
#include "Game/FortSpark.h"
#include "Game/PrimMake.h"
#include "Game/BoxSweep.h"
#include "Game/Effects.h"
#include "Game/HitEffects.h"
#include "Game/LampBurst.h"
#include "Game/PutTools.h"
#include "Game/SoundPlace.h"
#include "Game/SparkShower.h"
#include "Game/Target.h"

/* "NewFortLight": a lamp that can be shot out, with a cone of light, a row of glowing sprites and a flare. Whether it is broken is kept in
 * flags of its owner's, so that it stays so. */

enum { kHaloSprites = 6 };

#define kLampBreaks 0x800000004801ELL       /* attacks that leave a hole, */
#define kLampGoesOut 0x800000006805ELL      /* those that put it out, */
#define kLampSwings 0x20040LL               /* and those that push it */

typedef struct FortLight {
    Actor mActor;                           /* 0x000 */
    Target mTarget;                         /* 0x030 */
    TargetDamage mDamage;                   /* 0x0F0 */
    Target mTarget2;                        /* 0x110  an attack that is never added here */
    TargetDamage mDamage2;                  /* 0x1D0 */
    Vec4 mPlace;                            /* 0x1F0 */
    Vec4 mStep;                             /* 0x200 */
    Angles mAngles;                         /* 0x210  65536 is a full turn */
    s16 x218_[2];                           /* 0x218 */
    Object* mVolume;                        /* 0x21C  another model: the light in the air */
    Object* mObject;                        /* 0x220 */
    CollideBox* mBoxes;                     /* 0x224  what splinters bounce on, or NULL */
    Prim* mHalo;                            /* 0x228 */
    Prim* mCone;                            /* 0x22C */
    Model* mModel;                          /* 0x230 */
    Model* mBrokenModel;                    /* 0x234 */
    s32 mMap;                               /* 0x238 */
    s32 mName;                              /* 0x23C */
    s32 mState;                             /* 0x240  0: nothing has hit it, 1: something has, 3: not there; counts down otherwise */
    s32 mIsOff;                             /* 0x244 */
    s32* mFlags;                            /* 0x248  its owner's, and the bits in it: */
    s32 mFlagGone;                          /* 0x24C */
    s32 mFlagOut;                           /* 0x250 */
    s16 mBright;                            /* 0x254 */
    s16 x256_;
    s16 x258_;                              /* 0x258 */
    s16 x25a_;
    s16 x25c_;                              /* 0x25C */
    s16 x25e_;
    Matrix* mParent;                        /* 0x260 */
    Vec4* mOffset;                          /* 0x264  the lamp's place on mParent, or NULL */
    Prim* mFlare;                           /* 0x268 */
    f32 x26c_;                              /* 0x26C */
    u8 mHasTarget;                          /* 0x270 */
    u8 x271_[0xF];
} FortLight;
CHECK_OFFSETOF(FortLight, mPlace, 0x1F0);
CHECK_OFFSETOF(FortLight, mFlags, 0x248);
CHECK_SIZEOF(FortLight, 0x280);

#define HIDE(thing) ((thing)->mFlags |= 0x3000)
#define SHOW(thing) ((thing)->mFlags &= ~0x3000)

static Vec4 sConePoints[4] = {
    {-100.0f, -55.0f, -750.0f, 1.0f}, {-100.0f, -55.0f, 750.0f, 1.0f}, {100.0f, -55.0f, -750.0f, 1.0f}, {100.0f, -55.0f, 750.0f, 1.0f}};
static Vec4 sSize2 = {500.0f, 500.0f, 500.0f, 0.0f};
static Vec4 sBack = {0.0f, 0.0f, -250.0f, 1.0f};
static Vec4 sFront = {0.0f, 0.0f, 250.0f, 1.0f};
static Vec4 sHaloPoint = {0.0f, 0.0f, 0.0f, 1.0f};

static void FortLightPlace(FortLight* self, Matrix* to) {
    MatrixTurnY(&kIdentity, to, 3.1415927f * self->mAngles.y / 32768.0f);
    MatrixTurnX(to, to, 3.1415927f * self->mAngles.x / 32768.0f);
    MatrixTurnZ(to, to, 3.1415927f * self->mAngles.z / 32768.0f);
    if (self->mOffset != NULL) {
        *(Vec*)&to->mRow[3] = *(Vec*)self->mOffset;
        PSMTX44Concat(to, self->mParent, to);
        PSVEC4Subtract(&to->mRow[3], &self->mPlace, &self->mStep);
        self->mPlace = to->mRow[3];
    } else {
        *(Vec*)&to->mRow[3] = *(Vec*)&self->mPlace;
    }
    TargetSetMatrix(&self->mTarget, to, self->mMap);
}

/* An object where the lamp is, in place of an older one or NULL. */
static Object* FortLightMakeObject(FortLight* self, Model* model, Object* old) {
    Object* object = ObjectNew(model, 0x11, 0);

    if (object != NULL) {
        ObjectShow(object);
        FortLightPlace(self, &object->mMatrix);
        if (old != NULL) {
            ObjectHide(old);
            ObjectFree(old);
        }
    }
    return object;
}

static void FortLightGoOut(FortLight* self) {
    LightsPutOut(&self->mPlace, 2000.0f);
    self->mObject = FortLightMakeObject(self, self->mBrokenModel, self->mObject);
    if (self->mCone != NULL) {
        HIDE(self->mCone);
    }
    if (self->mFlare != NULL) {
        HIDE(self->mFlare);
    }
    if (self->mVolume != NULL) {
        HIDE(self->mVolume);
    }
    if (self->mHalo != NULL) {
        HIDE(self->mHalo);
    }
    self->mBright = 0;
    self->x25c_ = 0;
}

static void FortLightHit(Target* attack, Target* target, void* data) {
    FortLight* self = data;

    if (!(target->mHit & 1)) {
        return;
    }
    TargetForget(target);
    if (attack->mKind & kLampBreaks) {
        Matrix matrix;

        gCurrentMap = self->mMap;
        MatrixAlongX(&matrix, &attack->mDamage->x00_, &target->x80_, 1);
        fn_7F1E088C(&matrix);
    }
    if (self->mState == 0 && (attack->mKind & kLampGoesOut)) {
        FortLightGoOut(self);
        NewLampBurst(&self->mPlace, &self->mPlace, self->mMap);
        *self->mFlags |= self->mFlagOut;
        SoundPlayAt(0x1DC, &self->mPlace, 1);
    }
    if (attack->mKind & kLampSwings) {
        self->mState = 1;
        self->mAngles.w = ((Random() & 0x20) - 0x10) * 16;
        self->x218_[0] = ((Random() & 0x10) - 8) * 16;
        PSVEC4Scale(&attack->mDamage->x00_, &self->mStep, 0.05f);
        fn_7F1C7B2C(0, 0x100, 8, &target->x80_);
        NewFortSpark(&target->x80_, &attack->mDamage->x00_, self->mBoxes, kSparkDrops);
        NewSparkShower(&target->x80_, &attack->mDamage->x00_);
        *self->mFlags |= self->mFlagGone;
    }
}

static s32 FortLightInitTargets(FortLight* self, ObjectPart* part, s32 map) {
    Vec4 size;                              /* neither w is set */
    Vec4 middle;
    Target* target = &self->mTarget;

    self->mHasTarget = 1;
    size.x = 0.5f * (part->mModel->mMax.x - part->mModel->mMin.x);
    size.y = 0.5f * (part->mModel->mMax.y - part->mModel->mMin.y);
    size.z = 0.5f * (part->mModel->mMax.z - part->mModel->mMin.z);
    middle.x = 0.5f * (part->mModel->mMax.x + part->mModel->mMin.x);
    middle.y = 0.5f * (part->mModel->mMax.y + part->mModel->mMin.y);
    middle.z = 0.5f * (part->mModel->mMax.z + part->mModel->mMin.z);
    TargetInit(target, 0x2004011, map, 3, &size, &middle);
    TargetSetDamage(target, &self->mDamage, 1, gState->mLife, 0, 0, &lbl_7F493220);
    TargetSetFunc(target, FortLightHit, self);
    TargetAdd(target);
    target = &self->mTarget2;
    TargetInit(target, 0x1000001, self->mMap, 1, &sSize2, &lbl_7F493220);
    TargetSetKind(target, 0x200000000LL);
    TargetSetDamage(target, &self->mDamage2, 1, gState->mLife, 10, 10, &lbl_7F493220);
    return 0;
}

static void FortLightEnd(FortLight* self) {
    if (self->mObject != NULL) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
    if (self->mVolume != NULL) {
        ObjectHide(self->mVolume);
        ObjectFree(self->mVolume);
    }
    if (self->mCone != NULL) {
        PrimDelete(self->mCone);
    }
    if (self->mFlare != NULL) {
        PrimDelete(self->mFlare);
    }
    if (self->mHalo != NULL) {
        PrimDelete(self->mHalo);
    }
    if (self->mHasTarget) {
        TargetEnd(&self->mTarget);
        self->mHasTarget = 0;
    }
}

static void FortLightMessages(FortLight* self);
static void FortLightGlow(FortLight* self);

static void FortLightUpdate(FortLight* self) {
    FortLightMessages(self);
    FortLightGlow(self);
    switch (self->mState) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 4:
        break;
    default:
        self->mState--;
        break;
    }
}

/* The sprites are brighter the more the camera sees the lamp from the side. */
static void FortLightGlow(FortLight* self) {
    PrimSprite* sprite;
    s32 alpha;
    s32 most;
    s32 i;

    if (self->mIsOff == 0 && self->mHalo != NULL) {
        self->mHalo->mBuffer ^= 1;
        sprite = self->mHalo->mVertices[self->mHalo->mBuffer];
        if (!(*self->mFlags & (self->mFlagOut | self->mFlagGone))) {
            Matrix toScreen;
            Vec4 back, front;

            PSMTX44Concat(self->mHalo->mParent, &gChannels[0].mWorldToScreen, &toScreen);
            MatrixApply(&toScreen, &sBack, &back);
            MatrixApply(&toScreen, &sFront, &front);
            if (0.0f == back.w) {
                back.w = 0.00001f;
            }
            if (0.0f == front.w) {
                front.w = 0.00001f;
            }
            alpha = 800.0f * AbsF(back.x / back.w - front.x / front.w);
            alpha = alpha < 8 ? 8 : alpha > 24 ? 24 : alpha;
            most = self->mBright / 4;
            alpha = alpha > most ? most : alpha;
        } else {
            alpha = 0;
        }
        i = kHaloSprites;
        while (--i >= 0) {
            sprite->a = alpha;
            sprite++;
        }
    }
}

static void FortLightMessages(FortLight* self) {
    Message* message;
    s32 count;

    for (count = MessagesFor(self->mName, &message); count > 0; message++, count--) {
        switch (message->mWords[0]) {
        case 2:
            self->mIsOff = 0;
            SHOW(self->mHalo);
            break;
        case 3:
            self->mIsOff = 1;
            HIDE(self->mHalo);
            break;
        case 4:
            ActorEnd(self);
            break;
        }
    }
}

static s32 FortLightInit(FortLight* self, s32 boxes, s32 map, Matrix* parent, Vec4* offset, Vec4* way, s32 model, s32 brokenModel,
                         s32 unused, s32 volume, s32* flags, s32 flagOut, s32 flagGone, s32 flagFlare) {
    Model* file;
    s32 i;

    self->mMap = map;
    self->mParent = parent;
    self->mOffset = offset;
    self->x258_ = (Random() & 0x1000) | 0x20;
    self->mBright = 0x80;
    self->mFlags = flags;
    self->mFlagGone = flagGone;
    self->mFlagOut = flagOut;
    self->mBoxes = NULL;
    self->mBrokenModel = NULL;
    self->mModel = NULL;
    self->mObject = NULL;
    self->mHasTarget = 0;
    if (boxes) {
        if ((self->mBoxes = fn_7F329F4C(boxes)) == NULL) {
            return Complain("No such Brk-Hazard-ID<%d> : NewFortLight\n", boxes);
        }
    }
    if (brokenModel) {
        if ((self->mBrokenModel = ResourceGet(ResourceId(brokenModel, 'k'))) == NULL) {
            return Complain("No KMS<%d> in data.cnf!! : NewFortLight", brokenModel);
        }
    }
    if (model) {
        if ((self->mModel = ResourceGet(ResourceId(model, 'k'))) == NULL) {
            return Complain("No KMS<%d> in data.cnf!! : NewFortLight", model);
        }
    }
    if (!(*flags & flagGone)) {
        self->mState = 0;
        file = *flags & flagOut ? self->mBrokenModel : self->mModel;
        if (file != NULL) {
            if (((self->mObject = FortLightMakeObject(self, file, NULL)) == NULL) < 0) {    /* never: a missing object isn't noticed */
                return -1;
            }
        }
        if (!(*flags & flagOut)) {
            if (self->mObject != NULL) {
                self->mCone = fn_7F33BF18(1, NameHash("lgtcone01_alp"), 0x48, 0x7F7F7F7F);
                if (self->mCone == NULL) {
                    return Complain("No Prim(no memory) : NewFortLight\n");
                }
                self->mCone->mParent = &self->mObject->mMatrix;
                PrimSetBuffers(self->mCone, sConePoints, sConePoints, self->mCone->mVertices[0], self->mCone->mVertices[1]);
            }
            if (volume) {
                file = ResourceGet(ResourceId(volume, 'k'));
                if (file == NULL) {
                    return Complain("No KMS<%d> in data.cnf!! : NewFortLight\n", volume);
                }
                if (((self->mVolume = FortLightMakeObject(self, file, NULL)) == NULL) < 0) {      /* never */
                    return Complain("No Memory for Volume : NewFortLight");
                }
            }
            if (*flags & flagFlare) {
                self->mFlare = fn_7F33BF18(1, 0x952F61, 0x49, 0x3F707F7F);
                if (self->mFlare == NULL) {
                    return Complain("No Prim(no memory) : NewFortLight\n");
                }
                self->mFlare->mPriority = -300;
            }
            self->mHalo = fn_7F33B934(kHaloSprites, 0xBBA1ED, 0x48, 600.0f, 0x1F707F7F);
            if (self->mHalo == NULL) {
                return Complain("No Prim(no memory) : NewFortLight\n");
            }
            if (self->mObject != NULL) {
                self->mHalo->mParent = &self->mObject->mMatrix;
            } else {
                self->mHalo->mParent = self->mParent;
            }
            i = kHaloSprites;
            while (--i >= 0) {
                f32 far = 140.0f + 280.0f * (i - 3);

                sHaloPoint.x = 0.0f;
                sHaloPoint.y = 0.0f;
                sHaloPoint.z = 0.0f;
                if (0.0f != way->x) {
                    sHaloPoint.x = far * way->x;
                }
                if (0.0f != way->y) {
                    sHaloPoint.y = far * way->y;
                }
                if (0.0f != way->z) {
                    sHaloPoint.z = far * way->z;
                }
                sHaloPoint.x += self->mOffset->x;
                sHaloPoint.y += self->mOffset->y;
                sHaloPoint.z += self->mOffset->z;
                self->mHalo->mPoints[0][i] = sHaloPoint;
                self->mHalo->mPoints[1][i] = sHaloPoint;
            }
        }
        if (self->mObject != NULL) {
            if (FortLightInitTargets(self, self->mObject->mParts, map) < 0) {
                return -1;
            }
        }
    } else {
        self->mState = 3;
    }
    if (*flags & (flagGone | flagOut)) {
        LightsPutOut(&self->mPlace, 2000.0f);
    }
    self->mStep = lbl_7F493220;
    self->x26c_ = -44992.0f;
    return 0;
}

/* boxes: a list's number, 0: none. parent, offset: where it hangs. way: of the row of sprites. model, brokenModel, volume: files' names,
 * 0: none. The last three are bits of *flags: it is broken, it is gone, it has a flare. */
static FortLight* NewFortLight(s32 boxes, s32 map, Matrix* parent, Vec4* offset, Vec4* way, s32 model, s32 brokenModel, s32 unused,
                               s32 volume, s32* flags, s32 flagOut, s32 flagGone, s32 flagFlare) {
    FortLight* self = ActorNew(6, 0x2000, sizeof(FortLight), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FortLightUpdate, (ActorFunc)FortLightEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (FortLightInit(self, boxes, map, parent, offset, way, model, brokenModel, unused, volume, flags, flagOut, flagGone,
                          flagFlare) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* The options: f, b flags, p the place, a the way of the sprites */
static s32 FortLightRead(Vec4* place, Vec4* way, s32* flags) {
    s32 at[4];                              /* the last one is never set */

    *flags = ScriptNumber('f', 0);
    *flags |= ScriptNumber('b', 0);
    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), at);
        IntsToVec4(at, place);
    }
    if (ScriptFind('a') != NULL) {
        ScriptInts(ScriptMore(), at);
        IntsToVec4(at, way);
    }
    return 0;
}

static s32 sFlags;                          /* 80581678  these three serve all lamps of the script */
static Vec4 sPlace;                         /* 8058167C */
static Matrix sMatrix;                      /* 8058168C */

/* Only the sprites, without a model. */
void* NewScriptFortLight(s32 name, s32 map) {
    Vec4 way;
    FortLight* self;

    PSMTX44Identity(&sMatrix);
    FortLightRead(&sPlace, &way, &sFlags);
    self = NewFortLight(0, map, &sMatrix, &sPlace, &way, 0, 0, 0, 0, &sFlags, 0, 0, 0);
    if (self != NULL) {
        self->mName = name;
        self->mIsOff = 0;
    }
    return self;
}
