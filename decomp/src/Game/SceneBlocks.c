#include "Game/Scene.h"
#include "Game/SceneCamera.h"

/* The blocks of a cutscene that make effects and other things, and the commands to figures. */

enum { kTellFigure = 0, kEndFigure = 1, kNoCommand = 2, kMakeCamera = 3 };      /* mNumbers[0] */


void SceneReadCommand(Scene* scene, SceneBlock* block) {
    void* made;

    switch (block->mNumbers[0]) {
    case kTellFigure:
        SceneTellFigure(block->mNumbers[1], block->mNumbers[2]);
        break;
    case kEndFigure:
        SceneEndFigure(block->mNumbers[1]);
        break;
    case kNoCommand:
        break;
    case kMakeCamera:
        made = NewSceneCamera(block->mName, 0x727B73, block->mNumbers[2]);
        if (made != NULL) {
            ActorLink(scene->mActor, made);
        }
        break;
    }
}

/* With other models than recorded some effects would be at the wrong place (a guess): they are left out. */
void SceneReadEffect(Scene* scene, SceneBlock* block) {
    SceneEffectEntry* entry;

    if (scene->mIsChanged) {
        u32 what = block->mNumbers[0];

        if (what == 0x100A002 || what == 0x1001006 || what == 0x1001007 || what == 0x100100C || what == 0x1001014 || what == 0x1001015
            || what == 0x100101F || what == 0x1001020 || what == 0x1003000 || what == 0x1003010 || what == 0x1003011 || what == 0x1003012
            || what == 0x1003004 || what == 0x1003007 || what == 0x1003008 || what == 0x1003009 || what == 0x1004004 || what == 0x1006011
            || what == 0x1001016) {
            return;
        }
    }
    entry = &scene->mEffects[scene->mEffectCount];
    entry->mName = block->mName;
    entry->mActor = SceneNewEffect(block, scene->mActor);
    if (entry->mActor != NULL) {
        scene->mEffectCount++;
    }
}

/* The count stays as it is, though the ones behind it move up (the game's mistake). */
void SceneEndEffect(void* effect) {
    Scene* scene;
    SceneEffectEntry* entry;
    s32 i;

    if (effect != NULL) {
        scene = fn_7F197F08();
        if (scene != NULL) {
            entry = scene->mEffects;
            for (i = scene->mEffectCount; i > 0; entry++, i--) {
                if (entry->mActor == effect) {
                    break;
                }
            }
            if (i != 0) {
                ActorSend(entry->mActor, 0xFF01, 0);
                entry->mActor = NULL;
                for (; i > 0; i--, entry++) {
                    entry[0] = entry[1];
                }
            }
        }
    }
}
