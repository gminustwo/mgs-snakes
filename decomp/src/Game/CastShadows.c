#include "Game/CastShadows.h"
#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Shadow.h"
#include "Engine/View.h"
#include "Engine/gcn_dgd.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Runtime/String.h"
#include "Sdk/OS.h"

/* Everybody's shadow. In a stage all shadows fall in one direction; in a cutscene each comes from the lamp that is brightest where he
 * stands, and fades out and in again when that changes. */

enum { kCastShadows = 64 };
enum { kSteady = 0, kFadesOut = 1, kFadesIn = 2, kFull = 0x20 };
enum { kRampSize = 256 };

typedef struct CastShadow {
    s32 mName;                      /* 0x000  whose it is, 0: free */
    Object* mObject;                /* 0x004 */
    s32 mStrength;                  /* 0x008  up to kFull */
    s32 mPhase;                     /* 0x00C */
    f32 mPower;                     /* 0x010 */
    s32 mSpeed;                     /* 0x014  of the fading */
    s32 mLight;                     /* 0x018  the address of LightBrightest's light, 0: none */
    Vec4 mLightPlace;               /* 0x01C */
    Shadow mShadow;                 /* 0x02C */
    s32 mLampKind;                  /* 0x178  1: shines everywhere, 2: has a direction */
    Vec4 mLampPlace;                /* 0x17C  a lamp of its own */
    Vec4 mLampDirection;            /* 0x18C */
    s32 mLampReach;                 /* 0x19C  -1: it has none */
    f32 mLampInner;                 /* 0x1A0  cosines, as a SpotLight's */
    f32 mLampOuter;                 /* 0x1A4 */
    u8 mIsFixed;                    /* 0x1A8  1: always as dark as mDark says */
    u8 mDark;                       /* 0x1A9 */
    Object* mModel;                 /* 0x1AC  a simpler model to make the shadow with, or NULL */
    s32 x1b0_;
} CastShadow;
CHECK_SIZEOF(CastShadow, 0x1B4);

typedef struct CastShadows {
    Actor mActor;                   /* 0x0000 */
    s32 mName;                      /* 0x0030 */
    s32 mMaps;                      /* 0x0034 */
    s32 mUsesLamps;                 /* 0x0038 */
    s32 mDark;                      /* 0x003C */
    f32 mDistance;                  /* 0x0040  how far away the light is, without lamps */
    s32 mHasDirection;              /* 0x0044 */
    Vec4 mDirection;                /* 0x0048 */
    CastShadow mShadows[kCastShadows];      /* 0x0058 */
    f32 mNear, mFar;                /* 0x6D58  what the ramp was made for */
    GXTexObj mRamp;                 /* 0x6D60 */
    u16* mRampPixels;               /* 0x6D80 */
} CastShadows;
CHECK_SIZEOF(CastShadows, 0x6D84);

extern f32 gVuAcc;

static CastShadows* sCastShadows;
static s32 sHasLamp;
static Vec4 sLampDirection;
static Vec4 sLampPlace;
Mtx gShadowRampMatrix;
static ShadowLight sLights[1];

static void CastShadowLookAt(Matrix* to, Vec4* from, Vec4* at) {
    Mtx matrix;
    Vec up = {0.0f, 1.0f, 0.0f};
    Vec4 moved;

    if (from->x == 0.0f && from->y == 0.0f && from->z == 0.0f) {
        moved = *from;
        moved.z += 1.0f;
        from = &moved;
    }
    C_MTXLookAt(matrix, (Vec*)from, &up, (Vec*)at);
    fn_7F114E84(matrix, to);
}

static CastShadow* CastShadowAdd(CastShadows* self, s32 name) {
    CastShadow* shadow = self->mShadows;
    s32 i;

    for (i = 0; i < kCastShadows; i++, shadow++) {
        if (shadow->mName == 0) {
            shadow->mName = name;
            memset(shadow->mShadow.mMore, 0, sizeof(shadow->mShadow.mMore));
            shadow->mLampReach = -1;
            return shadow;
        }
    }
    return NULL;
}

