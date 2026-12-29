#include "Engine/Script.h"
#include "Game/SceneTasks.h"

/* A cutscene may call functions of the stage's script: those that the scene's command names under "p". */

enum { kSceneScripts = 16 };        /* what fits before the next variable: a guess */

typedef struct SceneScript {
    s32 mName;                      /* 0x0 */
    s32 x4_;
} SceneScript;

static s32 sSceneScriptCount;                           /* 8057F880 */
static SceneScript sSceneScripts[kSceneScripts];        /* 8057F884 */

void SceneScriptsRead(void) {
    char* at;

    sSceneScriptCount = 0;
    if (ScriptFind('p') != NULL) {
        while ((at = ScriptMore()) != NULL) {
            sSceneScripts[sSceneScriptCount].mName = ScriptValue(at);
            sSceneScriptCount++;
        }
    }
}

static void SceneScriptsUpdate(Actor* self) {
}

static void SceneScriptsEnd(Actor* self) {
}

/* 0, and the function's name */
static s32 SceneScriptsMessage(Actor* self, s32 message, s32 value) {
    s32* words = (s32*)value;

    switch (message) {
    case 0: {
        s32 i;

        for (i = 0; i < sSceneScriptCount; i++) {
            if (words[1] == sSceneScripts[i].mName) {
                s32 values[16];
                ScriptArgs args;

                args.mCount = 0;
                args.mValues = values;
                ScriptCall(sSceneScripts[i].mName, &args);
                return 0;
            }
        }
        break;
    }
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneScripts(void) {
    Actor* self = ActorNew(8, 0x2000, sizeof(Actor), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneScriptsUpdate, (ActorFunc)SceneScriptsEnd);
        self->mFlags |= 0x80;
        self->mSibling = NULL;
        self->mOwner = NULL;
        self->mChild = NULL;
        self->mMessage = ActorDefaultMessage;
        ActorSetMessage(self, (ActorMessageFunc)SceneScriptsMessage);
    }
    return self;
}
