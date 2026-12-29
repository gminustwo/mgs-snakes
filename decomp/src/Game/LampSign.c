#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/QuadCorners.h"
#include "Game/SoundPlace.h"
#include "Runtime/String.h"

/* A flat lamp, 260 x 110, on a wall or a door: messages give it a color, for a while or blinking. Placed by the stage's script: p where,
   r its yaw. The names are guesses. */

typedef struct LampSign {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    s32 mMap;                       /* 0x34 */
    s32 mIsOff;                     /* 0x38  for good */
    s32 mBlinks;                    /* 0x3C  frames that it blinks for, 0: it doesn't, -1: until the next message */
    u8 r, g, b, a;                  /* 0x40 */
    Prim* mPrim;                    /* 0x44 */
} LampSign;
CHECK_SIZEOF(LampSign, 0x48);

static s32 sRedSoundAt;             /* gFrames: several lamps in one frame are heard once */
static s32 sBlueSoundAt;

#define SET_COLOR(red, green, blue, alpha) \
    self->r = red;                         \
    self->g = green;                       \
    self->b = blue;                        \
    self->a = alpha

static void LampSignMessages(LampSign* self) {
    Message* message;
    s32 count;

    count = MessagesFor(self->mName, &message);
    message += count - 1;
    while (--count >= 0) {
        switch ((u32)message->mWords[0]) {
        case 0:
            self->mBlinks = 0;
            SET_COLOR(0, 0, 0, 0);
            break;
        case 1:
            if (sRedSoundAt != gFrames) {
                SoundPlayAt(0x877, self->mPrim->mPoints[0], 0);
                sRedSoundAt = gFrames;
            }
            self->mBlinks = 0;
            SET_COLOR(0xFF, 0x20, 0x10, 0xFF);
            break;
        case 2:
            if (message->mWords[1] >= 0) {
                self->mBlinks = message->mWords[1];
            } else {
                self->mBlinks = -1;
            }
            SET_COLOR(0xFF, 0x20, 0x10, 0xFF);
            break;
        case 3:
            if (sBlueSoundAt != gFrames) {
                SoundPlayAt(0x878, self->mPrim->mPoints[0], 0);
                sBlueSoundAt = gFrames;
            }
            self->mBlinks = 0;
            SET_COLOR(0x10, 0x20, 0xFF, 0xFF);
            break;
        case 4:
            self->mIsOff = 1;
            break;
        case 5:
            self->mBlinks = 0;
            SET_COLOR(0x80, 0x80, 0x10, 0xFF);
            break;
        case 6:
            if (message->mWords[1] >= 0) {
                self->mBlinks = message->mWords[1];
            } else {
                self->mBlinks = -1;
            }
            SET_COLOR(0x80, 0x80, 0x10, 0xFF);
            break;
        }
        message--;
    }
}

static void LampSignUpdate(LampSign* self) {
    Prim* prim;
    s32 isLit = 0;
    PrimVertex* vertex;
    s32 i;

    LampSignMessages(self);
    prim = self->mPrim;
    PrimUseTexture(prim, self->mMap);
    prim->mBuffer ^= 1;
    vertex = prim->mVertices[prim->mBuffer];
    if (self->mIsOff) {
        for (i = 0; i < 4; i++, vertex++) {
            vertex->r = 0;
            vertex->g = 0;
            vertex->b = 0;
            vertex->a = 0;
        }
    } else if (self->mBlinks == -1 && gFrames % 8 < 4 || self->mBlinks != 0 && gFrames % 8 < 4) {
        for (i = 0; i < 4; i++, vertex++) {
            vertex->a = 0;
        }
    } else {
        for (i = 0; i < 4; i++, vertex++) {
            vertex->r = self->r;
            vertex->g = self->g;
            vertex->b = self->b;
            vertex->a = self->a;
        }
        isLit = 1;
    }
    if (!isLit) {
        prim->mFlags |= 0x3000;
    } else {
        prim->mFlags &= ~0x3000;
    }
    if (self->mBlinks > 0) {
        self->mBlinks--;
        if (self->mBlinks < 0) {
            self->mBlinks = 0;
        }
    }
}

static void LampSignEnd(LampSign* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 LampSignMakePrim(LampSign* self, Prim* prim, Texture* texture) {
    PrimVertex* vertices;
    PrimVertex* vertices2;
    s32 i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    vertices = prim->mVertices[0];
    vertices2 = prim->mVertices[1];
    for (i = 0; i < 1; i++) {
        SET_CORNER(0, 0, 0, 0x8FFF, 0, 0, 0, 0);
        SET_CORNER(1, 0x1000, 0, 0x8FFF, 0, 0, 0, 0);
        SET_CORNER(2, 0, 0x1000, 0xFFF, 0, 0, 0, 0);
        SET_CORNER(3, 0x1000, 0x1000, 0xFFF, 0, 0, 0, 0);
    }
    return 1;
}

static s32 LampSignInit(LampSign* self) {
    Vec4* corners;
    Prim* prim;
    Texture* texture;
    Vec4* points;
    Vec4 place;
    Angles angles;

    self->mIsOff = 0;
    self->mBlinks = 0;
    if (ScriptFind('r') != NULL) {
        angles.x = 0;
        angles.y = ScriptNextNumber();
        angles.z = 0;
    }
    if (ScriptFind('p') != NULL) {
        place.x = ScriptNextNumber();
        place.y = ScriptNextNumber();
        place.z = ScriptNextNumber();
    }
    SET_COLOR(0xFF, 0x20, 0x10, 0xFF);
    texture = TextureFind(0x8F26BA);
    prim = self->mPrim = PrimNew(0x400B0002, 1, 4, 0);
    if (prim == NULL) {
        return -1;
    }
    LampSignMakePrim(self, prim, texture);
    prim->mPriority = 0;
    points = prim->mPoints[0];
    points[0].x = -130.0f;
    points[0].y = 55.0f;
    points[0].z = 1.0f;
    points[1].x = 130.0f;
    points[1].y = 55.0f;
    points[1].z = 1.0f;
    points[2].x = -130.0f;
    points[2].y = -55.0f;
    points[2].z = 1.0f;
    points[3].x = 130.0f;
    points[3].y = -55.0f;
    points[3].z = 1.0f;
    corners = prim->mPoints[0];
    TransformMake(&place, &angles);
    TransformPoints(corners, corners, 4);
    memcpy(prim->mPoints[1], prim->mPoints[0], 4 * sizeof(Vec4));
    prim->mFlags &= ~0x3000;
    PrimMakeBox(prim);
    return 0;
}

void* NewLampSign(s32 name, s32 map) {
    LampSign* self = ActorNew(6, kActorNoLowMemory, sizeof(LampSign), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LampSignUpdate, (ActorFunc)LampSignEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->mMap = map;
        if (LampSignInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
