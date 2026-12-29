#include "Engine/Actor.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Game/MenuFont.h"
#include "Game/SoundPlace.h"
#include "Runtime/String.h"

/* A text of the script's in the middle of the screen, and "Press A" blinking below it until the player does. */

typedef struct PressButton {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    char mText[0x200];              /* 0x020 */
    s32 mScript, mNextScript;       /* 0x220  called when the button is let go, or 0 */
    char mButton[0x200];            /* 0x228  its name */
} PressButton;
CHECK_SIZEOF(PressButton, 0x428);

static void PressButtonUpdate(PressButton* self) {
    char line[0x200];

    MenuTextColorCommon(0, 200, 200, 200, 0);
    fn_7F0B9990(0, 256, 120, 2);
    MenuTextPrint(self->mText);
    strcpy(line, "Press ");
    strcat(line, self->mButton);
    if (gFrames % 90 < 50) {
        MenuTextGrayCommon(0);
        fn_7F0B9990(0, 256, 224, 2);
        MenuTextPrint(line);
    }
    if (GvPads[0].mReleased & kPadSquare) {
        SoundPlay(20, 63, 11);
        if (self->mScript != 0) {
            ScriptCall(self->mScript, NULL);
        }
        if (self->mNextScript != 0) {
            ScriptCall(self->mNextScript, NULL);
        }
        ActorEnd(self);
    }
}

static s32 PressButtonInit(PressButton* self) {
    self->mScript = 0;
    if (ScriptFind('s') == NULL) {
        return -1;
    }
    strcpy(self->mText, ScriptNextString());
    if (ScriptFind('p') != NULL) {
        self->mScript = ScriptNextNumber();
    }
    if (ScriptFind('q') != NULL) {
        self->mNextScript = ScriptNextNumber();
    }
    if (ScriptFind('b') == NULL) {
        strcpy(self->mButton, "A");
    } else {
        strcpy(self->mButton, "B");
    }
    return 0;
}

/* Made by the scripts (the table at 7F46EDBC). */
void* NewPressButton(void) {
    PressButton* self = ActorNew(3, 0x2000, sizeof(PressButton), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PressButtonUpdate, NULL);
        if (PressButtonInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
