#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Game/FortElevatorButton.h"
#include "Game/PrimMake.h"
#include "Game/PutElevator.h"
#include "Game/PutTools.h"
#include "Game/SoundPlace.h"

/* The lit button of an elevator (Game/FortElevatorButton.h). */

typedef struct FortElevatorButton {
    Actor mActor;                   /* 0x00 */
    Vec4 mOn, mOff;                 /* 0x30 */
    Prim* mPrim;                    /* 0x50 */
    s32 mBlinks;                    /* 0x54  twice as many as are left, below 0: it goes to mOff; -1 to 1: it is still */
    s32 mName;                      /* 0x58 */
} FortElevatorButton;
CHECK_SIZEOF(FortElevatorButton, 0x5C);

enum { kCorners = 4 };

static void ButtonPlace(FortElevatorButton* self, Vec4* points, s32 isOn) {
    Vec4 at = *(isOn ? &self->mOn : &self->mOff);
    f32 y1, z, w, x1, x2, y2, y;
    Vec4 corners[kCorners];
    s32 i;

    x1 = at.x - 200.0f;
    y = at.y;
    y1 = y + 200.0f;
    x2 = at.x + 200.0f;
    y2 = y - 200.0f;
    z = at.z;
    w = at.w;
    corners[0].x = x1;
    corners[0].y = y1;
    corners[0].z = z;
    corners[0].w = w;
    corners[1].x = x2;
    corners[1].y = y1;
    corners[1].z = z;
    corners[1].w = w;
    corners[2].x = x1;
    corners[2].y = y2;
    corners[2].z = z;
    corners[2].w = w;
    corners[3].x = x2;
    corners[3].y = y2;
    corners[3].z = z;
    corners[3].w = w;
    for (i = 0; i < kCorners; i++) {
        points[i] = corners[i];
    }
}

static void ButtonRead(FortElevatorButton* self, PrimVertex* vertices) {
    Message* message;
    s32 left, i;

    for (left = MessagesFor(self->mName, &message); left > 0; left--, message++) {
        switch (message->mWords[0]) {
        case 0:
            self->mBlinks = 4;
            break;
        case 1:
            self->mBlinks = -4;
            break;
        case 2:
            for (i = 0; i < kCorners; i++) {
                vertices[i].r = 0x10;
                vertices[i].g = 0x40;
                vertices[i].b = 0x64;
            }
            break;
        case 3:
            for (i = 0; i < kCorners; i++) {
                vertices[i].r = 0x64;
                vertices[i].g = 0x20;
                vertices[i].b = 8;
            }
            break;
        case 4:
            for (i = 0; i < kCorners; i++) {
                vertices[i].a = 0;
            }
            self->mBlinks = -2;
            break;
        case 5:
            for (i = 0; i < kCorners; i++) {
                vertices[i].a = 0;
            }
            self->mBlinks = 2;
            break;
        }
    }
}

static void ButtonUpdate(FortElevatorButton* self) {
    Prim* prim = self->mPrim;
    Vec4* points;
    Vec4* oldPoints = prim->mPoints[prim->mBuffer];
    PrimVertex* old = prim->mVertices[prim->mBuffer];
    PrimVertex* vertices;
    s32 i;

    prim->mBuffer ^= 1;
    points = prim->mPoints[prim->mBuffer];
    vertices = prim->mVertices[prim->mBuffer];
    for (i = 0; i < kCorners; i++) {
        vertices[i].a = old[i].a;
        vertices[i].r = old[i].r;
        vertices[i].g = old[i].g;
        vertices[i].b = old[i].b;
    }
    ButtonRead(self, vertices);
    if (self->mBlinks / 2 != 0) {
        if (vertices[0].a != 0) {
            vertices[0].a -= vertices[0].a > 3 ? 3 : vertices[0].a;
        } else {
            vertices[0].a = 0x80;
            self->mBlinks += self->mBlinks > 0 ? -1 : 1;
            if (self->mBlinks / 2 == 0) {
                vertices[0].r = 0x64;
                vertices[0].g = 0x20;
                vertices[0].b = 8;
                ButtonPlace(self, points, self->mBlinks);
                for (i = 1; i < kCorners; i++) {
                    vertices[i].r = vertices[0].r;
                    vertices[i].g = vertices[0].g;
                    vertices[i].b = vertices[0].b;
                }
                if (fn_7F3445C0() == 0) {
                    SoundPlayAt(0x2B4, &self->mOn, 1);
                }
            } else {
                if (fn_7F3445C0() == 0) {
                    SoundPlayAt(0x2B3, &self->mOn, 1);
                }
            }
        }
        for (i = 1; i < kCorners; i++) {
            vertices[i].a = vertices[0].a;
        }
    } else {
        for (i = 0; i < kCorners; i++) {
            points[i] = oldPoints[i];
        }
    }
}

static void ButtonEnd(FortElevatorButton* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static s32 ButtonInit(FortElevatorButton* self, s32 name, const Vec4* on, const Vec4* off, s32 isOn) {
    self->mOn = *on;
    self->mOff = *off;
    self->mOff.w = self->mOn.w = 1.0f;
    self->mName = name;
    if ((self->mPrim = fn_7F33BF18(1, 0x1F5BC5, 0x48, 0x80644010)) == NULL) {
        return Complain("No Prim(no memory) : NewFortElevatorButton\n");
    }
    ButtonPlace(self, self->mPrim->mPoints[0], isOn);
    ButtonPlace(self, self->mPrim->mPoints[1], isOn);
    return 0;
}

void* NewFortElevatorButton(s32 name, const Vec4* on, const Vec4* off, s32 isOn) {
    FortElevatorButton* self = ActorNew(6, 0x2000, sizeof(FortElevatorButton), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ButtonUpdate, (ActorFunc)ButtonEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ButtonInit(self, name, on, off, isOn) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
