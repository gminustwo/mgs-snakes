#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/Scene.h"

/* What a cutscene's cameras see, and the models that are to come in place of the recorded ones. */

s32 gSceneNameCount;
s32 gSceneThingCount;
s32 gSceneThingsTo[kSceneNames];
s32 gSceneThingsFrom[kSceneNames];
s32 gSceneNamesTo[kSceneNames];
s32 gSceneNamesFrom[kSceneNames];

void SceneReadView(Scene* scene, SceneBlock* block) {
    SceneViewEntry* entry = &scene->mViews[scene->mViewCount++];

    entry->mName = block->mName;
    entry->mNumber = block->mNumbers[0];
    entry->x8_ = block->mNumbers[3];
    entry->mBlock = block;
}

SceneBlock* fn_7F198680(s32 number) {
    Scene* scene = fn_7F197F08();
    SceneViewEntry* entry;
    s32 i;

    if (scene == NULL) {
        return NULL;
    }
    entry = scene->mViews;
    for (i = scene->mViewCount; i > 0; i--, entry++) {
        if (entry->mNumber == number) {
            return entry->mBlock;
        }
    }
    return NULL;
}

void SceneNamesClear(void) {
    s32 i;

    gSceneThingCount = 0;
    gSceneNameCount = 0;
    i = kSceneNames;
    while (--i >= 0) {
        gSceneNamesFrom[i] = 0;
        gSceneNamesTo[i] = 0;
        gSceneThingsFrom[i] = 0;
        gSceneThingsTo[i] = 0;
    }
}

void SceneNamesRead(s32 letter) {
    s32 kind = (letter - 'a') << 24;

    while (gSceneNameCount < kSceneNames) {
        gSceneNamesFrom[gSceneNameCount] = kind | ScriptNextNumber();
        if (ResourceGet(gSceneNamesTo[gSceneNameCount] = kind | ScriptNextNumber()) != NULL) {
            gSceneNameCount++;
        }
        if (ScriptMore() == NULL) {
            break;
        }
    }
}
