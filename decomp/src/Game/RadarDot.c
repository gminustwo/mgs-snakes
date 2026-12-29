#include "Engine/Actor.h"
#include "Engine/Script.h"
#include "Game/Radar.h"

/* A place of the script's (option 'p') that the radar shows. */

typedef struct RadarDot {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    Vec4 mPosition;                 /* 0x34 */
    RadarMark mMark;                /* 0x44 */
} RadarDot;
CHECK_SIZEOF(RadarDot, 0x68);

static void RadarDotUpdate(RadarDot* self) {
}

static void RadarDotEnd(RadarDot* self) {
    RadarRemove(&self->mMark);
}

static void RadarDotInit(RadarDot* self, s32 map) {
    if (ScriptFind('p') != NULL) {
        self->mPosition.x = ScriptNextNumber();
        self->mPosition.y = ScriptNextNumber();
        self->mPosition.z = ScriptNextNumber();
    }
    RadarAdd(&self->mMark, &self->mPosition, 1, map);
    self->mMark.xa_ = 5;
}

void* NewRadarDot(s32 name, s32 map) {
    RadarDot* self = ActorNew(6, 0x2000, sizeof(RadarDot), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RadarDotUpdate, (ActorFunc)RadarDotEnd);
        self->mName = name;
        RadarDotInit(self, map);
    }
    return self;
}