static void CastShadowRemove(CastShadow* shadow) {
    shadow->mName = 0;
    ShadowHide(&shadow->mShadow);
}

static CastShadow* CastShadowFind(CastShadows* self, s32 name) {
    CastShadow* shadow = self->mShadows;
    s32 i;

    for (i = 0; i < kCastShadows; i++, shadow++) {
        if (shadow->mName == name) {
            return shadow;
        }
    }
    return NULL;
}

static Control* CastShadowControl(CastShadows* self, u32 name) {
    Control* found;
    Control** control = gControls;
    s32 i;

    for (i = 0; i < gControlCount; i++, control++) {
        found = *control;
        if (found->mName == name && found->mMapBit & self->mMaps) {
            return found;
        }
    }
    return NULL;
}

static void CastShadowLeaveGroup(CastShadows* self, s32 name, s32 group) {
    CastShadow* shadow = CastShadowFind(self, name);
    s32 i;

    if (shadow != NULL) {
        for (i = 0; i < kShadowGroups; i++) {
            if (shadow->mShadow.mGroups[i] == group) {
                shadow->mShadow.mGroups[i] = 0;
                break;
            }
        }
    }
}

/* isOnly: he himself isn't drawn into his shadow's picture otherwise (a guess). model: a simpler one, 0: none. */
static void CastShadowStart(CastShadows* self, s32 name, s32 group, s32 isOnly, s32 model) {
    Control* control = CastShadowControl(self, name);
    Body* body;
    CastShadow* shadow;
    s32 i;

    if (control == NULL) {
        return;
    }
    body = control->mBody;
    if (body == NULL) {
        return;
    }
    shadow = CastShadowFind(self, name);
    if (shadow != NULL) {
        for (i = 0; i < kShadowGroups; i++) {
            if (shadow->mShadow.mGroups[i] == group) {
                break;
            }
            if (shadow->mShadow.mGroups[i] == 0) {
                shadow->mShadow.mGroups[i] = group;
                break;
            }
        }
        if (self->mUsesLamps == 0) {
            shadow->mPhase = kFadesIn;
        }
        return;
    }
    shadow = CastShadowAdd(self, name);
    if (shadow == NULL) {
        return;
    }
    shadow->mModel = NULL;
    shadow->mObject = body->mObject;
    if (model != 0) {
        Model* file = ResourceGet(ResourceId(model, 'k'));

        if (file != NULL) {
            shadow->mModel = ObjectNew(file, 0x20, 0);
            if (body->mObject->mShadow != NULL) {
                ObjectFree(body->mObject->mShadow);
                body->mObject->mShadow = NULL;
            }
            if (shadow->mModel->mModel->mSkeleton <= body->mObject->mModel->mSkeleton) {
                body->mObject->mShadow = shadow->mModel;
            }
            ObjectSetShadow(body->mObject, shadow->mModel);
            if (body->mObject->mShadow == NULL) {
                ObjectFree(shadow->mModel);
            }
        }
    }
    shadow->mShadow.mObject = body->mObject;
    if (isOnly) {
        body->mObject->mFlags |= kObjectCastsShadow;
        body->mObject->mFlags |= 0x80;
    }
    shadow->mShadow.mGroups[0] = group;
    shadow->mShadow.mReach = 16000.0f;
    shadow->mShadow.mColor = 0x80808080;
    if (self->mUsesLamps == 0) {
        shadow->mPhase = kFadesIn;
        shadow->mStrength = 0;
        shadow->mSpeed = 2;
    } else {
        shadow->mPhase = kFadesOut;
        shadow->mStrength = 1;
        shadow->mSpeed = 2;
    }
    ShadowShow(&shadow->mShadow);
}

