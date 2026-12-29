#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Game/Camera.h"
#include "Runtime/String.h"
#include "Sound/Playing.h"

/* Tells the sound streaming each frame where the first view's camera is and looks to, so that streams are heard from there (a guess).
 * There is only one of it. */

typedef struct SoundListener {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    s32 x20_[2];
} SoundListener;
CHECK_SIZEOF(SoundListener, 0x28);

extern s32 sListenerCount;          /* 80572EE0 */
extern SoundListener sListener;     /* 80572EE4 */

static void SoundListenerUpdate(SoundListener* self) {
    Mtx view;
    Camera* camera = ViewGet(0);

    if (camera != NULL) {
        MatrixToMtx(&gChannels[0].mView, view);
        fn_7F3972D4(view, camera);
    } else {
        fn_7F3972D4(NULL, NULL);
    }
}

/* Script command (table 7F46F04C). */
void* fn_7F17345C(void) {
    SoundListener* self = NULL;

    if (sListenerCount == 0) {
        self = &sListener;
        memset(&sListener, 0, sizeof(SoundListener));
        ActorAdd(11, &sListener, NULL);
        ActorSetGroups(&sListener, 1);
        ActorSetFlags(&sListener, 0x8000);
        ActorSetFuncs(&sListener, (ActorFunc)SoundListenerUpdate, NULL);
        sListenerCount++;
    }
    return self;
}
