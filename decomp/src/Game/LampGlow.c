#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Game/LampGlow.h"
#include "Runtime/String.h"

/* One glowing sprite in the color it is given. It may flicker: it goes dark within half a second, stays so, and comes back at once. */

enum { kGlowFades, kGlowDark, kGlowComes, kGlowShines };

typedef struct LampGlow {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Vec4* mColor;                   /* 0x34  0 to 255 */
    Message* mMessages;             /* 0x38 */
    s32 mName;                      /* 0x3C  0: gets no messages */
    s32 mTime;                      /* 0x40  in this state */
    s32 mFlickers;                  /* 0x44 */
    s32 mState;                     /* 0x48  kGlowFades ... */
    f32 mFade;                      /* 0x4C  per frame */
    f32 mRise;                      /* 0x50 */
    f32 mAlpha;                     /* 0x54 */
    f32 mFullAlpha;                 /* 0x58 */
} LampGlow;
CHECK_SIZEOF(LampGlow, 0x5C);

static void LampGlowMessages(LampGlow* self) {
    Message* message;
    s32 count;

    if (self->mName != 0) {
        count = MessagesFor(self->mName, &self->mMessages);
        message = self->mMessages;
        while (count-- > 0) {
            switch (message->mWords[0]) {
            case 0:
                ActorEnd(self);
                break;
            }
            message++;
        }
    }
}

static void LampGlowUpdate(LampGlow* self) {
    PrimSprite* sprite;
    PrimSprite* old;
    s32 buffer;

    LampGlowMessages(self);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    sprite = self->mPrim->mVertices[buffer];
    old = self->mPrim->mVertices[1 - buffer];
    sprite->a = old->a;
    if (self->mFlickers) {
        switch (self->mState) {
        case kGlowFades:
            if (self->mTime < 30) {
                self->mAlpha -= self->mFade;
                sprite->a = self->mAlpha;
                self->mTime++;
            } else {
                self->mAlpha = 0.0f;
                self->mState = kGlowDark;
                self->mTime = 0;
            }
            break;
        case kGlowDark:
            if (self->mTime < 15) {
                self->mTime++;
            } else {
                self->mState = kGlowComes;
                self->mTime = 0;
            }
            break;
        case kGlowComes:
            if (self->mTime < 7) {
                self->mAlpha += self->mRise;
                sprite->a = self->mAlpha;
                self->mTime++;
            } else {
                self->mAlpha = self->mFullAlpha;
                self->mState = kGlowShines;
                self->mTime = 0;
            }
            break;
        case kGlowShines:
            if (self->mTime < 15) {
                self->mTime++;
            } else {
                self->mState = kGlowFades;
                self->mTime = 0;
            }
            break;
        }
    } else {
        sprite->r = self->mColor->x;
        sprite->g = self->mColor->y;
        sprite->b = self->mColor->z;
        sprite->a = self->mColor->w;
    }
}

static void LampGlowEnd(LampGlow* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static s32 LampGlowMakePrim(LampGlow* self, Matrix* parent, Vec4* at, Prim* prim, Texture* texture, s32 size) {
    PrimSprite* sprite;
    Vec4* point;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    self->mPrim->mParent = parent;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    *point = *at;
    sprite->u0 = 0;
    sprite->v0 = 0;
    sprite->u1 = 0x1000;
    sprite->v1 = 0x1000;
    sprite->r = self->mColor->x;
    sprite->g = self->mColor->y;
    sprite->b = self->mColor->z;
    sprite->a = self->mColor->w;
    sprite->mWidth = size;
    sprite->mHeight = size;
    memcpy(prim->mPoints[1], prim->mPoints[0], sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], sizeof(PrimSprite));
    prim->mFlags |= 0xE000;
    return 1;
}

static s32 LampGlowInit(LampGlow* self, Matrix* parent, Vec4* at, Vec4* color, s32 size, s32 flickers) {
    Prim* prim;
    Texture* texture;

    self->mColor = color;
    self->mTime = 0;
    self->mFlickers = flickers;
    if (flickers) {
        self->mState = kGlowFades;
        self->mFade = color->w / 31.0f;
        self->mRise = color->w / 8.0f;
        self->mAlpha = color->w;
        self->mFullAlpha = color->w;
    }
    prim = self->mPrim = PrimNew(0xB0004, 1, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x1F5BC5);
    LampGlowMakePrim(self, parent, at, prim, texture, size);
    return 0;
}

void* NewLampGlow(Matrix* parent, Vec4* at, Vec4* color, s32 size, s32 flickers) {
    LampGlow* self = ActorNew(9, kActorNoLowMemory, sizeof(LampGlow), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LampGlowUpdate, (ActorFunc)LampGlowEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LampGlowInit(self, parent, at, color, size, flickers) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* From a stage's script: a red one that flickers. Its color is gone when this returns; only the start reads it then. */
void* NewLampGlowFromScript(s32 name, s32 script) {
    Vec4 at;
    Ints4 place;
    Vec4 color;
    LampGlow* self;

    place.w = 1;
    if (ScriptFind('p') != NULL) {
        ScriptNextVector(&place.x);
        IntsToVec4(&place.x, &at);
    }
    color.x = 255.0f;
    color.y = 0.0f;
    color.z = 0.0f;
    color.w = ScriptNumber('a', 128);
    self = NewLampGlow(NULL, &at, &color, ScriptNumber('s', 110), 1);
    if (self != NULL) {
        self->mName = name;
    }
    return self;
}
