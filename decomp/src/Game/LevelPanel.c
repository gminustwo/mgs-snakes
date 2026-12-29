#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/QuadCorners.h"

/* A sign with two or three small lamps below it, one of them lit: which one, a message says (an elevator's floors, a guess). Placed by the
   stage's script: p where, r its yaw, c the color behind it, k and m which picture, i the lamp that is lit first. The names are guesses. */

enum { kSigns = 2, kLampsMax = 3 };

typedef struct LevelPanel {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    s32 mKind;                      /* 0x34  0: three lamps, 1: two */
    s32 mFirst;                     /* 0x38 */
    s32 mLit;                       /* 0x3C */
    s32 mCount;                     /* 0x40  lamps */
    s32 mIsOther;                   /* 0x44  another picture for kind 1 */
    Prim* mSign;                    /* 0x48 */
    Prim* mGlow;                    /* 0x4C */
    Prim* mLamps;                   /* 0x50 */
} LevelPanel;
CHECK_SIZEOF(LevelPanel, 0x54);

typedef struct PanelQuad {
    f32 x, y, z;                    /* 0x0  its middle */
    f32 mWidth, mHeight;            /* 0xC  half of them */
} PanelQuad;
CHECK_SIZEOF(PanelQuad, 0x14);

static PanelQuad sQuads[kSigns + kLampsMax] = {
    {0.0f, 0.0f, 1.0f, 80.0f, 80.0f},
    {0.0f, -420.0f, 1.0f, 100.0f, 170.0f},
    {-47.0f, -294.0f, 2.0f, 30.0f, 25.0f},
    {-47.0f, -377.0f, 2.0f, 30.0f, 25.0f},
    {-47.0f, -460.0f, 2.0f, 30.0f, 25.0f},
};

static void LevelPanelMessages(LevelPanel* self) {
    Message* message;
    s32 count;

    count = MessagesFor(self->mName, &message);
    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
        case 1:
        case 2:
            self->mLit = message->mWords[0];
            break;
        }
        message--;
    }
}

static void LevelPanelUpdate(LevelPanel* self) {
    Prim* prim;
    PrimVertex* vertex;
    s32 i, k;

    LevelPanelMessages(self);
    if (self->mLit < 0) {
        self->mLit = 0;
    } else if (self->mLit >= self->mCount) {
        self->mLit = self->mCount - 1;
    }
    prim = self->mLamps;
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    vertex = prim->mVertices[prim->mBuffer];
    for (i = 0; i < self->mCount; i++) {
        if (i != self->mLit) {
            for (k = 0; k < 4; k++) {
                vertex->r = 0x20;
                vertex->g = 0x20;
                vertex->b = 0x20;
                vertex->a = 0xFF;
                vertex++;
            }
        } else {
            for (k = 0; k < 4; k++) {
                vertex->r = 0xFF;
                vertex->g = 0xFF;
                vertex->b = 0x80;
                vertex->a = 0xFF;
                vertex++;
            }
        }
    }
}

static void LevelPanelEnd(LevelPanel* self) {
    self->mSign = fn_7F1C6BB4(self->mSign);
    self->mGlow = fn_7F1C6BB4(self->mGlow);
    self->mLamps = fn_7F1C6BB4(self->mLamps);
}

static s32 LevelPanelMakePrim(LevelPanel* self, Prim* prim, Texture* texture, s32 count, GXColor color, s32 isPlain) {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
    s32 i;
    PrimVertex* vertices;
    PrimVertex* vertices2;

    PrimSetTexture(prim, texture);
    if (isPlain == 0) {
        prim->mAlpha = 0x48;
    } else {
        prim->mAlpha = 0x44;
    }
    vertices = prim->mVertices[0];
    vertices2 = prim->mVertices[1];
    r = color.r;
    g = color.g;
    b = color.b;
    a = color.a;
    for (i = 0; i < count; i++) {
        SET_CORNER(0, 0, 0, 0x8FFF, r, g, b, a);
        SET_CORNER(1, 0x1000, 0, 0x8FFF, r, g, b, a);
        SET_CORNER(2, 0, 0x1000, 0xFFF, r, g, b, a);
        SET_CORNER(3, 0x1000, 0x1000, 0xFFF, r, g, b, a);
        vertices += 4;
        vertices2 += 4;
    }
    return 1;
}

