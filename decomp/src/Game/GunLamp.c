#include "Game/GunLamp.h"
#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/BeamSources.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/RandomTables.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* The lamp on a gun: a beam of 24 dots, a glow and a core where the lamp is, and a glare over the picture for who looks into it. From
   near it is a bright lamp, from afar only a beam. */

#define BEAM 24
#define SCREEN 51.0f                /* how far before the eye the glare is */

typedef struct GunLamp {
    Actor mActor;                   /* 0x00 */
    s32* mMap;                      /* 0x30  its owner's */
    f32 mFar;                       /* 0x34  0: near, 1: far away; goes there in steps */
    Matrix* mGun;                   /* 0x38 */
    s32 mKind;                      /* 0x3C  which gun */
    s32* mState;                    /* 0x40  its owner's; 0: off, 1: on, 2: on and it glares, -1: it ends */
    Vec4 mPosition;                 /* 0x44 */
    Angles mTurn;                   /* 0x54  of the beam */
    Prim* mBeam;                    /* 0x5C */
    Prim* mGlow;                    /* 0x60 */
    Prim* mCore;                    /* 0x64 */
    Prim* mGlare;                   /* 0x68 */
} GunLamp;
CHECK_SIZEOF(GunLamp, 0x6C);

static Vec4 sBeam[BEAM];            /* 8057F530  straight down from the lamp */

static void GunLampHideFromMain(GunLamp* self) {
    self->mBeam->mHidden |= 0x1000;
    self->mGlow->mHidden |= 0x1000;
    self->mCore->mHidden |= 0x1000;
    self->mGlare->mHidden |= 0x1000;
}

static void GunLampHide(GunLamp* self) {
    self->mBeam->mHidden |= 0x3000;
    self->mGlow->mHidden |= 0x3000;
    self->mCore->mHidden |= 0x3000;
    self->mGlare->mHidden |= 0x3000;
}

static void GunLampShow(GunLamp* self) {
    self->mBeam->mHidden &= ~0x3000;
    PrimUseTexture(self->mBeam, *self->mMap);
    self->mGlow->mHidden &= ~0x3000;
    PrimUseTexture(self->mGlow, *self->mMap);
    self->mCore->mHidden &= ~0x3000;
    PrimUseTexture(self->mCore, *self->mMap);
    self->mGlare->mHidden |= 0x3000;
}

/* where the lamp is on each kind of gun */
static Vec4 sPlace0 = {19.5f, -735.0f, 27.0f, 1.0f};
static Vec4 sPlace1 = {-12.5f, -464.3f, 93.0f, 1.0f};
static Vec4 sPlace2 = {54.0f, -100.0f, 203.0f, 1.0f};
static Vec4 sPlace3 = {17.5f, -297.0f, 20.5f, 1.0f};
static Vec4 sPlace4 = {0.0f, -180.0f, 100.0f, 1.0f};
static Vec4 sPlace5 = {20.0f, -627.0f, 27.0f, 1.0f};
static Vec4 sPlace6 = {27.27f, -513.69f, 109.91f, 1.0f};
static Vec4 sPlace7 = {49.5f, -800.0f, 77.5f, 1.0f};

