#include "Game/ScopeShade.h"
#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Game/Picture.h"
#include "Game/Situation.h"
#include "Runtime/Math.h"

/* The frame is two rings of 32 quads: from the hole's edge, where they can be seen through, to a second line, and from there outwards. */

enum { kSides = 32, kRings = 2, kQuads = kRings * kSides };

typedef Pair Quad[4];

typedef struct ScopeShade {
    Actor mActor;                   /* 0x000 */
    Picture* mQuads[kQuads];        /* 0x030 */
    s32 mWay;                       /* 0x130  1: the hole gets smaller, -1: larger, 0: neither */
    s32 mStep;                      /* 0x134 */
    s32 mMode;                      /* 0x138  the last one asked for */
    Pair mMiddle;                   /* 0x13C  half the width and height of the line between the rings, */
    Pair mHole;                     /* 0x144  and of the hole */
} ScopeShade;
CHECK_SIZEOF(ScopeShade, 0x14C);

enum { kSteps = 13 };
#define STEP_X 20.0f
#define STEP_Y 15.0f

static ScopeShade* sShade;

/* sizes: of the middle line and the hole */
static void ScopeShadeCorners(Quad* corners, const Pair* sizes) {
    Pair points[3][64];
    s32 i, next;
    f32 angle, c, s;

    for (i = 0; i < kSides; i++) {
        f32 step = 2.0f * 3.1415937f / kSides;

        angle = i * step;
        c = cos(angle);
        s = sin(angle);
        points[0][i].x = 480.0f * c + 256.0f;
        points[0][i].y = 360.0f * s + 192.0f;
        points[1][i].x = sizes[0].x * c + 256.0f;
        points[1][i].y = sizes[0].y * s + 192.0f;
        points[2][i].x = sizes[1].x * c + 256.0f;
        points[2][i].y = sizes[1].y * s + 192.0f;
    }
    for (i = 0; i < kSides; i++) {
        next = i + 1;
        if (next >= kSides) {
            next = 0;
        }
        (*corners)[0] = points[2][i];
        (*corners)[1] = points[2][next];
        (*corners)[2] = points[1][next];
        (*corners)[3] = points[1][i];
        corners++;
    }
    for (i = 0; i < kSides; i++) {
        next = i + 1;
        if (next >= kSides) {
            next = 0;
        }
        (*corners)[0] = points[1][i];
        (*corners)[1] = points[1][next];
        (*corners)[2] = points[0][next];
        (*corners)[3] = points[0][i];
        corners++;
    }
}

static void ScopeShadeUpdate(ScopeShade* self) {
    Quad corners[kQuads];
    Quad* quad = corners;
    s32 i;

    if (SituationFlagsGet(0x8000)) {
        for (i = 0; i < kQuads; i++) {
            self->mQuads[i]->mFlags |= kPictureUnseen;
        }
    }
    switch (self->mWay) {
    case 1:
        if (self->mStep <= kSteps) {
            self->mMiddle.x -= STEP_X;
            self->mMiddle.y -= STEP_Y;
            self->mHole.x -= STEP_X;
            self->mHole.y -= STEP_Y;
            ScopeShadeCorners(quad, &self->mMiddle);
            for (i = 0; i < kQuads; i++) {
                fn_7F2E1E08(self->mQuads[i], *quad);
                quad++;
            }
            self->mStep++;
        } else {
            self->mStep = 0;
            self->mWay = 0;
        }
        break;
    case -1:
        if (self->mStep <= kSteps) {
            self->mMiddle.x += STEP_X;
            self->mMiddle.y += STEP_Y;
            self->mHole.x += STEP_X;
            self->mHole.y += STEP_Y;
            ScopeShadeCorners(quad, &self->mMiddle);
            for (i = 0; i < kQuads; i++) {
                fn_7F2E1E08(self->mQuads[i], *quad);
                quad++;
            }
            self->mStep++;
        } else {
            self->mStep = 0;
            self->mWay = 0;
        }
        break;
    case 0:
        self->mStep = 0;
        break;
    }
}

static void ScopeShadeEnd(ScopeShade* self) {
    s32 i;

    for (i = 0; i < kQuads; i++) {
        if (self->mQuads[i] != NULL) {
            fn_7F2E18D4(self->mQuads[i]);
        }
    }
    PictureScreenPlain(0);
    sShade = NULL;
}