static s32 LevelPanelInit(LevelPanel* self) {
    Texture* texture = NULL;
    s32 r;
    s32 g;
    s32 b;
    Prim* sign;
    Prim* glow;
    Prim* lamps;
    Texture* lampTexture;
    s32 i;
    Vec4* from;
    Vec4* to;
    Vec4* to2;
    Vec4 points[(kSigns + kLampsMax) * 4];
    Vec4 place;
    Angles angles;
    GXColor color;

    if (ScriptFind('c') != NULL) {
        r = ScriptNextNumber() & 0xFF;
        g = ScriptNextNumber() & 0xFF;
        b = ScriptNextNumber() & 0xFF;
    } else {
        r = 0x30;
        g = r;
        b = r;
    }
    if (ScriptFind('k') != NULL) {
        self->mKind = ScriptNextNumber();
    }
    if (ScriptFind('m') != NULL) {
        self->mIsOther = ScriptNextNumber();
    } else {
        self->mIsOther = 0;
    }
    if (ScriptFind('i') != NULL) {
        self->mFirst = ScriptNextNumber();
        if (self->mKind == 0) {
            self->mCount = 3;
        } else {
            self->mCount = 2;
        }
    }
    self->mLit = self->mFirst;
    switch (self->mFirst) {
    case 0:
        if (self->mKind == 1) {
            if (self->mIsOther) {
                texture = TextureFind(0x55E0A5);
            } else {
                texture = TextureFind(0x453796);
            }
        } else {
            texture = TextureFind(0xC53795);
        }
        break;
    case 1:
        if (self->mKind == 1) {
            if (self->mIsOther) {
                texture = TextureFind(0x55E0A5);
            } else {
                texture = TextureFind(0xC53795);
            }
        } else {
            texture = TextureFind(0xC5C6C7);
        }
        break;
    case 2:
        texture = TextureFind(0xD5C6C7);
        break;
    }
    sign = self->mSign = PrimNew(0xB0002, 1, 4, 0);
    if (sign == NULL) {
        return -1;
    }
    color.r = 0x80;
    color.g = 0x80;
    color.b = 0x80;
    color.a = 0x80;
    LevelPanelMakePrim(self, sign, texture, 1, color, 0);
    sign->mPriority = 0;
    if (self->mKind != 1) {
        texture = TextureFind(0x4D46D0);
    } else {
        texture = TextureFind(0x3F100D);
    }
    glow = self->mGlow = PrimNew(0xB0002, 1, 4, 0);
    if (glow == NULL) {
        return -1;
    }
    color.r = r;
    color.g = g;
    color.b = b;
    color.a = 0x80;
    LevelPanelMakePrim(self, glow, texture, 1, color, 1);
    glow->mPriority = -2000;
    lampTexture = TextureFind(0x48D5D);
    lamps = self->mLamps = PrimNew(0xB0002, 1, self->mCount * 4, 0);
    if (lamps == NULL) {
        return -1;
    }
    color.r = 0;
    color.g = 0;
    color.b = 0;
    color.a = 0;
    LevelPanelMakePrim(self, lamps, lampTexture, self->mCount, color, 0);
    lamps->mPriority = 1000;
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
    to = points;
    for (i = 0; i < kSigns + kLampsMax; i++) {
        to[0].x = sQuads[i].x - sQuads[i].mWidth;
        to[0].y = sQuads[i].y + sQuads[i].mHeight;
        to[0].z = sQuads[i].z;
        to[1].x = sQuads[i].x + sQuads[i].mWidth;
        to[1].y = sQuads[i].y + sQuads[i].mHeight;
        to[1].z = sQuads[i].z;
        to[2].x = sQuads[i].x - sQuads[i].mWidth;
        to[2].y = sQuads[i].y - sQuads[i].mHeight;
        to[2].z = sQuads[i].z;
        to[3].x = sQuads[i].x + sQuads[i].mWidth;
        to[3].y = sQuads[i].y - sQuads[i].mHeight;
        to[3].z = sQuads[i].z;
        to += 4;
    }
    TransformMake(&place, &angles);
    TransformPoints(points, points, (kSigns + kLampsMax) * 4);
    from = points;
    to = self->mSign->mPoints[0];
    to2 = self->mSign->mPoints[1];
    for (i = 0; i < 4; i++) {
        *to++ = *from;
        *to2++ = *from++;
    }
    to = self->mGlow->mPoints[0];
    to2 = self->mGlow->mPoints[1];
    for (i = 0; i < 4; i++) {
        *to++ = *from;
        *to2++ = *from++;
    }
    to = self->mLamps->mPoints[0];
    to2 = self->mLamps->mPoints[1];
    for (i = 0; i < self->mCount * 4; i++) {
        *to++ = *from;
        *to2++ = *from++;
    }
    sign->mFlags &= ~0x3000;
    glow->mFlags &= ~0x3000;
    lamps->mFlags &= ~0x3000;
    return 0;
}

void* NewLevelPanel(s32 name) {
    LevelPanel* self = ActorNew(6, kActorNoLowMemory, sizeof(LevelPanel), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LevelPanelUpdate, (ActorFunc)LevelPanelEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        if (LevelPanelInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
