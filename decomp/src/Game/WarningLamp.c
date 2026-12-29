#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/SoundPlace.h"
#include "Game/Walls.h"
#include "Sound/Playing.h"
#include "Sound/Voice.h"

/* A warning lamp that turns: a lamp with one model for on and one for off, a base that turns, two beams made of sprites that end at walls,
 * and a red light for one object. All lamps together have one siren, at the one that is heard best. A message with 0 turns it on, with 1
 * off. The names are guesses. */

enum { kBeams = 2, kBeamSprites = 32 };

enum {
    kLampIsOn = 1,
    kLampTurns = 2                  /* also while it gets slower after it was turned off */
};

typedef struct WarningLamp {
    Actor mActor;                   /* 0x00 */
    Model* mOnModel;                /* 0x30 */
    Model* mOffModel;               /* 0x34 */
    Model* mBaseModel;              /* 0x38 */
    Object* mLamp;                  /* 0x3C */
    Object* mBase;                  /* 0x40 */
    void* x44_;                     /* 0x44  the resource 'l' with the number mLit */
    s32 mName;                      /* 0x48 */
    s32 mMap;                       /* 0x4C */
    s32 mLit;                       /* 0x50  the model's number of the object it lights */
    s32 mLight;                     /* 0x54  which of that object's lights it is, -1: none */
    s32 mFlags;                     /* 0x58 */
    s32 mTimer;                     /* 0x5C  until it tells the siren where it is again; -1: it doesn't */
    Vec4 mPlace;                    /* 0x60  where the beams begin */
    f32 mAngle;                     /* 0x70  4096 is a full turn */
    f32 mSpeed;                     /* 0x74 */
    f32 mAcceleration;              /* 0x78 */
    f32 mLastSpeed;                 /* 0x7C  what mSpeed is going to */
    Prim* mBeams[kBeams];           /* 0x80 */
    u8 x88_[4];
    Vec4 mSoundPlace;               /* 0x8C */
} WarningLamp;
CHECK_SIZEOF(WarningLamp, 0x9C);

static u8 gSirenVolume = 100;       /* percent */
static s32 gSirenIsSet = 1;         /* 0: it has a new place and has to be started there */

s32 gSirenLoudest;                  /* the volume at the best place found since it was started */
s32 gSiren;                         /* the voice that plays it */
Vec4 gSirenPlace;


f64 ceil(f64 x);

static void LampOn(WarningLamp* self);
static void LampOff(WarningLamp* self);
static void LampMessages(WarningLamp* self);
static void LampFreeObject(Object* object);
static void LampShowObject(Object* object, WarningLamp* self);
static void LampShowBeams(WarningLamp* self);
static void LampHideBeams(WarningLamp* self);
static u8 LampSetModel(WarningLamp* self, Model* model, const Matrix* place);

/* update 0: this lamp is louder than the one the siren is at now, perhaps; 1: every frame */
static void SirenAt(Vec4* at, s32 update) {
    s32 volume;
    u16 sound;
    u8 percent;

    if (update == 0) {
        volume = SoundVolumeAt(at, 1);
        if (volume > gSirenLoudest) {
            gSirenLoudest = volume;
            gSirenPlace = *at;
            gSirenIsSet = 0;
        }
    } else if (gSirenIsSet == 0) {
        sound = fn_8004F994(0x6B0, 0, &gSirenVolume, 0, 0);
        percent = SoundVolumePercent(gSirenLoudest, gSirenVolume);
        gSiren = fn_80050158(sound, percent, &gSirenPlace, 45, 0, 0);
        gSirenLoudest = 0;
        gSirenIsSet = 1;
    } else if (fn_80051BB0(gSiren, 0, 0)) {
        fn_7F176740(gSiren, 0, &gSirenPlace, 3, gSirenVolume);
    }
}