static void CastShadowJoin(CastShadows* self, s32 name, s32 other) {
    CastShadow* shadow = CastShadowFind(self, name);
    CastShadow* to;
    s32 i;

    if (shadow != NULL && (to = CastShadowFind(self, other)) != NULL) {
        for (i = 0; i < kShadowMore; i++) {
            if (to->mShadow.mMore[i] == NULL) {
                to->mShadow.mMore[i] = shadow->mObject;
                shadow->mObject->mFlags &= ~kObjectCastsShadow;
                break;
            }
        }
    }
}

static void CastShadowPart(CastShadows* self, s32 name, s32 other) {
    CastShadow* shadow = CastShadowFind(self, name);
    CastShadow* from;
    s32 i;

    if (shadow != NULL && (from = CastShadowFind(self, other)) != NULL) {
        for (i = 0; i < kShadowMore; i++) {
            if (from->mShadow.mMore[i] == shadow->mObject) {
                from->mShadow.mMore[i] = NULL;
                shadow->mObject->mFlags |= kObjectCastsShadow;
                break;
            }
        }
    }
}

static void CastShadowSetDark(CastShadows* self, s32 name, u8 dark) {
    CastShadow* shadow = CastShadowFind(self, name);

    if (shadow != NULL) {
        shadow->mIsFixed = 1;
        shadow->mDark = dark;
    }
}

static void CastShadowSetPlace(CastShadows* self, s32 name, Vec4* place, Vec4* direction) {
    CastShadow* shadow = CastShadowFind(self, name);

    if (shadow != NULL) {
        shadow->mLampPlace = *place;
        shadow->mLampDirection = *direction;
        VecNormalize(&shadow->mLampDirection, &shadow->mLampDirection);
    }
}

/* place and direction may be NULL: as they are. inner, outer: 4096 is 1 */
static void CastShadowSetLamp(CastShadows* self, s32 name, s32 kind, Vec4* place, Vec4* direction, s32 reach, s32 inner, s32 outer) {
    CastShadow* shadow = CastShadowFind(self, name);

    if (shadow != NULL) {
        shadow->mLampKind = kind;
        if (place != NULL) {
            shadow->mLampPlace = *place;
        }
        if (direction != NULL) {
            shadow->mLampDirection = *direction;
        }
        VecNormalize(&shadow->mLampDirection, &shadow->mLampDirection);
        shadow->mLampReach = reach;
        shadow->mLampInner = inner / 4096.0f;
        shadow->mLampOuter = outer / 4096.0f;
    }
}

static void CastShadowStop(CastShadows* self, s32 name) {
    CastShadow* shadow = CastShadowFind(self, name);

    if (shadow != NULL) {
        if (gSnakeControl != NULL && shadow->mName == gSnakeControl->mName) {
            lbl_80580A1C = 0;
            lbl_80580A18 = sLights;
            sLights[0].mPosition = (Vec4){0.0f, 0.0f, 0.0f, 0.0f};
            sLights[0].mDirection = (Vec4){0.0f, 0.0f, 0.0f, 0.0f};
            sLights[0].mKind = 0;
            sLights[0].x20_ = 0;
            sLights[0].mZoom = 0.0f;
            sLights[0].mRadius = 0.0f;
        }
        CastShadowRemove(shadow);
    }
}

INLINE f32 VuMadd(f32 a, f32 b) {
    return gVuAcc + a * b;
}

static void ShadowRampSetDepth(void);

