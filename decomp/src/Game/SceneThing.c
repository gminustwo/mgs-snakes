#include "Engine/ObjectDraw.h"
#include "Engine/System.h"
#include "Game/ActorTable.h"
#include "Game/Scene.h"

/* The things that a cutscene makes by name (gAllActors): some only run a function, others last a number of frames and can be told
   something in that time. */

typedef struct SceneThing {
    Actor mActor;                   /* 0x00 */
    s32 mLeft;                      /* 0x30  frames */
    s32 mName;                      /* 0x34 */
    s32 mWhat;                      /* 0x38 */
    s32 mIsNew;                     /* 0x3C */
    s32 mTicks;                     /* 0x40  gFrameTicks when it was made */
    void* mThing;                   /* 0x44  what was made */
} SceneThing;
CHECK_SIZEOF(SceneThing, 0x48);

enum { kThingOnce, kThingLasts, kThingTell };

typedef struct ThingBlock {
    s32 mKind, mSize;
    s32 mName;                      /* 0x08 */
    s32 mIsRead;
    s32 mWhat;                      /* 0x10 */
    s32 mHow;                       /* 0x14  one of the above */
    s32 x18_[2];
    union {
        SceneArgs mArgs;            /* 0x20  kThingOnce */
        struct {
            s32 mLeft;              /* 0x20  kThingLasts */
            s32 x24_[3];
            SceneArgs mArgs;        /* 0x30 */
        } mLasting;
        struct {
            s32 mMessage;           /* 0x20  kThingTell; kThingMoves: with its angles and place */
            s32 mValue;             /* 0x24 */
            Vec mTurn;              /* 0x28 */
            Vec mPlace;             /* 0x34 */
        } mTold;
    };
} ThingBlock;

enum { kThingMoves = 0x8000, kThingEnds = 0xFF01 };

static void SceneThingUpdate(SceneThing* self) {
    if (self->mIsNew) {
        self->mLeft -= gFrameTicks - self->mTicks + 1;
        self->mIsNew = 0;
    } else {
        self->mLeft -= gFrameTicks + 1;
    }
    if (self->mLeft < 0) {
        SceneEndEffect(self);
    }
}

void* SceneNewEffect(SceneBlock* source, void* owner) {
    ThingBlock* block;
    SceneThing* thing;
    SceneThing* self;
    s32 name;
    ActorNewFunc make;
    SceneEffectEntry* entry;
    void* made;

    block = (ThingBlock*)source;
    make = ActorTableFind(block->mWhat);
    if (make == NULL) {
        return NULL;
    }
    switch (block->mHow) {
    case kThingOnce:
        make(block->mName, (s32)&block->mArgs);
        break;
    case kThingLasts: {
        self = ActorNew(6, 0x2000, sizeof(SceneThing), 0);

        if (self != NULL) {
            ActorSetFuncs(self, (ActorFunc)SceneThingUpdate, NULL);
            self->mActor.mFlags |= 0x80;
            self->mActor.mSibling = NULL;
            self->mActor.mOwner = NULL;
            self->mActor.mChild = NULL;
            self->mActor.mMessage = ActorDefaultMessage;
            made = make(block->mName, (s32)&block->mLasting.mArgs);
            if (made == NULL) {
                ActorEnd(self);
                return NULL;
            }
            self->mLeft = block->mLasting.mLeft;
            self->mName = block->mName;
            self->mWhat = block->mWhat;
            self->mIsNew = 1;
            self->mTicks = gFrameTicks;
            self->mThing = made;
            ActorLink(owner, self);
            ActorLink(self, made);
        }
        return self;
    }
    case kThingTell: {
        Scene* scene;

        name = block->mName;
        scene = fn_7F197F08();

        if (scene != NULL) {
            s32 i;

            entry = scene->mEffects;
            for (i = scene->mEffectCount; i > 0; entry++, i--) {
                if (entry->mName == name) {
                    break;
                }
            }
            if (i != 0) {
                thing = entry->mActor;
                if (thing != NULL && thing->mThing != NULL) {
                    if (block->mTold.mMessage == kThingMoves) {
                        Matrix matrix;

                        MatrixTurnX(&kIdentity, &matrix, block->mTold.mTurn.x);
                        MatrixTurnY(&matrix, &matrix, block->mTold.mTurn.y);
                        MatrixTurnZ(&matrix, &matrix, block->mTold.mTurn.z);
                        matrix.mRow[3].x = block->mTold.mPlace.x;
                        matrix.mRow[3].y = block->mTold.mPlace.y;
                        matrix.mRow[3].z = block->mTold.mPlace.z;
                        ActorSend(thing->mThing, block->mTold.mMessage, (s32)&matrix);
                    } else {
                        ActorSend(thing->mThing, block->mTold.mMessage, (s32)&block->mTold.mValue);
                        if (block->mTold.mMessage == kThingEnds) {
                            thing->mThing = NULL;
                            entry->mActor = NULL;
                        }
                    }
                }
            }
        }
        break;
    }
    }
    return NULL;
}
