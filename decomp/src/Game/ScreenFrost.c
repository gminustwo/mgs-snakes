#include "Engine/Actor.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Runtime/String.h"
#include "Sdk/GXVert.h"
#include "Sdk/OS.h"

/* A picture around the edges of the screen that comes in slowly and goes again: frost, as it seems. How far it is stays with the play
 * (GameState.mFrost); the script says how fast it goes which way. */

enum { kFrostPoints = 34 };

typedef struct ScreenFrost {
    Actor mActor;                       /* 0x000 */
    s32 mName;                          /* 0x030 */
    DrawCall* mDrawCall;                /* 0x034 */
    TextureImage mImage;                /* 0x038 */
    s32 mLevel;                         /* 0x06C  0: not to be seen, up to 510 */
    u8 x70_[4];
    s32 mStart;                         /* 0x074  of mFrost: when it begins to show, */
    s32 mLength;                        /* 0x078  and how long it takes */
    s16 mSpeed;                         /* 0x07C  added to mFrost every frame */
    s32 mBuffer;                        /* 0x080 */
    GXColor mColors[2][kFrostPoints];   /* 0x084  what is taken away from the picture */
    s16 mPoints[kFrostPoints][2];       /* 0x194 */
    s16 mTexCoords[kFrostPoints][2];    /* 0x21C */
} ScreenFrost;
CHECK_SIZEOF(ScreenFrost, 0x2A4);

static void ScreenFrostDraw(void* data) {
    ScreenFrost* self = data;
    GXColor* colors;
    s32 i;

    if (self == NULL) {
        return;
    }
    colors = self->mColors[self->mBuffer];
    GXClearVtxDesc();
    GXSetVtxDesc(9, 2);
    GXSetVtxDesc(11, 2);
    GXSetVtxDesc(13, 2);
    GXSetBlendMode(1, 4, 1, 3);
    GXSetZMode(1, 3, 0);
    fn_7F2EAA74(&self->mImage.mTexture);
    GXSetTevAlphaIn(0, 7, 7, 7, 6);
    GXSetTevColorOp(0, 1, 0, 3, 1, 0);
    GXSetTevColorIn(0, 15, 12, 10, 8);
    GXLoadTexObj(&self->mImage.mTexture, 0);
    DCStoreRange(colors, sizeof(self->mColors[0]));
    GXSetArray(9, self->mPoints, 4);
    GXSetArray(13, self->mTexCoords, 4);
    GXSetArray(11, colors, 4);
    GXBegin(0x98, 4, kFrostPoints);
    for (i = 0; i < kFrostPoints; i++) {
        GXPosition1x8(i);
        GXColor1x8(i);
        GXTexCoord1x8(i);
    }
    GXEnd();
}

static void ScreenFrostEnd(ScreenFrost* self) {
    if (self->mDrawCall != NULL) {
        DrawCallHide(self->mDrawCall);
        DrawCallFree(self->mDrawCall);
    }
}

static void ScreenFrostUpdate(ScreenFrost* self) {
    s32 before = self->mLevel;
    s32 count, frost, most;
    GXColor outer, inner;
    Message* message;

    count = MessagesFor(self->mName, &message);
    message += count - 1;
    while (--count >= 0) {
        s32* words = message->mWords;

        switch (words[0]) {
        case 0:
            self->mSpeed = words[1];
            break;
        case 1:
            ActorEnd(self);
            break;
        }
        message--;
    }
    frost = gState->mFrost + self->mSpeed;
    if (frost < 0) {
        frost = 0;
    } else {
        most = self->mStart + self->mLength;
        if (frost > most) {
            frost = most;
        }
    }
    gState->mFrost = frost;
    if (gState->mFrost > self->mStart) {
        self->mLevel = (gState->mFrost - self->mStart) * 510 / self->mLength;
    } else {
        self->mLevel = 0;
    }
    if (before != self->mLevel) {
        GXColor* colors;
        s32 i;

        self->mBuffer ^= 1;
        colors = self->mColors[self->mBuffer];
        outer.r = outer.g = outer.b = outer.a = 255 - (self->mLevel > 255 ? 255 : self->mLevel);
        inner.r = inner.g = inner.b = inner.a = 255 - (self->mLevel >> 1);
        outer.a = (u32)outer.a / 2;
        inner.a = (u32)inner.a / 2;
        colors[0] = outer;
        for (i = 1; i < kFrostPoints - 1; i += 2) {
            colors[i] = outer;
            colors[i + 1] = inner;
        }
        colors[33] = inner;
    }
}

/* A strip around the screen, from its edge to an oval in the middle: 8192 x 7168 is all of it. */
static const s16 kPoints[kFrostPoints][2] = {
    {0, 0},       {2768, 0},    {2768, 1552}, {4096, 0},    {4096, 1216}, {5440, 0},    {5440, 1552}, {8192, 0},    {6400, 1872},
    {8192, 2400}, {6656, 2400}, {8192, 3568}, {6992, 3568}, {8192, 4736}, {6656, 4736}, {8192, 7168}, {6400, 5280}, {5440, 7168},
    {5440, 5600}, {4096, 7168}, {4096, 5920}, {2768, 7168}, {2768, 5600}, {0, 7168},    {1760, 5280}, {0, 4720},    {1600, 4720},
    {0, 3568},    {1168, 3568}, {0, 2400},    {1520, 2400}, {0, 0},       {1760, 1872}, {2768, 1552}
};
static const s16 kTexCoords[kFrostPoints][2] = {
    {0, 4079},    {0, 3072},    {3530, 2895}, {0, 2048},    {2990, 2039}, {0, 1024},    {3375, 1200}, {0, 8},       {4038, 634},
    {0, 1261},    {3489, 1126}, {0, 2048},    {2990, 2039}, {0, 2863},    {3198, 2772}, {0, 4079},    {4034, 3497}, {0, 3072},
    {3530, 2895}, {0, 2048},    {2990, 2039}, {0, 1024},    {3375, 1200}, {0, 8},       {4038, 634},  {0, 1261},    {3489, 1126},
    {0, 2048},    {2990, 2039}, {0, 2863},    {3198, 2772}, {0, 4079},    {4034, 3497}, {3530, 2895}
};

/* Options: f the speed, r: it begins from nothing. */
static s32 ScreenFrostInit(ScreenFrost* self) {
    self->mDrawCall = DrawCallNew(1, 4, 141);
    TextureFindImageIn(0x94A1A4, 0x9ACADA, &self->mImage);
    if (self->mDrawCall == NULL) {
        return 1;
    }
    DrawCallShow(self->mDrawCall);
    DrawCallSet(self->mDrawCall, ScreenFrostDraw, self);
    memset(self->mColors, 0xFF, sizeof(self->mColors));
    self->mStart = 1800;
    self->mLength = 1800;
    self->mSpeed = ScriptNumber('f', 0);
    if (ScriptFind('r') != NULL) {
        gState->mFrost = 0;
    }
    memcpy(self->mPoints, kPoints, sizeof(kPoints));
    memcpy(self->mTexCoords, kTexCoords, sizeof(kTexCoords));
    DCStoreRange(self->mPoints, sizeof(self->mPoints));
    DCStoreRange(self->mTexCoords, sizeof(self->mTexCoords));
    return 0;
}

void* NewScreenFrost(s32 name) {
    ScreenFrost* self = ActorNew(10, 0x2000, sizeof(ScreenFrost), 0);

    if (self != NULL) {
        self->mName = name;
        ActorSetFuncs(self, (ActorFunc)ScreenFrostUpdate, (ActorFunc)ScreenFrostEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ScreenFrostInit(self) != 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