static void CastShadowsUpdate(CastShadows* self) {
    s32 i;
    s32 count;
    CastShadow* shadow;
    Object* object;
    s32 light;
    s32 dark;
    Vec4 lampPlace;
    Vec4 lampDirection;
    Vec4 way;
    Vec4 place;
    Vec4 seen;
    Vec4 toIt;
    Vec4 target;
    Message* message;
    f32 power;

    count = MessagesFor(self->mName, &message);
    if (count > 0) {
        message += count - 1;
        for (; count > 0; count--, message--) {
            s32* words = message->mWords;

            switch (words[0]) {
            case 0:
            case 2:
                if (message->mWordCount == 2) {
                    CastShadowStart(self, words[1], 0, words[0] == 2, 0);
                } else {
                    CastShadowStart(self, words[1], words[2], words[0] == 2, 0);
                }
                break;
            case 1:
                if (self->mUsesLamps == 0) {
                    CastShadow* found;

                    found = CastShadowFind(self, words[1]);
                    if (found == NULL) {
                        return;
                    }
                    found->mPhase = kFadesOut;
                } else {
                    CastShadowStop(self, words[1]);
                }
                break;
            case 3:
                self->mDirection.x = message->mWords[1];
                self->mDirection.y = message->mWords[2];
                self->mDirection.z = message->mWords[3];
                VecNormalize(&self->mDirection, &self->mDirection);
                break;
            case 4:
                CastShadowJoin(self, words[1], words[2]);
                break;
            case 5:
                CastShadowPart(self, words[1], words[2]);
                break;
            case 6:
                lampPlace.x = words[3];
                lampPlace.y = words[4];
                lampPlace.z = words[5];
                lampDirection.x = words[6] - words[3];
                lampDirection.y = words[7] - words[4];
                lampDirection.z = words[8] - words[5];
                CastShadowSetLamp(self, words[1], words[2], &lampPlace, &lampDirection, words[9], words[10], words[11]);
                break;
            case 7:
                CastShadowLeaveGroup(self, words[1], words[2]);
                break;
            }
        }
    }
    if (self->mNear != gViewNear || self->mFar != gViewFar) {
        ShadowRampSetDepth();
        self->mNear = gViewNear;
        self->mFar = gViewFar;
    }
    shadow = self->mShadows;
    for (i = kCastShadows; i > 0; i--, shadow++) {
        if (shadow->mName == 0) {
            continue;
        }
        if (CastShadowControl(self, shadow->mName) == NULL) {
            CastShadowStop(self, shadow->mName);
            continue;
        }
        object = shadow->mObject;
        if (self->mUsesLamps == 0) {
            way.x = gDefaultLight.mRow[0].x;
            way.y = gDefaultLight.mRow[1].x;
            way.z = gDefaultLight.mRow[2].x;
            way.w = 1.0f;
            if (self->mHasDirection) {
                way = self->mDirection;
            }
            VecNormalize(&way, &way);
            CastShadowLookAt(&shadow->mShadow.mMatrix, &lbl_7F493220, &way);
            shadow->mShadow.mMatrix.mRow[3].x = object->mMatrix.mRow[3].x - way.x * self->mDistance;
            shadow->mShadow.mMatrix.mRow[3].y = object->mMatrix.mRow[3].y - way.y * self->mDistance;
            shadow->mShadow.mMatrix.mRow[3].z = object->mMatrix.mRow[3].z - way.z * self->mDistance;
            switch (shadow->mPhase) {
            case kSteady:
                break;
            case kFadesOut:
                if ((shadow->mStrength -= shadow->mSpeed) < 0) {
                    shadow->mStrength = 0;
                    CastShadowRemove(shadow);
                    continue;
                }
                break;
            case kFadesIn:
                if ((shadow->mStrength += shadow->mSpeed) >= kFull) {
                    shadow->mPhase = kSteady;
                    shadow->mStrength = kFull;
                }
                break;
            }
            shadow->mShadow.mColor = (shadow->mShadow.mColor & 0xFFFFFF) | (shadow->mStrength * self->mDark / kFull) << 24;
            if (gSnakeControl != NULL && shadow->mName == gSnakeControl->mName) {
                lbl_80580A1C = 1;
                lbl_80580A18 = sLights;
                sLights[0].mDirection = way;
                sLights[0].mKind = 1;
                sLights[0].x20_ = 0;
                sLights[0].mZoom = 0.0f;
                sLights[0].mRadius = 5000.0f;
            }
        } else {
            Vec4 unused;

            place = lbl_7F493220;
            toIt = lbl_7F493220;
            unused = lbl_7F493220;
            power = 0.0f;
            if (shadow->mLampReach != -1) {
                f32 length, rest;

                place = shadow->mLampPlace;
                toIt.x = object->mMatrix.mRow[3].x - shadow->mLampPlace.x;
                toIt.y = object->mMatrix.mRow[3].y - shadow->mLampPlace.y;
                toIt.z = object->mMatrix.mRow[3].z - shadow->mLampPlace.z;
                length = sqrtf(toIt.x * toIt.x + toIt.y * toIt.y + toIt.z * toIt.z);
                if (length < 1.0f) {
                    length = 1.0f;
                }
                rest = shadow->mLampReach - length;
                if (rest < 0.0f) {
                    rest = 0.0f;
                }
                power = rest / shadow->mLampReach;
                if (shadow->mLampKind == 1) {
                    power *= 2.25f;
                } else if (shadow->mLampKind == 2) {
                    f32 cosine, part;

                    VecNormalize(&toIt, &toIt);
                    cosine = PSVECDotProduct(&toIt, &shadow->mLampDirection);
                    if (cosine >= shadow->mLampInner) {
                        part = 1.0f;
                    } else if (cosine >= shadow->mLampOuter) {
                        part = (cosine - shadow->mLampOuter) / (shadow->mLampInner - shadow->mLampOuter);
                    } else {
                        part = 0.0f;
                    }
                    light = 0;          /* with the other kind it is the one of the shadow before: the game's mistake */
                    power = power * (1.5f * (1.5f * part));
                }
            } else {
                light = (s32)LightBrightest(&place, &toIt, &power, &object->mMatrix.mRow[3], 0);
                if (light == 0) {
                    place = shadow->mLightPlace;
                    toIt.x = object->mMatrix.mRow[3].x - shadow->mLightPlace.x;
                    toIt.y = object->mMatrix.mRow[3].y - shadow->mLightPlace.y;
                    toIt.z = object->mMatrix.mRow[3].z - shadow->mLightPlace.z;
                    power = 0.0f;
                    shadow->mSpeed = 2;
                }
            }
            place.w = 1.0f;
            toIt.w = 1.0f;
            seen = place;
            if (shadow->mPhase != kFadesOut && shadow->mLight != light) {
                shadow->mPhase = kFadesOut;
            }
            switch (shadow->mPhase) {
            case kSteady:
                shadow->mSpeed = 4;
                break;
            case kFadesOut:
                if ((shadow->mStrength -= shadow->mSpeed) < 0) {
                    shadow->mPhase = kFadesIn;
                    shadow->mLight = light;
                    shadow->mLightPlace = place;
                    shadow->mPower = power;
                    shadow->mStrength = 0;
                } else {
                    light = shadow->mLight;
                    place = shadow->mLightPlace;
                    toIt.x = object->mMatrix.mRow[3].x - place.x;
                    toIt.y = object->mMatrix.mRow[3].y - place.y;
                    toIt.z = object->mMatrix.mRow[3].z - place.z;
                }
                break;
            case kFadesIn:
                if ((shadow->mStrength += shadow->mSpeed) >= kFull) {
                    shadow->mPhase = kSteady;
                    shadow->mStrength = kFull;
                }
                break;
            }
            way = toIt;
            target.x = object->mMatrix.mRow[3].x;
            target.y = object->mMatrix.mRow[3].y;
            target.z = object->mMatrix.mRow[3].z;
            target.w = object->mMatrix.mRow[3].w;
            CastShadowLookAt(&shadow->mShadow.mMatrix, &place, &target);
            place.x -= object->mMatrix.mRow[3].x;
            place.y -= object->mMatrix.mRow[3].y;
            place.z -= object->mMatrix.mRow[3].z;
            gVuAcc = place.x * place.x;
            gVuAcc += place.y * place.y;
            shadow->mShadow.mZoom = SqrtAbs(VuMadd(place.z, place.z)) / 1500.0f;
            shadow->mShadow.mDirection = seen;
            if (shadow->mIsFixed == 1) {
                dark = shadow->mDark;
                shadow->mShadow.mColor = (shadow->mShadow.mColor & 0xFFFFFF) | dark << 24;
            } else {
                dark = power * (shadow->mStrength * 2);
                shadow->mShadow.mColor = (shadow->mShadow.mColor & 0xFFFFFF) | dark << 24;
            }
            if (gSnakeControl != NULL && shadow->mName == gSnakeControl->mName) {
                lbl_80580A1C = dark >= 7;
                lbl_80580A18 = sLights;
                sLights[0].mPosition = seen;
                sLights[0].mDirection = way;
                sLights[0].mKind = 0;
                sLights[0].x20_ = 0;
                sLights[0].mZoom = shadow->mShadow.mZoom;
                sLights[0].mRadius = 5000.0f;
            }
        }
    }
}

