#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/GunLamp.h"
#include "Game/WhiteFlash.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Upright pictures in a stage, up to twenty: from afar one texture is seen, from near another, and in between one fades into the other.
   Messages show and hide them. */

#define PICTURES 20

typedef struct DistancePictures {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030 */
    s32 mScript;                    /* 0x034 */
    s32 mCount;                     /* 0x038 */
    s32 mAlpha;                     /* 0x03C  of both together */
    s32 mIsHidden;                  /* 0x040 */
    Prim* mFar;                     /* 0x044 */
    Prim* mNear;                    /* 0x048 */
    Vec4 mPlaces[PICTURES];         /* 0x04C */
    Angles mTurns[PICTURES];        /* 0x18C */
    f32 mWidth, mHeight;            /* 0x22C  from the middle to the edge */
} DistancePictures;
CHECK_SIZEOF(DistancePictures, 0x234);


static void DistancePicturesCorners(f32 width, f32 height, Vec4* place, Angles* turn, Vec4* corners) {
    corners[0].x = -width;
    corners[0].y = -height;
    corners[0].z = 0.0f;
    corners[1].x = width;
    corners[1].y = -height;
    corners[1].z = 0.0f;
    corners[2].x = -width;
    corners[2].y = height;
    corners[2].z = 0.0f;
    corners[3].x = width;
    corners[3].y = height;
    corners[3].z = 0.0f;
    TransformMake(place, turn);
    TransformPoints(corners, corners, 4);
}

#define VERTEX(n, tu, tv, flags)    \
    vertex[n].u = tu;               \
    vertex[n].v = tv;               \
    vertex[n].q = 0x1000;           \
    vertex[n].mFlags = flags;       \
    vertex[n].r = shade;            \
    vertex[n].g = shade;            \
    vertex[n].b = shade;            \
    vertex[n].a = 0

static s32 DistancePicturesMakePrim(DistancePictures* self, f32 width, f32 height, Prim* prim, void* texture, Vec4* places, Angles* turns,
                                    s32 shade) {
    Vec4* points;
    PrimVertex* vertex;
    s32 i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    points = prim->mPoints[0];
    vertex = prim->mVertices[0];
    for (i = 0; i < self->mCount; i++, places++, turns++, points += 4, vertex += 4) {
        DistancePicturesCorners(width, height, places, turns, points);
        VERTEX(0, 0, 0, 0x8FFF);
        VERTEX(1, 0x1000, 0, 0x8FFF);
        VERTEX(2, 0, 0x1000, 0xFFF);
        VERTEX(3, 0x1000, 0x1000, 0xFFF);
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], self->mCount * (4 * sizeof(Vec4)));
    memcpy(prim->mVertices[1], prim->mVertices[0], self->mCount * (4 * sizeof(PrimVertex)));
    return 1;
}

static void DistancePicturesMessages(DistancePictures* self) {
    Message* message;
    s32 count;

    count = MessagesFor(self->mName, &message);
    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsHidden = 1;
            break;
        case 1:
            self->mIsHidden = 0;
            break;
        }
        message--;
    }
}

