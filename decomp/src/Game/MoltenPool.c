#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/LooseThing.h"
#include "Game/Nikita.h"
#include "Game/StingerMissile.h"
#include "Game/Situation.h"
#include "Game/SmokeJet.h"
#include "Game/SoundPlace.h"

/* A pool of something molten: a box whose top is the surface. Whoever gets into it goes up in smoke, things as well. For Snake it runs
 * a function of the script and goes on splashing. The names are guesses. */

typedef struct MoltenPool {
    Actor* mNext;                   /* 0x00  an Actor's first fields */
    u8 mActor[0x1C];
    s32 mMap;                       /* 0x20 */
    s32 mName;                      /* 0x24 */
    Vec4 mMin;                      /* 0x28 */
    Vec4 mMax;                      /* 0x38  y: the surface */
    u8 mColor[3];                   /* 0x48  nothing here reads it */
    u8 x4b_[0x11];
    s32 mHasSnake;                  /* 0x5C */
    s32 mScript;                    /* 0x60 */
    Vec4 mPlace;                    /* 0x64  where he fell in */
} MoltenPool;
CHECK_SIZEOF(MoltenPool, 0x74);

enum { kSnakeParts = 21 };

extern s32 lbl_8057FB78;            /* 1: that is in the pool */

void* NewSmolder(Vec4* at, s32 frames);                                                     /* 7F00E2C0 */

static s32 PoolHasPoint(const Vec4* box, const Vec4* at) {
    if (at->x > box[0].x && at->x < box[1].x && at->y > box[0].y && at->y < box[1].y && at->z > box[0].z && at->z < box[1].z) {
        return 1;
    }
    return 0;
}

static void PoolRunScript(s32 script, s32 value) {
    ScriptArgs arguments;
    s32 values[1];

    if (script != 0) {
        values[0] = value;
        arguments.mCount = 1;
        arguments.mValues = values;
        ScriptCall(script, &arguments);
    }
}

/* Drops fly up from the surface below one of Snake's bones. */
static void PoolSplash(MoltenPool* self) {
    Matrix matrix;
    Vec4 spread = { 50.0f, 50.0f, 50.0f, 0.0f };
    Vec4 zero = { 0.0f, 0.0f, 0.0f, 1.0f };
    Vec4 speed = { 20.0f, -20.0f, 30.0f, 0.0f };

    matrix = SnakeActorPtr->mObject->mParts[RandomUnsigned(0x40) % kSnakeParts].mMatrix;
    matrix.mRow[3].x += RandomSigned(0x80);
    matrix.mRow[3].y = self->mMax.y + RandomSigned(0x80);
    matrix.mRow[3].z += RandomSigned(0x80);
    fn_7F2600FC(40, &matrix, &zero, &speed, 25, 320.0f, &spread, 10.0f);
}

