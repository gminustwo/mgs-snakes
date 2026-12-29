#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/Items.h"
#include "Game/SoundPlace.h"
#include "Game/StageReset.h"
#include "Sdk/MTX.h"

/* An infrared beam between two points, that may move up and down. Seen through goggles, in smoke or when it is told to show itself. It
 * runs a script when somebody touches it. */

/* mFlags */
enum {
    kBeamDone = 1,                  /* told by its owner to stop */
    kBeamSmoke = 2,                 /* smoke shows it for a minute */
    kBeamShown = 4,
    kBeamStands = 8,                /* doesn't move */
    kBeamSounded = 0x10,
    kBeamTouched = 0x20,            /* it isn't looked at any more */
    kBeam_40 = 0x40,
    kBeamEnds = 0x80
};

typedef struct Beam {
    Actor mActor;                   /* 0x000 */
    struct BeamLine {
        Prim* mPrim;                /* 0x00 */
        Texture* mTexture;          /* 0x04 */
        f32 mScroll;                /* 0x08  of the picture, 0 to 1 */
        f32 mSpeed;                 /* 0x0C */
        s32 mSmokeTime;             /* 0x10 */
        f32 mBrightness;            /* 0x14 */
        s16 mStep;                  /* 0x18  up or down, every frame */
        s16 mLowest, mHighest;      /* 0x1A */
        u8 x1e_[0xC2];
        Vec4 mMiddle;               /* 0xE0  of the box it moves in */
        Vec4 mReach;                /* 0xF0  from there to its sides */
    } mLine;                        /* 0x030 */
    Vec4 mLast;                     /* 0x130  where Snake was in the frame before */
    s32 mName;                      /* 0x140 */
    s32 mMap;                       /* 0x144 */
    s32 mGoggles;                   /* 0x148  frames he looks through them, up to 60 */
    s32 mLeast;                     /* 0x14C  its brightness is no less */
    s32 mScript;                    /* 0x150 */
    s32 mFlags;                     /* 0x154 */
    s32 x158_[2];
} Beam;
CHECK_OFFSETOF(Beam, mLast, 0x130);
CHECK_SIZEOF(Beam, 0x160);

typedef struct BeamLine BeamLine;

enum { kSmokeFrames = 3600, kGogglesFrames = 60 };

#define ABOVE(x, least) ((x) > (least) ? (x) : (least))



static s32 BeamMake(Beam* self);
static void BeamMakeLine(BeamLine* line);
static void BeamPlace(Beam* self);
static void BeamMakeBox(BeamLine* line);
static s32 BeamLook(Beam* self);
static void BeamDraw(Beam* self);
static void BeamMove(Vec4* a, Vec4* b, s16* step, s16 lowest, s16 highest);
static s32 BeamIsTouched(Beam* self, const Vec4* reach);
static s32 BeamIsCrossed(const Vec4* now, const Vec4* last, const Vec4* middle, const Vec4* reach);
static s32 BeamMessage(void* actor, s32 message, s32 value);

static s32 BeamInit(Beam* self, s32 name, s32 map) {
    self->mName = name;
    self->mMap = map;
    self->mFlags = 0;
    self->mLeast = 0;
    self->mLast = gSnakePosition;
    self->mScript = ScriptNumber('e', 0);
    self->mLine.mStep = ScriptNumber('d', 0);
    ScriptFind('b');
    self->mLine.mLowest = ScriptNextNumber();
    self->mLine.mHighest = ScriptNextNumber();
    ActorSetMessage(self, BeamMessage);
    return BeamMake(self) < 0 ? -1 : 0;
}

static void BeamUpdate(Beam* self) {
    BeamLook(self);
    if (!(self->mFlags & kBeam_40)) {
        self->mLeast--;
        if (self->mLeast < 0) {
            self->mLeast = 0;
        }
    } else {
        self->mFlags &= ~kBeam_40;
    }
    self->mLast = gSnakePosition;
}

static void BeamEnd(Beam* self) {
    if (self->mLine.mPrim != NULL) {
        self->mLine.mPrim = fn_7F1C6BB4(self->mLine.mPrim);
    }
}

static s32 BeamMessage(void* actor, s32 message, s32 value) {
    Beam* self = actor;

    switch (message) {
    case 4:
        self->mFlags |= kBeamTouched;
        self->mGoggles /= 6;
        self->mFlags |= kBeamDone;
        self->mFlags &= ~(kBeamSmoke | kBeamShown);
        self->mLine.mSmokeTime = 0;
        ActorSendToChildren(self, 4, 0);
        break;
    case 1:
        ActorSendToChildren(self, 1, 0);
        break;
    case 0x40:
        if (!(self->mFlags & kBeamSounded)) {
            SoundPlayAt(0x54F, &self->mLine.mMiddle, 1);
            self->mFlags |= kBeamSounded;
        }
        break;
    case 0xFF01:
        self->mActor.mFlags |= kActorEndedByOwner;
        ActorEnd(self);
        return -1;
    }
    return 0;
}

