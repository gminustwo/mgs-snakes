#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/Meryl.h"
#include "Game/Walls.h"

/* A thing of two models that stands somewhere with a box of walls around the second one. The dog tag of the script's option 'j' falls to
 * the floor next to it at once. */

typedef struct TagHolder {
    Actor mActor;                   /* 0x000 */
    Body mBody;                     /* 0x030 */
    Body mBody2;                    /* 0x05C */
    s32 mName;                      /* 0x088 */
    s32 mModel;                     /* 0x08C */
    s32 mModel2;                    /* 0x090 */
    Angles mTurn;                   /* 0x094  option 'b' */
    Angles mTurn2;                  /* 0x09C  option 'd' */
    Vec4 mPlace;                    /* 0x0A4  option 'a' */
    Vec4 mPlace2;                   /* 0x0B4  option 'c' */
    Vec4 mTagPlace;                 /* 0x0C4  option 'e' */
    void* mWalls[5][4];             /* 0x0D4  nobody makes these */
    void* mWalls2[5][4];            /* 0x124 */
    TagPocket mTag;                  /* 0x174 */
} TagHolder;
CHECK_SIZEOF(TagHolder, 0x1A0);
CHECK_OFFSETOF(TagHolder, mWalls, 0xD4);
CHECK_OFFSETOF(TagHolder, mTag, 0x174);

enum { kHolderWall = 0x1900 };      /* the walls' flags */

/* Four walls around the rectangle between two corners */
static void TagHolderMakeWalls(s32 map, void** walls, s32* low, s32* high) {
    s32 from[4];
    s32 to[4];

    from[0] = low[0];
    from[1] = low[1];
    from[2] = low[2];
    from[3] = high[1] - low[1];
    to[0] = low[0];
    to[1] = low[1];
    to[2] = high[2];
    to[3] = high[1] - low[1];
    walls[0] = fn_7F10C1C8(map, from, to, kHolderWall);
    from[0] = high[0];
    from[2] = high[2];
    walls[1] = fn_7F10C1C8(map, from, to, kHolderWall);
    to[0] = high[0];
    to[2] = low[2];
    walls[2] = fn_7F10C1C8(map, from, to, kHolderWall);
    from[0] = low[0];
    from[2] = low[2];
    walls[3] = fn_7F10C1C8(map, from, to, kHolderWall);
}

/* The sides of a box but its bottom, each as four walls between two corners. size: half of its edges */
static void TagHolderMakeBox(s32 map, void* (*walls)[4], Vec4* at, s32* size) {
    Ints4 a, b, c, d, e, f, g, h;

    a.x = at->x - size[0];
    a.y = at->y - size[1];
    a.z = at->z - size[2];
    a.w = 1;
    b.x = at->x - size[0];
    b.y = at->y - size[1];
    b.z = at->z + size[2];
    b.w = 1;
    c.x = at->x - size[0];
    c.y = at->y + size[1];
    c.z = at->z - size[2];
    c.w = 1;
    d.x = at->x - size[0];
    d.y = at->y + size[1];
    d.z = at->z + size[2];
    d.w = 1;
    e.x = at->x + size[0];
    e.y = at->y - size[1];
    e.z = at->z - size[2];
    e.w = 1;
    f.x = at->x + size[0];
    f.y = at->y - size[1];
    f.z = at->z + size[2];
    f.w = 1;
    g.x = at->x + size[0];
    g.y = at->y + size[1];
    g.z = at->z - size[2];
    g.w = 1;
    h.x = at->x + size[0];
    h.y = at->y + size[1];
    h.z = at->z + size[2];
    h.w = 1;
    TagHolderMakeWalls(map, walls[0], &a.x, &g.x);
    TagHolderMakeWalls(map, walls[1], &b.x, &h.x);
    TagHolderMakeWalls(map, walls[2], &a.x, &d.x);
    TagHolderMakeWalls(map, walls[3], &e.x, &h.x);
    TagHolderMakeWalls(map, walls[4], &c.x, &h.x);
}

static void TagHolderUpdate(TagHolder* self) {
    TransformMake(&self->mPlace, &self->mTurn);
    fn_7F0427FC(&self->mBody);
    TransformMake(&self->mPlace2, &self->mTurn2);
    fn_7F0427FC(&self->mBody2);
    if (self->mTag.mNumber >= 0 && !self->mTag.mPocket.mCount) {
        fn_7F14B02C(&self->mTag.mPocket, &self->mTagPlace, 0, self->mTag.mNumber, 1.0f);
        self->mTag.mIsShown = -1;
    }
}