static void LampUpdate(WarningLamp* self) {
    Matrix turn = kIdentity;
    Vec4 place;
    Vec4 way = { 0.0f, 0.0f, 1.0f, 0.0f };
    Vec view;
    Vec4 last, first, wall, toLast, toWall;
    s32 i, told = 0;
    Vec4* point;
    PrimSprite* sprite;
    s32 count, j, distance;
    f32 bright, length, seen;

    for (i = 0; i < kBeams; i++) {
        self->mBeams[i]->mBuffer ^= 1;
    }
    if (self->mFlags & kLampTurns) {
        if (self->mTimer > 0) {
            self->mTimer--;
        } else if (self->mTimer != -1) {
            self->mTimer = 60;
            SirenAt(&self->mSoundPlace, 0);
            told = 1;
        }
        MatrixTurnY(&turn, &turn, 0.0015339808f * (self->mAngle - 4096.0f));
        MatrixApply(&turn, &way, &way);
        place = self->mBase->mMatrix.mRow[3];
        PSMTX44Copy(&turn, &self->mBase->mMatrix);
        self->mBase->mMatrix.mRow[3] = place;
        view.x = -gChannels[0].mView.mRow[0].z;
        view.y = -gChannels[0].mView.mRow[1].z;
        view.z = -gChannels[0].mView.mRow[2].z;
        for (i = 0; i < kBeams; i++) {
            point = self->mBeams[i]->mPoints[self->mBeams[i]->mBuffer];
            sprite = self->mBeams[i]->mVertices[self->mBeams[i]->mBuffer];
            count = kBeamSprites;
            if (i != 0) {
                PSVEC4Scale(&way, &way, -1.0f);
            }
            /* brighter when it points to the camera */
            bright = PSVECDotProduct(&way, &view);
            if (bright < -0.707f) {
                bright = 1.0f;
            } else {
                bright = (-0.707f + bright) / -1.414f;
                if (bright < 0.4f) {
                    bright = 0.4f;
                }
            }
            first.x = 160.0f * way.x + self->mPlace.x;
            first.y = 160.0f * way.y + self->mPlace.y;
            first.z = 160.0f * way.z + self->mPlace.z;
            last.x = 1280.0f * way.x + self->mPlace.x;
            last.y = 1280.0f * way.y + self->mPlace.y;
            last.z = 1280.0f * way.z + self->mPlace.z;
            if (fn_7F10B744(gShownGrounds, &first, &last, 0x45, 0x40, 0x40)) {
                fn_7F10B7C4(&wall);
                PSVEC4Subtract(&last, &self->mPlace, &toLast);
                PSVEC4Subtract(&wall, &self->mPlace, &toWall);
                length = PSVECMag(&toLast);
                seen = PSVECMag(&toWall);
                count = ceil(32.0f * (seen / length));
            }
            for (j = 0; j < kBeamSprites; j++) {
                distance = 40.0f * j;
                if (j > count) {
                    sprite->mWidth = sprite->mHeight = 0;
                    sprite->a = 0;
                } else {
                    point->x = way.x * distance + self->mPlace.x;
                    point->y = way.y * distance + self->mPlace.y;
                    point->z = way.z * distance + self->mPlace.z;
                    sprite->mWidth = sprite->mHeight = j * 15 + 40;
                    sprite->a = 16.0f * ((kBeamSprites - j) / (f32)kBeamSprites) * bright;
                }
                sprite++;
                point++;
            }
        }
        self->mAngle += self->mSpeed;
        if (self->mAngle > 4096.0f) {
            self->mAngle = 0.0f;
        }
        self->mSpeed += self->mAcceleration;
        if (self->mFlags & kLampIsOn) {
            if (self->mSpeed > self->mLastSpeed) {
                self->mSpeed = self->mLastSpeed;
                self->mAcceleration = 0.0f;
            }
        } else if (self->mSpeed < self->mLastSpeed) {
            self->mSpeed = self->mLastSpeed;
            self->mAcceleration = 0.0f;
            self->mFlags &= ~kLampTurns;
        }
    }
    if (!told) {
        SirenAt(&self->mSoundPlace, 1);
    }
    LampMessages(self);
}

static void LampEnd(WarningLamp* self) {
    s32 i;

    LampOff(self);
    for (i = 0; i < kBeams; i++) {
        self->mBeams[i] = fn_7F1C6BB4(self->mBeams[i]);
    }
    LampFreeObject(self->mLamp);
    LampFreeObject(self->mBase);
}

static void LampMessages(WarningLamp* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            LampOn(self);
            break;
        case 1:
            LampOff(self);
            break;
        }
        message--;
    }
}