static s32 BeamMake(Beam* self) {
    s32 result = -1;
    BeamLine* line;
    Prim* prim;
    Texture* texture;

    if (self != NULL) {
        line = &self->mLine;
        prim = line->mPrim = PrimNew(kPrimBlended2 | kPrimTextured | 0x10001, 1, 2, 0);
        if (prim != NULL) {
            texture = line->mTexture = TextureFind(0x67A570);
            if (texture != NULL) {
                PrimSetTexture(prim, texture);
                prim->mAlpha = 0x48;
                BeamMakeLine(line);
                BeamPlace(self);
                BeamMakeBox(line);
                line->mSmokeTime = 0;
                self->mFlags &= ~(kBeamSmoke | kBeamShown);
                line->mBrightness = 0.0f;
                result = 0;
            }
        }
    }
    return result;
}

static void BeamMakeLine(BeamLine* line) {
    PrimVertex* vertices = line->mPrim->mVertices[0];
    PrimVertex* copy = line->mPrim->mVertices[1];

    line->mScroll = Random01();
    line->mSpeed = 3.0f * Random01() + 1.0f;
    vertices[0].u = 0;
    vertices[0].v = 0;
    vertices[0].q = 0x1000;
    vertices[0].mFlags = 0x8FFF;
    vertices[0].r = 128;
    vertices[0].g = 0;
    vertices[0].b = 0;
    vertices[0].a = 128;
    copy[0] = vertices[0];
    vertices[1].u = 0x1000;
    vertices[1].v = 0x1000;
    vertices[1].q = 0x1000;
    vertices[1].mFlags = 0xFFF;
    vertices[1].r = 128;
    vertices[1].g = 0;
    vertices[1].b = 0;
    vertices[1].a = 128;
    copy[1] = vertices[1];
    line->mPrim->mFlags |= 0xE000;
}

static void BeamPlace(Beam* self) {
    Prim* prim = self->mLine.mPrim;
    Vec4* points = prim->mPoints[0];
    Vec4* copy = prim->mPoints[1];

    ScriptFind('p');
    points[0].x = ScriptNextNumber();
    points[0].y = ScriptNextNumber();
    points[0].z = ScriptNextNumber();
    copy[0] = points[0];
    points[1].x = ScriptNextNumber();
    points[1].y = ScriptNextNumber();
    points[1].z = ScriptNextNumber();
    copy[1] = points[1];
}

static s32 BeamLook(Beam* self) {
    Vec4 reach;
    s32 isTouched = 0;

    /* Things he can carry that make him wider (the cardboard boxes, a guess). */
    if (gState->mItem == 16 || gState->mItem == 22 || gState->mItem == 23) {
        reach.x = 200.0f;
        reach.y = 0.0f;
        reach.z = 200.0f;
        PSVEC4Add(&self->mLine.mReach, &reach, &reach);
    } else {
        reach = self->mLine.mReach;
    }
    if (!(self->mFlags & kBeamTouched)) {
        isTouched = SnakeActorPtr == NULL ? 0 : BeamIsTouched(self, &reach);
        if (isTouched && self->mScript != 0 && !PlayHasStopped()) {
            ScriptCall(self->mScript, NULL);
            self->mFlags |= kBeamTouched;
        }
    }
    BeamDraw(self);
    return isTouched;
}