static void TagHolderEnd(TagHolder* self) {
    s32 i;
    s32 k;

    for (i = 0; i <= 4; i++) {
        for (k = 0; k <= 3; k++) {
            fn_7F10C3F0(self->mWalls[i][k]);
            fn_7F10C3F0(self->mWalls2[i][k]);
        }
    }
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mBody2);
}

static s32 TagHolderInit(TagHolder* self, s32 maps) {
    s32 values[4];
    Vec4 at;
    s32 size[4];
    s32 map;
    s32 i;
    s32 level;

    self->mModel = 0x8438CD;
    fn_7F04272C(&self->mBody, self->mModel, 2);
    self->mModel2 = 0xB44798;
    fn_7F04272C(&self->mBody2, self->mModel2, 2);
    /* The tag, as in Game/JailGuard.c: one block of the option for each difficulty */
    if (ScriptFind('j') != NULL) {
        level = 0;
        switch (gState->mDifficulty) {
        case 10:
            break;
        case 20:
            level = 1;
            break;
        case 30:
            level = 2;
            break;
        case 40:
            level = 3;
            break;
        case 50:
            level = 4;
            break;
        }
        self->mTag.mIsShown = 0;
        self->mTag.mPocket.mScripts[0] = ScriptNextNumber();
        {
            char* block = ScriptNextBlock();

            for (i = 0; i < level; i++) {
                block = ScriptNextBlock();
            }
            ScriptGoOnAt(block);
        }
        self->mTag.mNumber = ScriptNextNumber();
        self->mTag.mPocket.mName = ScriptNextString();
        ScriptNextString();
        ScriptNextNumber();
        self->mTag.mPocket.mChances[0] = 100;
        self->mTag.mPocket.mMost = 1;
        self->mTag.mPocket.mCount = 0;
        if (fn_7F37CE50(self->mTag.mNumber)) {
            self->mTag.mPocket.mCount = 1;
        } else {
            ActorLink(self, fn_7F17D79C(&self->mBody, &self->mTag.mIsShown));
            ActorLink(self, fn_7F2136D0(&self->mBody, 0x938048, &lbl_7F493220, &self->mTag.mIsShown));
        }
    } else {
        self->mTag.mNumber = -1;
        self->mTag.mPocket.mMost = 0;
        self->mTag.mPocket.mCount = 0;
    }
    if (ScriptFind('a') != NULL) {
        ScriptInts(ScriptMore(), values);
        self->mPlace.x = values[0];
        self->mPlace.y = values[1];
        self->mPlace.z = values[2];
    } else {
        self->mPlace = lbl_7F493220;
    }
    if (ScriptFind('b') != NULL) {
        ScriptInts(ScriptMore(), values);
        self->mTurn.x = values[0];
        self->mTurn.y = values[1];
        self->mTurn.z = values[2];
    } else {
        self->mTurn = gNoAngles;
    }
    if (ScriptFind('c') != NULL) {
        ScriptInts(ScriptMore(), values);
        self->mPlace2.x = values[0];
        self->mPlace2.y = values[1];
        self->mPlace2.z = values[2];
    } else {
        self->mPlace2 = lbl_7F493220;
    }
    if (ScriptFind('d') != NULL) {
        ScriptInts(ScriptMore(), values);
        self->mTurn2.x = values[0];
        self->mTurn2.y = values[1];
        self->mTurn2.z = values[2];
    } else {
        self->mTurn2 = gNoAngles;
    }
    if (ScriptFind('e') != NULL) {
        ScriptInts(ScriptMore(), values);
        self->mTagPlace.x = values[0];
        self->mTagPlace.y = values[1];
        self->mTagPlace.z = values[2];
    } else {
        self->mTagPlace = lbl_7F493220;
    }
    map = MapBit(MapNumber(MapsGrounds(maps)));
    at = self->mPlace2;
    at.x += 200.0f;
    at.z += 500.0f;
    size[0] = 700;
    size[1] = 600;
    size[2] = 400;
    TagHolderMakeBox(map, self->mWalls2, &at, size);
    return 1;
}

void* NewTagHolder(s32 name, s32 maps) {
    TagHolder* self = ActorNew(6, 0x2000, sizeof(TagHolder), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TagHolderUpdate, (ActorFunc)TagHolderEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        if (TagHolderInit(self, maps) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