static void DistancePicturesUpdate(DistancePictures* self) {
    PrimVertex* farVertex;
    PrimVertex* nearVertex;
    Vec4* place;
    s32 i;
    s32 buffer;
    s32 alpha, shown;
    f32 near, far;

    DistancePicturesMessages(self);
    if (lbl_80575D60 != 0 || self->mIsHidden == 1) {
        self->mFar->mHidden |= 0x3000;
        self->mNear->mHidden |= 0x3000;
        return;
    }
    self->mFar->mHidden &= ~0x3000;
    self->mNear->mHidden &= ~0x3000;
    self->mFar->mBuffer ^= 1;
    self->mNear->mBuffer ^= 1;
    buffer = self->mFar->mBuffer;
    if (lbl_8057F520 != 0.0f) {
        near = lbl_8057F520 - -4000.0f;
        if (near < 4096.0f) {
            near = 4096.0f;
        }
        far = 8000.0f + lbl_8057F520;
        if (far > 16773120.0f) {
            far = 16773120.0f;
        }
    } else {
        near = 9000.0f;
        far = 13000.0f;
    }
    farVertex = self->mFar->mVertices[buffer];
    nearVertex = self->mNear->mVertices[buffer];
    place = self->mPlaces;
    for (i = 0; i < 1; i++) {        /* the same counter: once */
        for (i = 0; i < self->mCount; i++) {
            Vec4 way;
            f32 length;

            PSVEC4Subtract(place, &gChannels[0].mCamera.mRow[3], &way);
            length = VecLength(&way);
            if (length > far) {
                alpha = self->mAlpha;
            } else if (length > near) {
                alpha = self->mAlpha * (length - near) / (far - near);
            } else {
                alpha = 0;
            }
            shown = alpha / 2.0f;
            shown = shown < 255 ? shown : 255;
            farVertex[0].a = shown;
            farVertex[1].a = shown;
            farVertex[2].a = shown;
            farVertex[3].a = shown;
            farVertex += 4;
            shown = self->mAlpha - alpha;
            shown = shown < 255 ? shown : 255;
            nearVertex[0].a = shown;
            nearVertex[1].a = shown;
            nearVertex[2].a = shown;
            nearVertex[3].a = shown;
            place++;
            nearVertex += 4;
        }
    }
}

static void DistancePicturesEnd(DistancePictures* self) {
    self->mFar = fn_7F1C6BB4(self->mFar);
    self->mNear = fn_7F1C6BB4(self->mNear);
}

static s32 DistancePicturesInit(DistancePictures* self, s32 name, s32 script) {
    Prim* prim;
    Vec4* place;
    void* farTexture = NULL;
    void* nearTexture = NULL;
    s32 i;

    self->mName = name;
    self->mScript = script;
    self->mAlpha = 48;
    if (ScriptFind('t') != NULL && ScriptMore() != NULL) {
        farTexture = TextureFind(ScriptNextNumber());
    }
    if (ScriptFind('u') != NULL && ScriptMore() != NULL) {
        nearTexture = TextureFind(ScriptNextNumber());
    }
    if (ScriptFind('a') != NULL && ScriptMore() != NULL) {
        self->mAlpha = ScriptNextNumber();
    }
    self->mCount = 0;
    if (ScriptFind('r') != NULL) {
        for (i = 0; i < PICTURES; i++) {
            if (ScriptMore() == NULL) {
                break;
            }
            self->mTurns[i].x = (f32)ScriptNextNumber();
            self->mTurns[i].y = (f32)ScriptNextNumber();
            self->mTurns[i].z = 0;
        }
        self->mCount = i;
    }
    if (ScriptFind('s') != NULL && ScriptMore() != NULL) {
        self->mWidth = ScriptNextNumber();
        self->mHeight = ScriptNextNumber();
    }
    if (ScriptFind('p') != NULL) {
        place = self->mPlaces;
        for (i = 0; i < self->mCount; i++) {
            if (ScriptMore() != NULL) {
                place->x = ScriptNextNumber();
                place->y = ScriptNextNumber();
                place->z = ScriptNextNumber();
                place++;
            }
        }
    }
    prim = self->mFar = PrimNew(kPrimStrip | kPrimTextured | kPrimBlended, 1, self->mCount * 4, 0);
    if (prim == NULL) {
        return -1;
    }
    DistancePicturesMakePrim(self, self->mWidth, self->mHeight, prim, farTexture, self->mPlaces, self->mTurns, 200);
    prim = self->mNear = PrimNew(kPrimStrip | kPrimTextured | kPrimBlended, 1, self->mCount * 4, 0);
    if (prim == NULL) {
        return -1;
    }
    DistancePicturesMakePrim(self, self->mWidth, self->mHeight, prim, nearTexture, self->mPlaces, self->mTurns, 210);
    return 0;
}

void* NewDistancePictures(s32 name, s32 script) {
    DistancePictures* self = ActorNew(6, kActorNoLowMemory, sizeof(DistancePictures), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DistancePicturesUpdate, (ActorFunc)DistancePicturesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (DistancePicturesInit(self, name, script) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
