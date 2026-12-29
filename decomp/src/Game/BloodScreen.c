#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Prim.h"
#include "Game/BloodScreen.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Items.h"
#include "Game/Status.h"
#include "Runtime/String.h"

/* Blood on the picture of the first view: 20 drops that run down and grow longer, four for each of five pictures. */

enum { kKinds = 5, kDrops = 4 };

typedef struct BloodGroup {
    Prim* mPrim;                    /* 0x00 */
    Vec4 mPlaces[kDrops];           /* 0x04  x, y: -1 to 1; z: how far before the eye, 0: there is none */
    f32 mWidths[kDrops];            /* 0x44  from the middle to the edge */
    f32 mHeights[kDrops];           /* 0x54 */
} BloodGroup;
CHECK_SIZEOF(BloodGroup, 0x64);

typedef struct BloodScreen {
    Actor mActor;                   /* 0x000 */
    s32 x30_;
    s32 mNext;                      /* 0x034  where the next drop goes, 0 to 19 */
    BloodGroup mGroups[kKinds];     /* 0x038 */
} BloodScreen;
CHECK_SIZEOF(BloodScreen, 0x22C);

static BloodScreen* sBloodScreen;

#define kDistance 51.0f             /* mm before the eye */

static void BloodScreenUpdate(BloodScreen* self) {
    s32 i, k;
    s32 buffer;
    s32 isShown;
    f32 x, y;
    f32 scaleX, scaleY;
    Vec4* point;
    Vec4* place;
    f32* width;
    f32* height;
    s32 n;

    if (!SnakeStatus(3, 0) || GameStatus(0x10000000)) {
        for (i = 0; i < kKinds; i++) {
            self->mGroups[i].mPrim->mFlags |= 0x3000;
            /* the game's mistake: the same counter once more, so only the first group is hidden */
            for (i = 0; i < kKinds; i++) {
                place = self->mGroups[i].mPlaces;
                for (n = 0; n < kDrops; n++) {
                    place++->z = 0.0f;
                }
            }
        }
    } else {
        for (i = 0; i < kKinds; i++) {
            self->mGroups[i].mPrim->mFlags &= ~0x3000;
            PrimUseTexture(self->mGroups[i].mPrim, gTextureSet);
            self->mGroups[i].mPrim->mBuffer ^= 1;
        }
    }
    if (gChannels[kChannelMain].mZoom == 0.0f) {
        gChannels[kChannelMain].mZoom = 0.000001f;
    }
    scaleX = kDistance / gChannels[kChannelMain].mZoom;
    if (gChannels[kChannelMain].mHeight == 0.0f) {
        gChannels[kChannelMain].mHeight = 0.000001f;
    }
    scaleY = -kDistance / (7.0f / 6.0f * gChannels[kChannelMain].mWidth / gChannels[kChannelMain].mHeight) / gChannels[kChannelMain].mZoom;
    buffer = self->mGroups[0].mPrim->mBuffer;
    for (i = 0; i < kKinds; i++) {
        place = self->mGroups[i].mPlaces;
        width = self->mGroups[i].mWidths;
        height = self->mGroups[i].mHeights;
        point = self->mGroups[i].mPrim->mPoints[buffer];
        isShown = 0;
        for (k = 0; k < kDrops; k++) {
            if (place->z > 1.0f) {
                x = place->x * scaleX;
                y = place->y * scaleY;
                point[0].x = x - *width;
                point[0].y = y;
                point[0].z = -kDistance;
                point[1].x = x + *width;
                point[1].y = y;
                point[1].z = -kDistance;
                point[2].x = x - *width;
                point[2].y = y + *height;
                point[2].z = -kDistance;
                point[3].x = x + *width;
                point[3].y = y + *height;
                point[3].z = -kDistance;
                point += 4;
                place->y += 0.001f;
                if (place->y > 2.0f) {
                    place->z = 0.0f;
                }
                *height += kDistance * 0.002f;
                isShown = 1;
            } else {
                point[0] = lbl_7F493220;
                point[1] = lbl_7F493220;
                point[2] = lbl_7F493220;
                point[3] = lbl_7F493220;
                point += 4;
            }
            width++;
            height++;
            place++;
        }
        if (!isShown) {
            self->mGroups[i].mPrim->mFlags |= 0x3000;
        }
    }
}

static void BloodScreenEnd(BloodScreen* self) {
    s32 i;

    for (i = 0; i < kKinds; i++) {
        self->mGroups[i].mPrim = fn_7F1C6BB4(self->mGroups[i].mPrim);
    }
    sBloodScreen = NULL;
}