/* "t": lamps or one direction, "l": how far away the light is, "p": where it shines to, "a": how dark the shadows are */
static s32 CastShadowsInit(CastShadows* self, s32 name, s32 map) {
    self->mName = name;
    self->mMaps = map;
    if (ScriptFind('t') != NULL) {
        self->mUsesLamps = ScriptNextNumber();
    } else {
        self->mUsesLamps = 0;
    }
    if (ScriptFind('l') != NULL) {
        self->mDistance = ScriptNextNumber();
    } else {
        self->mDistance = 3000.0f;
    }
    if (ScriptFind('p') != NULL) {
        self->mHasDirection = 1;
        self->mDirection.x = ScriptNextNumber();
        self->mDirection.y = ScriptNextNumber();
        self->mDirection.z = ScriptNextNumber();
        VecNormalize(&self->mDirection, &self->mDirection);
    }
    if (ScriptFind('a') != NULL) {
        self->mDark = ScriptNextNumber();
    } else {
        self->mDark = 0x40;
    }
    lbl_80580A1C = 0;
    lbl_80580A18 = sLights;
    return 0;
}

/* Blocks of 4 by 4 pixels. The number's upper half grows to the right, the lower half downward. */
static void ShadowRampFill(GXTexObj* texture, u16* pixels) {
    u32 i;

    for (i = 0; i < kRampSize * kRampSize; i++) {
        u32 x = i >> 8;
        u32 y = i & 0xFF;

        pixels[((x & 0xFC) << 2) + (x & 3) + ((y & 0xFC) << 8) + ((y & 3) << 2)] = i;
    }
    GXInitTexObj(texture, pixels, kRampSize, kRampSize, 3, 0, 1, 0);
    GXInitTexObjLOD(texture, 0, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);
}

