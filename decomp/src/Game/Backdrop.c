#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Game/PrimTools.h"
#include "Runtime/String.h"

/* Four textured walls around two rings of points, shown and hidden by messages. Its texture alternates every frame. */

typedef struct Vertex {
    u8 r, g, b, a;                  /* 0x0 */
    s16 u, v;                       /* 0x4  4096 = the whole picture */
    s16 q;                          /* 0x8 */
    u16 mFlags;                     /* 0xA */
} Vertex;
CHECK_SIZEOF(Vertex, 0xC);

typedef struct Backdrop {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    s32 mScript;                    /* 0x34 */
    Message* mMessages;             /* 0x38 */
    u8 mIsHidden;                   /* 0x3C */
    s32 mColorTop;                  /* 0x40 */
    s32 mColorBottom;               /* 0x44 */
    s32 mTexture;                   /* 0x48 */
    Prim* mPrim;                    /* 0x4C */
} Backdrop;
CHECK_SIZEOF(Backdrop, 0x50);

void BackdropMessages(Backdrop* self) {
    Message* message;
    s32 i, count;

    count = MessagesFor(self->mName, &self->mMessages);
    message = self->mMessages;
    for (i = 0; i < count; i++, message++) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsHidden = 0;
            self->mPrim->mHidden &= ~0x3000;
            break;
        case 1:
            self->mIsHidden = 1;
            self->mPrim->mHidden |= 0x3000;
            break;
        }
    }
}


void BackdropUpdate(Backdrop* self) {
    BackdropMessages(self);
    if (!self->mIsHidden) {
        PrimUseTexture(self->mPrim, gTextureSet);
        self->mPrim->mBuffer ^= 1;
    }
}

void BackdropEnd(Backdrop* self) {
    self->mPrim = PrimEnd(self->mPrim);
}


extern const f32 kStart, kEnd;

/* One corner: its place, its picture's place, color 1 (top) or 2 (bottom), and whether it only starts a new strip (0x8000). */
#define POINT(n, at, color, tu, tv, flags) \
    points[n] = at;                        \
    vertices[n].u = tu;                    \
    vertices[n].v = tv;                    \
    vertices[n].r = r##color;              \
    vertices[n].g = g##color;              \
    vertices[n].b = b##color;              \
    vertices[n].a = a##color;              \
    vertices[n].q = 0x1000;                \
    vertices[n].mFlags = flags

s32 BackdropMakePrim(Backdrop* self, void* texture, u64 alpha, s32 priority, Vec4* top, Vec4* bottom) {
    Prim* prim = self->mPrim;
    Vec4* points; Vec4* points2; Vertex* vertices; Vertex* vertices2;
    u8 r1, g1, b1, a1, r2, g2, b2, a2;
    prim->mPriority = priority;
    PrimSetTexture(prim, texture);
    prim->mAlpha = alpha;
    points = prim->mPoints[0];
    points2 = prim->mPoints[1];
    vertices = prim->mVertices[0];
    vertices2 = prim->mVertices[1];
    r1 = (self->mColorTop & 0xFF000000) >> 24;
    g1 = (self->mColorTop & 0xFF0000) >> 16;
    b1 = (self->mColorTop & 0xFF00) >> 8;
    a1 = self->mColorTop & 0xFF;
    r2 = (self->mColorBottom & 0xFF000000) >> 24;
    g2 = (self->mColorBottom & 0xFF0000) >> 16;
    b2 = (self->mColorBottom & 0xFF00) >> 8;
    a2 = self->mColorBottom & 0xFF;
    POINT(0, top[0], 1, kStart, kStart, 0x8FFF);
    POINT(1, bottom[0], 2, kStart, kEnd, 0x8FFF);
    POINT(2, top[1], 1, kEnd, kStart, 0xFFF);
    POINT(3, bottom[1], 2, kEnd, kEnd, 0xFFF);
    POINT(4, top[0], 1, kEnd, kStart, 0x8FFF);
    POINT(5, top[3], 1, kStart, kStart, 0x8FFF);
    POINT(6, bottom[0], 2, kEnd, kEnd, 0xFFF);
    POINT(7, bottom[3], 2, kStart, kEnd, 0xFFF);
    POINT(8, top[1], 1, kEnd, kStart, 0x8FFF);
    POINT(9, top[2], 1, kStart, kStart, 0x8FFF);
    POINT(10, bottom[1], 2, kEnd, kEnd, 0xFFF);
    POINT(11, bottom[2], 2, kStart, kEnd, 0xFFF);
    POINT(12, top[3], 1, kStart, kStart, 0x8FFF);
    POINT(13, top[2], 1, kEnd, kStart, 0x8FFF);
    POINT(14, bottom[3], 2, kStart, kEnd, 0xFFF);
    POINT(15, bottom[2], 2, kEnd, kEnd, 0xFFF);
    memcpy(points2, points, 0x100);
    memcpy(vertices2, vertices, 0xC0);
    return 1;
}


s32 BackdropInit(Backdrop* self, s32 name, s32 script) {
    Vec4 top[4];
    Vec4 bottom[4];
    void* texture;
    char* at;
    s32 i;

    self->mName = name;
    self->mScript = script;
    self->mIsHidden = 1;
    at = ScriptFind('p');
    if (at != NULL) {
        for (i = 0; i < 4; i++) {
            ScriptVector(at, &top[i]);
            top[i].w = 1.0f;
        }
        for (i = 0; i < 4; i++) {
            ScriptVector(at, &bottom[i]);
            bottom[i].w = 1.0f;
        }
    }
    self->mColorTop = ScriptNumber('c', 0x34323030);
    self->mColorBottom = ScriptNumber('d', 0x34323030);
    self->mTexture = ScriptNumber('t', 0xA76C93);
    self->mPrim = PrimNew(0xB0002, 4, 4, 0);
    if (self->mPrim == NULL) {
        return -1;
    }
    texture = TextureFind(self->mTexture);
    BackdropMakePrim(self, texture, 0x48, 10000, top, bottom);
    return 0;
}

void* NewBackdrop(s32 name, s32 script) {
    Backdrop* self = ActorNew(9, kActorNoLowMemory, sizeof(Backdrop), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BackdropUpdate, (ActorFunc)BackdropEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BackdropInit(self, name, script) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

const f32 kStart = 0.0f;
const f32 kEnd = 0.95f * 4096.0f;