#define CORNER(n, uu, vv, flags) \
    vertex[n].u = uu;            \
    vertex[n].v = vv;            \
    vertex[n].q = 0x1000;        \
    vertex[n].mFlags = flags;    \
    vertex[n].r = 32;            \
    vertex[n].g = 100;           \
    vertex[n].b = 100;           \
    vertex[n].a = 64

static s32 BloodScreenMakePrim(BloodScreen* self, Prim* prim, Texture* texture) {
    Vec4* point;
    PrimVertex* vertex;
    s32 i;
    s32 left = 0, right = 0, top = 0, bottom = 0;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x42;
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    for (i = 0; i < kDrops; i++) {
        point[0] = lbl_7F493220;
        point[1] = lbl_7F493220;
        point[2] = lbl_7F493220;
        point[3] = lbl_7F493220;
        point += 4;
        switch (i % 4) {
        case 0:
            left = 0;
            top = 0;
            right = 0x1000;
            bottom = 0x1000;
            break;
        case 1:
            left = 0x1000;
            top = 0x1000;
            right = 0;
            bottom = 0;
            break;
        case 2:
            left = 0x1000;
            top = 0;
            right = 0;
            bottom = 0x1000;
            break;
        case 3:
            left = 0;
            top = 0x1000;
            right = 0x1000;
            bottom = 0;
            break;
        }
        CORNER(0, left, top, 0x8FFF);
        CORNER(1, right, top, 0x8FFF);
        CORNER(2, left, bottom, 0xFFF);
        CORNER(3, right, bottom, 0xFFF);
        vertex += 4;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kDrops * 4 * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kDrops * 4 * sizeof(PrimVertex));
    return 1;
}

static s32 BloodScreenInit(BloodScreen* self) {
    s32 i, k;
    Prim* prim;
    Texture* textures[kKinds];

    textures[0] = TextureFind(0xA79D6E);
    textures[1] = TextureFind(0xB79D6E);
    textures[2] = TextureFind(0xC79D6E);
    textures[3] = TextureFind(0xD79D6E);
    textures[4] = TextureFind(0xE79D6E);
    for (i = 0; i < kKinds; i++) {
        prim = self->mGroups[i].mPrim = PrimNew(kPrimStrip | kPrimInView | kPrimBlended | kPrimTextured, 1, kDrops * 4, 0);
        if (prim == NULL) {
            return -1;
        }
        BloodScreenMakePrim(self, prim, textures[i]);
        for (k = 0; k < kDrops; k++) {
            self->mGroups[i].mPlaces[k].x = 0.0f;
            self->mGroups[i].mPlaces[k].y = 0.0f;
            self->mGroups[i].mPlaces[k].z = 0.0f;
        }
    }
    self->mNext = 0;
    return 0;
}

void fn_7F1E2AD8(const Vec4* at, s32 r4) {
    s32 drop;
    BloodScreen* self;
    s32 kind;
    s32 now;
    f32 width;

    if (gState->mFlags & 8) {
        return;
    }
    now = SnakeItemInUse();
    if (now == 2 || now == 12 || now == 13 || now == 14 || now == 15) {
        return;
    }
    now = SnakeStance();
    if (now == 4 || now == 6 || now == 7 || now == 19) {
        return;
    }
    if (sBloodScreen == NULL && NewBloodScreen() == (void*)1) {
        return;
    }
    self = sBloodScreen;
    kind = self->mNext % kKinds;
    drop = self->mNext / kKinds;
    if (self->mGroups[kind].mPlaces[drop].z > 1.0f) {
        self->mNext++;
        if (self->mNext >= kKinds * kDrops) {
            self->mNext = 0;
        }
    } else {
        self->mGroups[kind].mPlaces[drop].x = 0.25f * RandomBothWays() + at->x;
        self->mGroups[kind].mPlaces[drop].y = at->y - 0.25f * Random01();
        self->mGroups[kind].mPlaces[drop].z = -kDistance;
        width = 16.0f - 4.0f * Random01();
        self->mGroups[kind].mWidths[drop] = width;
        self->mGroups[kind].mHeights[drop] = 2.0f * width;
        self->mNext++;
        if (self->mNext >= kKinds * kDrops) {
            self->mNext = 0;
        }
    }
}

void* NewBloodScreen(void) {
    BloodScreen* self;

    if (gState->mFlags & 8) {
        return (void*)1;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(BloodScreen), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodScreenUpdate, (ActorFunc)BloodScreenEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BloodScreenInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sBloodScreen = self;
    }
    return self;
}