static void LampFreeObject(Object* object) {
    if (object != NULL) {
        ObjectHide(object);
        ObjectFree(object);
    }
}

static void LampShowObject(Object* object, WarningLamp* self) {
    ObjectShow(object);
    ObjectUseTextures(object, self->mMap);
}

static void LampShowBeams(WarningLamp* self) {
    s32 i;

    for (i = 0; i < kBeams; i++) {
        self->mBeams[i]->mFlags &= ~(kPrimHidden * 3);
        PrimUseTexture(self->mBeams[i], self->mMap);
    }
}

static void LampHideBeams(WarningLamp* self) {
    s32 i;

    for (i = 0; i < kBeams; i++) {
        self->mBeams[i]->mFlags |= kPrimHidden * 3;
    }
}

static void LampOn(WarningLamp* self) {
    Object* object;
    LightSources* lights;
    Lighting* places;

    if ((self->mFlags & kLampIsOn) == 0) {
        self->mFlags |= kLampIsOn | kLampTurns;
        LampShowBeams(self);
        LampSetModel(self, self->mOnModel, NULL);
        self->mAcceleration = 5.0f;
        self->mLastSpeed = 75.0f;
        self->mTimer = 0;
        object = ChannelFindObject(gChannels, self->mLit);
        if (object != NULL) {
            places = LightingSpare();
            lights = &object->mLights;
            if (lights->mCount < 3) {
                self->mLight = lights->mCount;
                lights->mKinds[self->mLight] = kLightLamp;
                lights->mLights[self->mLight] = NULL;
                lights->mCount++;
                lights->mMode = 0;
                places->mX[0] = self->mPlace.x;
                places->mY[0] = self->mPlace.y;
                places->mZ[0] = self->mPlace.z;
                places->mPower[0] = 100.0f;
                places->mColors[0].x = 255.0f;
                places->mColors[0].y = 64.0f;
                places->mColors[0].z = 64.0f;
                places->mColors[0].w = 255.0f;
                ObjectSetLights(object, places, lights);
            }
        }
    }
}

static void LampOff(WarningLamp* self) {
    Object* object;
    LightSources* lights;
    Lighting* places;

    if (self->mFlags & kLampIsOn) {
        self->mFlags &= ~kLampIsOn;
        self->mFlags |= kLampTurns;
        self->mTimer = -1;
        LampHideBeams(self);
        LampSetModel(self, self->mOffModel, NULL);
        self->mAcceleration = -2.0f;
        self->mLastSpeed = 0.0f;
        object = ChannelFindObject(gChannels, self->mLit);
        if (object != NULL) {
            places = LightingSpare();
            lights = &object->mLights;
            if (lights->mCount > 0) {
                lights->mCount--;
                lights->mMode = 0;
                places->mX[0] = 0.0f;
                places->mY[0] = 0.0f;
                places->mZ[0] = 0.0f;
                places->mPower[0] = 0.0f;
                places->mColors[0].x = 0.0f;
                places->mColors[0].y = 0.0f;
                places->mColors[0].z = 0.0f;
                places->mColors[0].w = 0.0f;
                ObjectSetLights(object, places, lights);
            }
        }
        self->mLight = -1;
    }
}

static void BeamInit(WarningLamp* self, Prim* prim, Texture* texture, s32 count, s32 points, s32 r8) {
    PrimSprite* sprite;
    s32 i, j, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    for (i = 0; i < 2; i++) {
        sprite = prim->mVertices[i];
        for (j = 0; j < count; j++) {
            for (k = 0; k < points; k++) {
                sprite->u0 = 0;
                sprite->v0 = 0;
                sprite->u1 = 0x1000;
                sprite->v1 = 0x1000;
                sprite->mWidth = 40;
                sprite->mHeight = 40;
                sprite->r = 255;
                sprite->g = 64;
                sprite->b = 64;
                sprite->a = 255;
                sprite++;
            }
        }
    }
}

