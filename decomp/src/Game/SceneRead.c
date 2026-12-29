#include "Game/Scene.h"

/* A frame of a cutscene: its blocks go to the functions for their kinds. */

typedef void (*SceneReadFunc)(Scene* scene, SceneBlock* block);

static void ReadOver(Scene* scene, SceneBlock* block);
static void ReadFrameEnd(Scene* scene, SceneBlock* block);

static SceneReadFunc sReaders[kSceneBlocks] = {
    ReadOver, ReadFrameEnd, SceneReadCommand, SceneReadView, SceneReadFigure, SceneReadPose, SceneReadEffect, SceneReadPackedPoses
};

void SceneRead(Scene* scene, SceneBlock* at, s32 isShown) {
    SceneBlock* block;
    s32 kind;

    scene->mViewCount = 0;
    scene->mIsFrameDone = 0;
    while (!scene->mIsFrameDone) {
        block = at;
        at = (SceneBlock*)((u8*)at + at->mSize);
        if (isShown || block->mKind & kSceneAlways) {
            kind = block->mKind & ~kSceneAlways;
            if (kind < kSceneBlocks) {
                block->mIsRead = 1;
                sReaders[kind](scene, block);
            }
        }
    }
}

static void ReadOver(Scene* scene, SceneBlock* block) {
    scene->mIsOver = 1;
}

static void ReadFrameEnd(Scene* scene, SceneBlock* block) {
    scene->mIsFrameDone = 1;
}