void GunLampUpdate(GunLamp* self) {
    Vec4 beam[BEAM];
    Matrix matrix;
    Vec4 at, way, look, eye;
    Angles turn;
    PrimSprite* sprite;
    s32 others, maps, buffer, count, i;
    f32 facing, scaleX, scaleY, seen, zoom, length, near, far, goal, step;

    if (self->mMap == NULL) {
        ActorEnd(self);
        return;
    }
    self->mPosition = self->mGun->mRow[3];
    TransformSet(&gChannels[kChannelMain].mView);
    PSVEC4Subtract(&self->mPosition, &gChannels[kChannelMain].mCamera.mRow[3], &way);
    TransformDirections(&way, &way, 1);
    others = ChannelMaps(kChannelSecond);
    maps = ChannelMaps(kChannelMain);
    maps |= others;
    if (*self->mState == -1) {
        GunLampHide(self);
        BeamSourceRemove(&self->mPosition);
        ActorEnd(self);
        return;
    }
    if (*self->mState == 0 || !(*self->mMap & maps)) {
        GunLampHide(self);
        BeamSourceRemove(&self->mPosition);
        return;
    }
    if (*self->mState == 1 || (*self->mState == 2 && SnakeStatus(2, 0))) {
        GunLampShow(self);
        if (!(*self->mMap & maps)) {
            BeamSourceRemove(&self->mPosition);
        } else {
            BeamSourceAdd(&self->mPosition, &self->mTurn);
        }
    }
    if (way.z > 0.0f) {
        GunLampHideFromMain(self);
    }
    zoom = gChannels[kChannelMain].mZoom;
    scaleX = SCREEN / zoom;
    scaleY = SCREEN / (7.0f / 6.0f * gChannels[kChannelMain].mWidth / gChannels[kChannelMain].mHeight) / zoom;
    eye = gChannels[kChannelMain].mCamera.mRow[3];
    PSVEC4Subtract(&self->mPosition, &eye, &way);
    length = VecLength(&way);
    if (lbl_8057F520 != 0.0f) {
        near = lbl_8057F520 - 500.0f;
        if (near < 4096.0f) {
            near = 4096.0f;
        }
        far = 3000.0f + lbl_8057F520;
        if (far > 16773120.0f) {
            far = 16773120.0f;
        }
    } else {
        near = 4500.0f;
        far = 8000.0f;
    }
    far *= 0.5f * zoom;
    near *= 0.5f * zoom;
    if (length > far) {
        goal = 1.0f;
    } else if (length > near) {
        goal = (length - near) / (far - near);
    } else {
        goal = 0.0f;
    }
    step = goal - self->mFar;
    if (step > 0.05f) {
        self->mFar += 0.05f;
    } else if (step < -0.05f) {
        self->mFar -= 0.05f;
    }
    self->mBeam->mBuffer ^= 1;
    self->mGlow->mBuffer ^= 1;
    self->mCore->mBuffer ^= 1;
    self->mGlare->mBuffer ^= 1;
    buffer = self->mBeam->mBuffer;
    TransformSet(self->mGun);
    switch (self->mKind) {
    case 0:
        TransformMove(&sPlace0);
        break;
    case 1:
        TransformMove(&sPlace1);
        break;
    case 2:
        TransformMove(&sPlace2);
        turn.x = 0;
        turn.y = 0;
        turn.z = 0x400;
        TransformTurn(&turn);
        break;
    case 3:
        TransformMove(&sPlace3);
        break;
    case 4:
        TransformMove(&sPlace4);
        turn.x = -0x400;
        turn.y = 0;
        turn.z = 0;
        TransformTurn(&turn);
        break;
    case 5:
        TransformMove(&sPlace5);
        break;
    case 6:
        TransformMove(&sPlace6);
        break;
    case 7:
        TransformMove(&sPlace7);
        break;
    }
    TransformGet2(&matrix);
    at = matrix.mRow[3];
    PSVEC4Subtract(&eye, &at, &way);
    VecNormalize(&way, &way);
    PSVEC4Scale(&way, &way, 100.0f);
    PSVEC4Add(&at, &way, &at);
    way.x = 0.0f;
    way.y = 1.0f;
    way.z = 0.0f;
    TransformDirections(&way, &way, 1);
    PSVEC4Subtract(&matrix.mRow[3], &eye, &look);
    VecNormalize(&look, &look);
    facing = PSVECDotProduct(&look, &way);
    facing = facing > 0.0f ? facing : -facing;
    seen = 1.0f - 0.5f * facing;
    count = 24.0f * seen;
    if (count < 0) {
        count = 0;
    } else if (count > BEAM) {
        count = BEAM;
    }
    if (self->mKind == 3 || self->mKind == 4) {
        LightAddPoint(&self->mPosition, 1250.0f, 2500.0f, 0x202020, 0x100);
        Vec4sScale(beam, sBeam, BEAM, seen);
        TransformPoints(beam, self->mBeam->mPoints[buffer], BEAM);
        fn_7F1C6BF4(&self->mPosition, &self->mBeam->mPoints[buffer][BEAM - 1], &self->mTurn);
        sprite = self->mBeam->mVertices[buffer];
        for (i = 0; i < count; i++) {
            sprite->mWidth = sprite->mHeight = ((s32)(320.0f * self->mFar) + i * 10 + 30) * 3;
            sprite->a = ((s32)(24.0f * (1.0f - self->mFar) * (count - i) / count) + 8) / 4;
            sprite++;
        }
        for (i = count; i < BEAM; i++) {
            sprite->mWidth = sprite->mHeight = 0;
            sprite->a = 0;
            sprite++;
        }
    } else {
        Vec4sScale(beam, sBeam, BEAM, seen);
        TransformPoints(beam, self->mBeam->mPoints[buffer], BEAM);
        fn_7F1C6BF4(&self->mPosition, &self->mBeam->mPoints[buffer][BEAM - 1], &self->mTurn);
        sprite = self->mBeam->mVertices[buffer];
        for (i = 0; i < count; i++) {
            s32 number = BEAM - count + i;

            sprite->a = 2.0f + (1.0f - self->mFar) * (24.0f * number) / 24.0f;
            sprite->mWidth = sprite->mHeight = (s32)(320.0f * self->mFar) + number * 12 + 30;
            sprite++;
        }
        for (i = count; i < BEAM; i++) {
            sprite->mWidth = sprite->mHeight = 0;
            sprite->a = 0;
            sprite++;
        }
    }
    self->mGlow->mPoints[buffer][0] = at;
    sprite = self->mGlow->mVertices[buffer];
    sprite->mWidth = sprite->mHeight = 300.0f + 400.0f * self->mFar;
    sprite->a = 48.0f * self->mFar;
    self->mCore->mPoints[buffer][0] = at;
    sprite = self->mCore->mVertices[buffer];
    sprite->mWidth = sprite->mHeight = 100.0f + 120.0f * (1.0f - self->mFar);
    sprite->a = 28.0f * (1.0f - self->mFar);
    if (*self->mState == 2 && SnakeStatus(2, 0)) {
        Vec4* points;
        PrimVertex* vertices;
        s32 alpha;
        f32 size;

        vertices = self->mGlare->mVertices[buffer];
        points = self->mGlare->mPoints[buffer];
        TransformSet(&gChannels[kChannelMain].mWorldToScreen);
        TransformPoints(&matrix.mRow[3], &way, 1);
        if (fn_7F10B744(MapsGrounds(*self->mMap), &self->mPosition, &eye, 5, 0x10, 0x10)) {
            alpha = 0;
            size = 0.0f;
        } else {
            f32 part;
            s32 much;

            TransformSet(&gChannels[kChannelMain].mView);
            at.x = 0.0f;
            at.y = 1.0f;
            at.z = 0.0f;
            TransformDirections(&at, &at, 1);
            part = at.z > 0.0f ? at.z * facing : 0.0f;
            much = 64.0f * part * (1.0f - self->mFar);
            alpha = (f32)(much * (much * much)) / 64.0f / 64.0f;
            if (alpha < 0) {
                alpha = 0;
            } else if (alpha > 64.0f) {
                alpha = 64;
            }
            size = 12.5f + 50.0f * part * (1.0f - self->mFar);
            if (size < 0.0f) {
                size = 0.0f;
            } else if (size > 50.0f) {
                size = 50.0f;
            }
        }
        if (way.z < way.w) {
            way.w = way.w > 0.0f ? way.w : -way.w;
            way.x = scaleX * way.x / way.w;
            way.y = scaleY * way.y / way.w;
            vertices[0].a = alpha;
            vertices[1].a = alpha;
            vertices[2].a = alpha;
            vertices[3].a = alpha;
            points[0].z = SCREEN;
            points[0].x = way.x - size;
            points[0].y = way.y - size;
            points[1].z = SCREEN;
            points[1].x = way.x + size;
            points[1].y = way.y - size;
            points[2].z = SCREEN;
            points[2].x = way.x - size;
            points[2].y = way.y + size;
            points[3].z = SCREEN;
            points[3].x = way.x + size;
            points[3].y = way.y + size;
        } else {
            vertices[0].a = 0;
            vertices[1].a = 0;
            vertices[2].a = 0;
            vertices[3].a = 0;
            points[0] = lbl_7F493220;
            points[1] = lbl_7F493220;
            points[2] = lbl_7F493220;
            points[3] = lbl_7F493220;
        }
    }
}

