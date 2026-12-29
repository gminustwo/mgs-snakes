#include "Engine/GameState.h"
#include "Engine/NameHash.h"
#include "Engine/Resource.h"
#include "Game/Scene.h"

/* The figures of a cutscene, known by their numbers. */

typedef struct FigureBlock {
    s32 mKind, mSize;
    s32 mName;                      /* 0x08 */
    s32 mIsRead;
    s32 mModel;                     /* 0x10  after the block was read 0, or the one taken if there is no mBetter */
    s32 mFlags;                     /* 0x14 */
    s32 mControl;                   /* 0x18 */
    s32 mBetter;                    /* 0x1C  the model for the cutscenes, or 0 */
} FigureBlock;

/* 1: the block's model is there. Snake's usual one is not for cutscenes. */
#define SNAKE_MODEL(block)                                      \
    if (((block)->mBetter & 0xFFFFFF) == NameHash("sna_def")) { \
        (block)->mBetter = NameHash("sna_dmo");                 \
    }

void SceneReadFigure(Scene* scene, SceneBlock* source) {
    FigureBlock* block = (FigureBlock*)source;
    SceneFigureEntry* entry = &scene->mFigures[scene->mFigureCount];

    entry->mName = block->mName;
    entry->x8_ = 0;
    SNAKE_MODEL(block)
    if (gState->mFlags & 8 && (block->mBetter & 0xFFFFFF) == 0xF882E5) {
        block->mBetter = 0xF13C7F;
    }
    if (block->mBetter && ResourceGet(ResourceId(block->mBetter & 0xFFFFFF, 'k')) != NULL) {
        block->mModel = 0;
        entry->mActor = NewSceneActor(block->mName, block->mControl, block->mModel, block->mBetter, block->mFlags);
        if (entry->mActor == NULL) {
            return;
        }
        ActorLink(scene->mActor, entry->mActor);
    } else {
        block->mBetter = block->mModel;
        SNAKE_MODEL(block)
        if (block->mBetter && ResourceGet(ResourceId(block->mBetter & 0xFFFFFF, 'k')) != NULL) {
            block->mModel = 0;
            entry->mActor = NewSceneActor(block->mName, block->mControl, block->mModel, block->mBetter, block->mFlags);
            if (entry->mActor == NULL) {
                return;
            }
            ActorLink(scene->mActor, entry->mActor);
        }
    }
    scene->mFigureCount++;
}

/* The count stays as it is, as in SceneEndEffect. */
void SceneEndFigure(s32 name) {
    Scene* scene = fn_7F197F08();
    SceneFigureEntry* entry;
    s32 i;

    if (scene != NULL) {
        entry = scene->mFigures;
        for (i = scene->mFigureCount; i > 0; entry++, i--) {
            if (entry->mName == name) {
                break;
            }
        }
        if (i != 0) {
            ActorSend(entry->mActor, 0xFF01, 0);
            for (; i > 0; i--, entry++) {
                entry[0] = entry[1];
            }
        }
    }
}

void SceneTellFigure(s32 name, s32 value) {
    void* figure = fn_7F19943C(name);

    if (figure != NULL) {
        ActorSend(figure, kFigureHide, value);
    }
}

static void* FigureFind(s32 name) {
    Scene* scene = fn_7F197F08();
    SceneFigureEntry* entry;
    s32 i;

    if (scene == NULL) {
        return NULL;
    }
    entry = scene->mFigures;
    for (i = scene->mFigureCount; i > 0; i--, entry++) {
        if (entry->mName == name) {
            return entry->mActor;
        }
    }
    return NULL;
}

void* fn_7F19943C(s32 what) {
    return FigureFind(what);
}

struct Control* fn_7F19945C(void* figure) {
    if (figure == NULL) {
        return NULL;
    }
    return (struct Control*)ActorSend(figure, kFigureControl, 0);
}

struct Body* fn_7F199494(void* figure) {
    if (figure == NULL) {
        return NULL;
    }
    return (struct Body*)ActorSend(figure, kFigureBody, 0);
}

struct Object* fn_7F1994CC(void* figure) {
    if (figure == NULL) {
        return NULL;
    }
    return (struct Object*)ActorSend(figure, kFigureObject, 0);
}

Matrix* fn_7F199504(void* figure, s32 part) {
    if (figure == NULL) {
        return NULL;
    }
    return (Matrix*)ActorSend(figure, kFigureMatrix, part);
}