static void BeamDraw(Beam* self) {
    Prim* prim = self->mLine.mPrim;
    PrimVertex* vertices = prim->mVertices[prim->mBuffer];
    Vec4* points = prim->mPoints[prim->mBuffer];
    u8 hasGoggles = 0;
    Vec4 way;
    Message* message;
    f32 distance, smoke, goggles, least;
    s32 count;

    PSVEC4Subtract(&self->mLine.mMiddle, &gSnakePosition, &way);
    distance = VecLength(&way);
    if (!(self->mFlags & kBeamDone)) {
        if (distance < 5000.0f && SnakeItemInUse() == 17) {
            hasGoggles = 1;
        }
        count = MessagesFor(self->mName, &message);
        message += count - 1;
        while (--count >= 0) {
            switch (message->mWords[0]) {
            case 0:
                self->mFlags |= kBeamSmoke;
                break;
            case 1:
                self->mFlags &= ~(kBeamSmoke | kBeamShown);
                self->mFlags &= ~kBeamTouched;
                self->mLine.mSmokeTime = 0;
                break;
            case 2:
                self->mFlags |= kBeamShown;
                break;
            case 3:
                self->mFlags |= kBeamStands;
                break;
            case 4:
                self->mFlags &= ~kBeamStands;
                break;
            case 5:
                self->mFlags |= kBeamTouched;
                break;
            case 6:
                self->mFlags |= kBeamEnds;
                break;
            }
            message--;
        }
    }
    if (lbl_80575D58 != 0) {
        if (self->mFlags & kBeamSmoke) {
            lbl_80575D58 = 0;
        }
        self->mFlags |= kBeamSmoke;
    }
    if (self->mFlags & kBeamSmoke) {
        self->mLine.mSmokeTime++;
        if (self->mLine.mSmokeTime > kSmokeFrames) {
            self->mLine.mSmokeTime = 0;
            self->mFlags &= ~kBeamSmoke;
        }
    }
    smoke = 0.0f;
    if (self->mLine.mSmokeTime > 0) {
        if (self->mLine.mSmokeTime < 60) {
            smoke = 64.0f * self->mLine.mSmokeTime / 60.0f;
        } else if (self->mLine.mSmokeTime > kSmokeFrames - 300) {
            smoke = 64.0f * (kSmokeFrames - self->mLine.mSmokeTime) / 300.0f;
        } else {
            smoke = 64.0f;
        }
    }
    if (hasGoggles) {
        self->mGoggles++;
        if (self->mGoggles > kGogglesFrames) {
            self->mGoggles = kGogglesFrames;
        }
    } else {
        self->mGoggles--;
        if (self->mGoggles < 0) {
            self->mGoggles = 0;
        }
    }
    if (self->mFlags & kBeamShown) {
        self->mLine.mBrightness = 64.0f;
    } else if (SnakeItemInUse() == 13 && !(self->mFlags & kBeamDone)) {
        self->mLine.mBrightness = 64.0f;
    } else {
        least = 0.0f;
        if (self->mLeast != 0) {
            least = self->mLeast;
        }
        if (self->mGoggles < kGogglesFrames) {
            goggles = 64.0f * self->mGoggles / 60.0f;
        } else {
            goggles = 64.0f;
        }
        goggles *= (5000.0f - distance) / 5000.0f;
        self->mLine.mBrightness = smoke > goggles ? smoke : goggles;
        self->mLine.mBrightness = self->mLine.mBrightness < least ? least : self->mLine.mBrightness;
    }
    if (SnakeItemInUse() == 13) {
        prim->mFlags &= ~kPrimTextured;
        self->mLine.mBrightness = 255.0f;
    } else {
        prim->mFlags |= kPrimBlended2 | kPrimTextured | 0x10001;
    }
    self->mLine.mScroll += 1.0f / 256.0f * self->mLine.mSpeed;
    if (self->mLine.mScroll >= 1.0f) {
        self->mLine.mScroll = 0.0f;
        self->mLine.mSpeed = 2.0f * Random01() + 1.0f;
    }
    vertices[0].u = 0;
    vertices[0].v = 4096.0f * self->mLine.mScroll;
    vertices[1].u = 0x1000;
    vertices[1].v = 4096.0f * self->mLine.mScroll;
    vertices[0].r = vertices[0].g = vertices[0].b = self->mLine.mBrightness;
    vertices[1].r = vertices[1].g = vertices[1].b = self->mLine.mBrightness;
    if (!(self->mFlags & kBeamStands)) {
        BeamMove(&points[0], &points[1], &self->mLine.mStep, self->mLine.mLowest, self->mLine.mHighest);
    }
    if (self->mFlags & kBeamEnds) {
        ActorEnd(self);
    }
}

static void BeamMove(Vec4* a, Vec4* b, s16* step, s16 lowest, s16 highest) {
    a->y += *step;
    b->y += *step;
    if (a->y > highest) {
        a->y = highest;
        b->y = highest;
        *step = -*step;
    }
    if (a->y < lowest) {
        a->y = lowest;
        b->y = lowest;
        *step = -*step;
    }
}