void GunLampEnd(GunLamp* self) {
    self->mBeam = fn_7F1C6BB4(self->mBeam);
    self->mGlow = fn_7F1C6BB4(self->mGlow);
    self->mCore = fn_7F1C6BB4(self->mCore);
    self->mGlare = fn_7F1C6BB4(self->mGlare);
    BeamSourceRemove(&self->mPosition);
}

static void GunLampMakeSprites(GunLamp* self, Prim* prim, Texture* texture, s32 count, s32 points, s32 bright) {
    PrimSprite* sprite;
    s32 buffer, i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    for (buffer = 0; buffer < 2; buffer++) {
        sprite = prim->mVertices[buffer];
        for (i = 0; i < count; i++) {
            for (k = 0; k < points; k++) {
                sprite->u0 = 0;
                sprite->v0 = 0;
                sprite->u1 = 0x1000;
                sprite->v1 = 0x1000;
                sprite->mWidth = 0;
                sprite->mHeight = 0;
                sprite->b = bright;
                sprite->g = bright;
                sprite->r = bright;
                sprite->a = 0;
                sprite++;
            }
        }
    }
}

#define VERTEX(n, tu, tv, flags) \
    vertices[n].u = tu;          \
    vertices[n].v = tv;          \
    vertices[n].q = 0x1000;      \
    vertices[n].mFlags = flags;  \
    vertices[n].b = bright;      \
    vertices[n].g = bright;      \
    vertices[n].r = bright;      \
    vertices[n].a = 0