static u8 LampSetModel(WarningLamp* self, Model* model, const Matrix* place) {
    s32 done = 0;
    Object* object = ObjectNew(model, 0x19, 0);

    if (object != NULL) {
        if (place != NULL) {
            PSMTX44Copy(place, &object->mMatrix);
        } else if (self->mLamp != NULL) {
            PSMTX44Copy(&self->mLamp->mMatrix, &object->mMatrix);
            object->mFlags = self->mLamp->mFlags;
            LampFreeObject(self->mLamp);
        }
        self->mLamp = object;
        LampShowObject(self->mLamp, self);
        done = 1;
    }
    return done;
}

static s32 LampMakeBeams(WarningLamp* self) {
    s32 i;
    Prim* prim;
    Texture* texture = TextureFind(0xBBA1ED);

    for (i = 0; i < kBeams; i++) {
        prim = self->mBeams[i] = PrimNew(kPrimBlended | kPrimTextured | kPrimSprites, 1, kBeamSprites, 0);
        if (prim == NULL) {
            return -1;
        }
        MemClear(prim->mPoints[0], kBeamSprites * sizeof(Vec4));
        MemClear(prim->mPoints[1], kBeamSprites * sizeof(Vec4));
        BeamInit(self, prim, texture, 1, kBeamSprites, 0xC0);
    }
    LampHideBeams(self);
    return 0;
}

/* an angle from -2048 up to 2047; turn: its lower 12 bits */
#define SHORT_WAY(turn, angle) ((turn) - (((angle) & 0x800) << 1))

static u8 LampInit(WarningLamp* self, s32 name, s32 map) {
    Matrix matrix = kIdentity;
    s32 angle, turn;

    self->mName = name;
    self->mMap = map;
    self->mFlags = 0;
    self->mLight = -1;
    self->mSpeed = 0.0f;
    self->mAcceleration = 0.0f;
    self->mLastSpeed = 0.0f;
    self->mAngle = 0.0f;
    if ((self->mLit = ScriptNumber('l', 0)) != 0) {
        self->x44_ = ResourceGet(ResourceId(self->mLit, 'l'));
    }
    if (ScriptFind('m') != NULL) {
        self->mOnModel = ResourceGet(ResourceId(ScriptNextNumber(), 'k'));
        self->mOffModel = ResourceGet(ResourceId(ScriptNextNumber(), 'k'));
        self->mBaseModel = ResourceGet(ResourceId(ScriptNextNumber(), 'k'));
    }
    if (ScriptFind('r') != NULL) {
        turn = (angle = ScriptNextNumber()) & 0xFFF;
        MatrixTurnX(&matrix, &matrix, 0.0015339808f * SHORT_WAY(turn, angle));
        turn = (angle = ScriptNextNumber()) & 0xFFF;
        MatrixTurnY(&matrix, &matrix, 0.0015339808f * SHORT_WAY(turn, angle));
        turn = (angle = ScriptNextNumber()) & 0xFFF;
        MatrixTurnZ(&matrix, &matrix, 0.0015339808f * SHORT_WAY(turn, angle));
    }
    if (ScriptFind('p') != NULL) {
        self->mSoundPlace.x = ScriptNextNumber();
        self->mSoundPlace.y = ScriptNextNumber();
        self->mSoundPlace.z = ScriptNextNumber();
        matrix.mRow[3].x = self->mSoundPlace.x;
        matrix.mRow[3].y = self->mSoundPlace.y;
        matrix.mRow[3].z = self->mSoundPlace.z;
        matrix.mRow[3].w = 1.0f;
    } else {
        self->mSoundPlace.x = self->mSoundPlace.y = self->mSoundPlace.z = 0.0f;
    }
    if (ScriptFind('b') != NULL) {
        self->mPlace.x = ScriptNextNumber();
        self->mPlace.y = ScriptNextNumber();
        self->mPlace.z = ScriptNextNumber();
    }
    LampSetModel(self, self->mOffModel, &matrix);
    if ((self->mBase = ObjectNew(self->mBaseModel, 0x19, 0)) != NULL) {
        PSMTX44Copy(&matrix, &self->mBase->mMatrix);
        LampShowObject(self->mBase, self);
    }
    LampMakeBeams(self);
    return 1;
}

void* NewWarningLamp(s32 name, s32 map) {
    WarningLamp* self = ActorNew(9, 0x2000, sizeof(WarningLamp), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LampUpdate, (ActorFunc)LampEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (!LampInit(self, name, map)) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