static s32 BeamIsTouched(Beam* self, const Vec4* reach) {
    Control** list;
    s32 count;
    Vec4* points = self->mLine.mPrim->mPoints[self->mLine.mPrim->mBuffer];
    Vec4 low, high, middle;

    PSVEC4Subtract(&self->mLine.mMiddle, reach, &low);
    PSVEC4Add(&self->mLine.mMiddle, reach, &high);
    list = gControls;
    for (count = gControlCount; count > 0; count--, list++) {
        if (*list != NULL && (*list)->mPosition.y + (*list)->x38_[0] >= points[0].y && BoxHolds(&(*list)->mPosition, &low, &high)) {
            return 1;
        }
    }
    if (gSnakeControl != NULL && gSnakeControl->mPosition.y + gSnakeControl->x38_[0] >= points[0].y
        && BoxHolds(&lbl_80580A90, &low, &high)) {
        return 1;
    }
    middle = self->mLine.mMiddle;
    if (gSnakeControl->mPosition.y + gSnakeControl->x38_[0] >= points[0].y
        && BeamIsCrossed(&gSnakePosition, &self->mLast, &middle, reach)) {
        return 1;
    }
    return 0;
}

static void BeamMakeBox(BeamLine* line) {
    Vec4* points = line->mPrim->mPoints[line->mPrim->mBuffer];

    line->mMiddle.x = 0.5f * (points[0].x + points[1].x);
    line->mMiddle.y = 0.5f * (line->mLowest + line->mHighest);
    line->mMiddle.z = 0.5f * (points[0].z + points[1].z);
    line->mReach.x = ABOVE(0.5f * (points[1].x - points[0].x), 40.0f);
    line->mReach.y = ABOVE(0.5f * (line->mHighest - line->mLowest), 40.0f);
    line->mReach.z = ABOVE(0.5f * (points[1].z - points[0].z), 40.0f);
}

/* Whether the way from the last place to this one goes through the upright rectangle across the box. */
static s32 BeamIsCrossed(const Vec4* now, const Vec4* last, const Vec4* middle, const Vec4* reach) {
    Vec4 corners[5];                /* the last one isn't used */
    Vec4 edges[6];                  /* of the two triangles it is made of */
    Vec4 normal, half, way, at;
    f32 sides[3];
    Vec4 cross;
    f32 toPlane, along;
    s32 i, k;

    half.x = AbsF(reach->x);
    half.y = AbsF(reach->y);
    half.z = AbsF(reach->z);
    half.w = 0.0f;
    PSVEC4Subtract(middle, &half, &corners[0]);
    PSVEC4Add(middle, &half, &corners[2]);
    edges[0].x = 0.0f;
    edges[0].y = 2.0f * half.y;
    edges[0].z = 0.0f;
    edges[0].w = 0.0f;
    edges[1].x = 2.0f * half.x;
    edges[1].y = 0.0f;
    edges[1].z = 2.0f * half.z;
    edges[1].w = 0.0f;
    PSVEC4Scale(&half, &edges[2], -2.0f);
    edges[3].x = 0.0f;
    edges[3].y = 2.0f * -half.y;
    edges[3].z = 0.0f;
    edges[3].w = 0.0f;
    edges[4].x = 2.0f * -half.x;
    edges[4].y = 0.0f;
    edges[4].z = 2.0f * -half.z;
    edges[4].w = 0.0f;
    PSVEC4Scale(&half, &edges[5], 2.0f);
    PSVEC4Add(&edges[0], &corners[0], &corners[1]);
    PSVEC4Add(&edges[1], &corners[0], &corners[3]);
    fn_7F1156FC(&normal, &edges[0], &edges[1]);
    VecNormalize(&normal, &normal);
    PSVEC4Subtract(&corners[0], now, &way);
    toPlane = PSVECDotProduct(&way, &normal);
    PSVEC4Subtract(last, now, &way);
    along = PSVECDotProduct(&way, &normal);
    if (along == 0.0f || (along = toPlane / along) < 0.0f || 1.0f < along) {
        return 0;
    }
    PSVEC4Scale(&way, &way, along);
    PSVEC4Add(&way, now, &at);
    for (i = 0; i < 2; i++) {
        for (k = 0; k < 3; k++) {
            PSVEC4Subtract(&at, &corners[(i * 2 + k) % 4], &way);
            fn_7F1156FC(&cross, &way, &edges[i * 3 + k]);
            sides[k] = PSVECDotProduct(&cross, &normal);
        }
        if ((sides[0] >= 0.0f && sides[1] >= 0.0f && sides[2] >= 0.0f) || (sides[0] <= 0.0f && sides[1] <= 0.0f && sides[2] <= 0.0f)) {
            return 1;
        }
    }
    return 0;
}

void* NewBeam(s32 name, s32 map) {
    Beam* self = ActorNew(6, 0x2000, sizeof(Beam), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BeamUpdate, (ActorFunc)BeamEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BeamInit(self, name, map) != 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