static void PoolUpdate(MoltenPool* self) {
    Vec4 place;
    Vec4 snake;
    Message message;
    s32 words[2];
    s32 i, inside;
    Control** control;
    LooseThing* thing;

    snake = gSnakeControl->mPosition;
    inside = PoolHasPoint(&self->mMin, &snake);
    if (self->mHasSnake == 0) {
        if (inside) {
            place = gSnakeControl->mPosition;
            place.y = self->mMax.y;
            PoolSplash(self);
            SoundPlayFull(&place, 0x6F9);
            NoiseMake(6, &place, self->mMap);
            /* away from the edges of the walkways around this one pool */
            if (gSnakeControl->mPosition.x > 2800.0f && gSnakeControl->mPosition.x < 3500.0f
                && gSnakeControl->mPosition.z > -21000.0f && gSnakeControl->mPosition.z < -9000.0f) {
                gSnakeControl->mPosition.x -= 700.0f;
            }
            if (gSnakeControl->mPosition.x > -1500.0f && gSnakeControl->mPosition.x < 3500.0f
                && gSnakeControl->mPosition.z > -9700.0f && gSnakeControl->mPosition.z < -9000.0f) {
                gSnakeControl->mPosition.z -= 700.0f;
            }
            if (gSnakeControl->mPosition.x > -3200.0f && gSnakeControl->mPosition.x < -2500.0f
                && gSnakeControl->mPosition.z > -7800.0f && gSnakeControl->mPosition.z < -500.0f) {
                gSnakeControl->mPosition.x -= 700.0f;
            }
            if (gSnakeControl->mPosition.x > -2500.0f && gSnakeControl->mPosition.x < -1800.0f
                && gSnakeControl->mPosition.z > -20500.0f && gSnakeControl->mPosition.z < -13500.0f) {
                gSnakeControl->mPosition.x += 700.0f;
            }
            PoolRunScript(self->mScript, 0);
            gSnakeControl->mPosition.y = self->mMax.y;
            gSnakeControl->mStep = lbl_7F493220;
            fn_7F024198(gSnakeControl, &gSnakeControl->mPosition, 0);
            self->mHasSnake = 1;
            PSVEC4Add(&gSnakeControl->mPosition, &gSnakeControl->mStep, &self->mPlace);
        }
    } else if ((gFrames & 7) == 0) {
        place = self->mPlace;
        place.y = self->mMax.y;
        PoolSplash(self);
    }
    control = gControls;
    for (i = gControlCount; i > 0; i--) {
        if (((*control)->mMapBit & self->mMap) != 0 && *control != gSnakeControl && ((*control)->mFlags & 0x10) == 0
            && (*control)->mName > 0x3F) {
            place = (*control)->mPosition;
            place.y += (*control)->mStep.y;             /* where it will be, but then the place now is compared */
            if (PoolHasPoint(&self->mMin, &(*control)->mPosition)) {
                place.y = self->mMax.y;
                NewSmolder(&place, 24);
                message.mWords = words;
                message.mTo = (*control)->mName;
                message.mWordCount = 1;
                words[0] = 0x10C;
                MessageSend(&message);
                (*control)->mFlags |= 0x10;
            }
        }
        control++;
    }
    if (lbl_80580949 != 0) {
        for (thing = lbl_805809C0; thing != NULL; thing = thing->mNext) {
            place = *thing->mPosition;
            if (PoolHasPoint(&self->mMin, &place)) {
                place.y = self->mMax.y;
                switch (thing->mKind) {
                case 10:
                case 11:
                case 17:
                    NewSmolder(&place, 24);
                    break;
                default:
                    NewSmolder(&place, 12);
                    break;
                }
                SoundPlayAt(0x6FA, &place, 1);
                thing->mFlags |= 1;
            }
        }
    }
    lbl_8057FB78 = 0;
    if ((gMissilesFly & 1) != 0 && PoolHasPoint(&self->mMin, &gStingerPlace)) {
        lbl_8057FB78 = 1;
    }
}

static void PoolEnd(MoltenPool* self) {
}

static s32 PoolInit(MoltenPool* self, s32 name, s32 map) {
    self->mColor[0] = 64;
    self->mColor[1] = 10;
    self->mColor[2] = 10;
    if (ScriptFind('b') != NULL) {
        ScriptFloats3(ScriptMore(), &self->mMin.x);
        ScriptFloats3(ScriptMore(), &self->mMax.x);
    }
    if (ScriptFind('c') != NULL) {
        self->mColor[0] = ScriptValue(ScriptMore());
        self->mColor[1] = ScriptValue(ScriptMore());
        self->mColor[2] = ScriptValue(ScriptMore());
    }
    self->mScript = ScriptNumber('e', 0);
    self->mHasSnake = 0;
    return 0;
}

void* NewMoltenPool(s32 name, s32 map) {
    MoltenPool* self = ActorNew(6, 0x2000, sizeof(MoltenPool), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PoolUpdate, (ActorFunc)PoolEnd);
        if (PoolInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mMap = map;
        self->mName = name;
    }
    return self;
}