static s32 ScopeShadeInit(ScopeShade* self, s32 mode, s32 r4) {
    Quad corners[kQuads];
    Picture* picture;
    s32 i;
    Quad* quad = corners;
    s32 k;

    self->mMiddle.x = 510.0f;
    self->mMiddle.y = 382.5f;
    self->mHole.x = 360.0f;
    self->mHole.y = 270.0f;
    ScopeShadeCorners(quad, &self->mMiddle);
    for (i = 0; i < kSides; i++) {
        picture = self->mQuads[i] = fn_7F2E17D4(kPictureCorners, 0, NULL);
        if (picture == NULL) {
            return -1;
        }
        fn_7F2E1E08(picture, *quad);
        quad++;
        fn_7F2E1E54(picture, 0, 0, 0, 0, 0);
        fn_7F2E1E54(picture, 1, 0, 0, 0, 0);
        fn_7F2E1E54(picture, 2, 0, 0, 0, 0x50);
        fn_7F2E1E54(picture, 3, 0, 0, 0, 0x50);
        picture->mAlpha = 0x44;
        picture->mFlags |= 1;
    }
    for (i = 0; i < kSides; i++) {
        picture = self->mQuads[kSides + i] = fn_7F2E17D4(kPictureCorners, 0, NULL);
        if (picture == NULL) {
            return -1;
        }
        fn_7F2E1E08(picture, *quad);
        quad++;
        fn_7F2E1E54(picture, 0, 0, 0, 0, 0x50);
        fn_7F2E1E54(picture, 1, 0, 0, 0, 0x50);
        fn_7F2E1E54(picture, 2, 0, 0, 0, 0x80);
        fn_7F2E1E54(picture, 3, 0, 0, 0, 0x80);
        picture->mAlpha = 0x44;
        picture->mFlags |= 1;
    }
    for (k = 0; k < kRings; k++) {
        for (i = 0; i < kSides; i++) {
            self->mQuads[k * kSides + i]->mFlags &= ~kPictureUnseen;
        }
    }
    PictureScreenPlain(1);
    self->mWay = 1;
    self->mMode = 0;
    return 0;
}

void* NewScopeShade(s32 mode, s32 r4) {
    ScopeShade* self;
    s32 i;

    if (mode < 0) {
        Quad corners[kQuads];
        Quad* quad;

        if (sShade != NULL) {
        quad = corners;
        if (mode == -2) {
            if (sShade->mMode != -2) {
                sShade->mMode = -2;
                sShade->mWay = 1;
                sShade->mStep = 0;
                sShade->mMiddle.x = 510.0f;
                sShade->mMiddle.y = 382.5f;
                sShade->mHole.x = 360.0f;
                sShade->mHole.y = 270.0f;
                ScopeShadeCorners(quad, &sShade->mMiddle);
                for (i = 0; i < kQuads; i++) {
                    fn_7F2E1E08(sShade->mQuads[i], *quad);
                    quad++;
                }
            }
            for (i = 0; i < kQuads; i++) {
                sShade->mQuads[i]->mFlags &= ~kPictureUnseen;
            }
        } else if (sShade->mMode != -1) {
            sShade->mWay = -1;
            sShade->mStep = 0;
            sShade->mMode = -1;
            sShade->mMiddle.x = 510.0f;
            sShade->mMiddle.y = 382.5f;
            sShade->mHole.x = 360.0f;
            sShade->mHole.y = 270.0f;
            sShade->mMiddle.x -= 260.0f;
            sShade->mMiddle.y -= 195.0f;
            sShade->mHole.x -= 260.0f;
            sShade->mHole.y -= 195.0f;
            ScopeShadeCorners(quad, &sShade->mMiddle);
            for (i = 0; i < kQuads; i++) {
                fn_7F2E1E08(sShade->mQuads[i], *quad);
                quad++;
            }
        }
        }
        return NULL;
    } else if (mode > 0) {
        if (sShade != NULL) {
            Quad corners[kQuads];
            Quad* quad = corners;

            for (i = 0; i < kQuads; i++) {
                sShade->mQuads[i]->mFlags |= kPictureUnseen;
            }
            sShade->mMiddle.x = 510.0f;
            sShade->mMiddle.y = 382.5f;
            sShade->mHole.x = 360.0f;
            sShade->mHole.y = 270.0f;
            sShade->mMiddle.x -= 260.0f;
            sShade->mMiddle.y -= 195.0f;
            sShade->mHole.x -= 260.0f;
            sShade->mHole.y -= 195.0f;
            ScopeShadeCorners(quad, &sShade->mMiddle);
            for (i = 0; i < kQuads; i++) {
                fn_7F2E1E08(sShade->mQuads[i], *quad);
                quad++;
            }
        }
        sShade->mMode = 0;          /* also when there is none: the game's mistake */
        return NULL;
    } else {
        if (sShade != NULL) {
            Quad corners[kQuads];
            Quad* quad = corners;

            sShade->mMode = 0;
            sShade->mMiddle.x = 510.0f;
            sShade->mMiddle.y = 382.5f;
            sShade->mHole.x = 360.0f;
            sShade->mHole.y = 270.0f;
            sShade->mMiddle.x -= 260.0f;
            sShade->mMiddle.y -= 195.0f;
            sShade->mHole.x -= 260.0f;
            sShade->mHole.y -= 195.0f;
            ScopeShadeCorners(quad, &sShade->mMiddle);
            for (i = 0; i < kQuads; i++) {
                fn_7F2E1E08(sShade->mQuads[i], *quad);
                quad++;
            }
            for (i = 0; i < kQuads; i++) {
                sShade->mQuads[i]->mFlags &= ~kPictureUnseen;
            }
            return NULL;
        }
    }
    self = ActorNew(9, 0x2000, sizeof(ScopeShade), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScopeShadeUpdate, (ActorFunc)ScopeShadeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ScopeShadeInit(self, mode, r4) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sShade = self;
    }
    return self;
}