static void ShadowRampSetDepth(void) {
    f32 nearest = gViewNear;
    f32 farthest = gViewFar;
    f32 depth = farthest - nearest;
    f32 size = 256.0f;              /* kRampSize */

    PSMTXScale(gShadowRampMatrix, 0.0f, 0.0f, 0.0f);
    gShadowRampMatrix[0][2] = farthest / depth;
    gShadowRampMatrix[0][3] = farthest * nearest / depth;
    gShadowRampMatrix[1][2] = gShadowRampMatrix[0][2] * size;
    gShadowRampMatrix[1][3] = gShadowRampMatrix[0][3] * size;
    gShadowRampMatrix[2][2] = 1.0f;
}

static void ShadowRampMake(CastShadows* self) {
    s32 size;

    sCastShadows = self;
    if (self->mRampPixels == NULL) {
        size = GXGetTexBufferSize(kRampSize, kRampSize, 3, 0, 0);
        self->mRampPixels = GV_AllocMemory(size);
        ShadowRampFill(&self->mRamp, self->mRampPixels);
        ShadowRampSetDepth();
        DCFlushRange(self->mRampPixels, size);
        self->mNear = gViewNear;
        self->mFar = gViewFar;
    }
}

static void ShadowRampFree(CastShadows* self) {
    sCastShadows = NULL;
    if (self->mRampPixels != NULL) {
        GV_FreeMemory(self->mRampPixels);
        self->mRampPixels = NULL;
    }
}