static void GunLampMakeGlare(GunLamp* self, Prim* prim, Texture* texture, s32 bright) {
    PrimVertex* vertices;
    s32 buffer;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    for (buffer = 0; buffer < 2; buffer++) {
        vertices = prim->mVertices[buffer];
        VERTEX(0, 0, 0, 0x8FFF);
        VERTEX(1, 0x1000, 0, 0x8FFF);
        VERTEX(2, 0, 0x1000, 0xFFF);
        VERTEX(3, 0x1000, 0x1000, 0xFFF);
    }
}

s32 GunLampInit(GunLamp* self, Matrix* gun, s32* state, s32 kind, s32* map) {
    Prim* prim;
    Texture* texture;
    s32 i;

    self->mMap = map;
    self->mFar = 0.0f;
    self->mKind = kind;
    self->mGun = gun;
    self->mState = state;
    texture = TextureFind(0xBBA1ED);
    prim = self->mBeam = PrimNew(0xA0004, 1, BEAM, 0);
    if (prim == NULL) {
        return -1;
    }
    MemClear(prim->mPoints[0], BEAM * sizeof(Vec4));
    MemClear(prim->mPoints[1], BEAM * sizeof(Vec4));
    prim->mPriority = 4000;
    GunLampMakeSprites(self, prim, texture, 1, BEAM, 0xC0);
    for (i = 0; i < BEAM; i++) {
        sBeam[i].x = 0.0f;
        sBeam[i].y = -(f32)(i * 800 / (BEAM - 1));
        sBeam[i].z = 0.0f;
    }
    texture = TextureFind(0x36D73B);
    prim = self->mGlow = PrimNew(0xA0004, 1, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    MemClear(prim->mPoints[0], sizeof(Vec4));
    MemClear(prim->mPoints[1], sizeof(Vec4));
    prim->mPriority = 4000;
    GunLampMakeSprites(self, prim, texture, 1, 1, 0xFF);
    texture = TextureFind(0xBA1EC);
    prim = self->mCore = PrimNew(0xA0004, 1, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    MemClear(prim->mPoints[0], sizeof(Vec4));
    MemClear(prim->mPoints[1], sizeof(Vec4));
    prim->mPriority = 4000;
    GunLampMakeSprites(self, prim, texture, 1, 1, 0x80);
    texture = TextureFind(0x36D73B);
    prim = self->mGlare = PrimNew(0xA0402, 1, 4, 0);
    if (prim == NULL) {
        return -1;
    }
    MemClear(prim->mPoints[0], 4 * sizeof(Vec4));
    MemClear(prim->mPoints[1], 4 * sizeof(Vec4));
    prim->mPriority = 4000;
    GunLampMakeGlare(self, prim, texture, 0xFF);
    GunLampShow(self);
    BeamSourceAdd(&self->mPosition, &self->mTurn);
    return 0;
}

void* fn_7F207F3C(Matrix* gun, s32* isOn, s32 kind, s32* map) {
    GunLamp* self = ActorNew(10, kActorNoLowMemory, sizeof(GunLamp), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GunLampUpdate, (ActorFunc)GunLampEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GunLampInit(self, gun, isOn, kind, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