GXTexObj* ShadowRamp(void) {
    if (sCastShadows != NULL) {
        return &sCastShadows->mRamp;
    }
    return NULL;
}

static void CastShadowsEnd(CastShadows* self) {
    CastShadow* shadow = self->mShadows;
    s32 i;

    for (i = kCastShadows; i > 0; i--, shadow++) {
        if (shadow->mName != 0) {
            CastShadowRemove(shadow);
        }
    }
    lbl_80580A1C = 0;
    lbl_80580A18 = NULL;
    ShadowRampFree(self);
}

void* NewCastShadows(s32 name, s32 map) {
    CastShadows* self = ActorNew(8, 0x2000, sizeof(CastShadows), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CastShadowsUpdate, (ActorFunc)CastShadowsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (CastShadowsInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ShadowRampMake(self);
    }
    return self;
}

/* value: the address of numbers, the first at [1] */
static s32 CastShadowsMessage(CastShadows* self, s32 message, s32 value) {
    s32* words = (s32*)value;

    switch (message) {
    case 0:
        CastShadowStart(self, words[1], words[2], 0, words[3]);
        break;
    case 1:
        if (self->mUsesLamps == 0) {
            CastShadow* shadow = CastShadowFind(self, words[1]);

            if (shadow == NULL) {
                return 0;
            }
            shadow->mPhase = kFadesOut;
        } else {
            CastShadowStop(self, words[1]);
        }
        break;
    case 2:
        CastShadowJoin(self, words[1], words[2]);
        break;
    case 3:
        CastShadowPart(self, words[1], words[2]);
        break;
    case 4:
        sLampPlace.x = words[1];
        sLampPlace.y = words[2];
        sLampPlace.z = words[3];
        sLampDirection.x = words[4] - sLampPlace.x;
        sLampDirection.y = words[5] - sLampPlace.y;
        sLampDirection.z = words[6] - sLampPlace.z;
        CastShadowSetPlace(self, words[7], &sLampPlace, &sLampDirection);
        sHasLamp = 1;
        break;
    case 5:
        if (sHasLamp) {
            CastShadowSetLamp(self, words[1], words[2], &sLampPlace, &sLampDirection, words[3], words[4], words[5]);
            sHasLamp = 0;
        } else {
            CastShadowSetLamp(self, words[1], words[2], NULL, NULL, words[3], words[4], words[5]);
        }
        break;
    case 6:
        CastShadowStart(self, words[1], words[2], 1, words[3]);
        break;
    case 7:
        CastShadowSetDark(self, words[1], words[2]);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static s32 CastShadowsInitScene(CastShadows* self, s32 name, s32 dark, f32 distance) {
    self->mName = name;
    self->mMaps = gTextureSet;
    self->mUsesLamps = 1;
    self->mDistance = distance;
    self->mDark = dark;
    lbl_80580A1C = 0;
    lbl_80580A18 = sLights;
    return 0;
}

void* NewSceneCastShadows(s32 name, f32 distance, s32 dark) {
    CastShadows* self = ActorNew(8, 0x2000, sizeof(CastShadows), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CastShadowsUpdate, (ActorFunc)CastShadowsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (CastShadowsInitScene(self, name, dark, distance) < 0) {
            ActorEnd(self);
            return NULL;
        }
        if (lbl_805732DC) {
            ActorSetMessage(self, (ActorMessageFunc)CastShadowsMessage);
        }
        ShadowRampMake(self);
    }
    return self;
}
