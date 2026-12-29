#include "Engine/Actor.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Game/CastShadows.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/Snake.h"
#include "Game/SnakeOrder.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* Where Snake's shadow falls on a wall: guards can see it there (Game/WatcherSenses.c looks at the four points). Only on maps that a script
 * has named, and on the walls of one map given for each (a guess: the map next door that the light falls into). */

enum { kShadowMaps = 31, kShadows = 4 };

extern Vec4 lbl_805809D4[kShadows];

static u32 sGrounds[kShadowMaps + 1] = {-1};    /* 7F4849C8  by map: the ground whose walls count, -1: none */
static s32 sIsReady;                /* 805806C8 */
static SnakeTrigger sTrigger;       /* 805806CC */

static s32 SnakeShadowAsk(SnakeActor* self) {
    s32 count = lbl_80580A1C;
    s32 i;
    u32 grounds;
    s32 shown;
    ShadowLight* light;
    Vec4 head, to, way;

    if (sIsReady == 0 || count == 0 || SnakeSharedHas(0x4000000000004000LL) || lbl_80580A14 == kShadows) {
        return 0;
    }
    grounds = sGrounds[MapNumber(self->mControl.mMap)];
    if (grounds == -1) {
        return 0;
    }
    shown = gShownGrounds;
    gShownGrounds = 0;
    if (self->mBody.mObject->mFlags & 0x1000) {
        head = self->mEyeCameras[0]->mEye;
    } else {
        SnakePartPlace(self, 12, &head);
    }
    light = lbl_80580A18;
    for (i = 0; i < count; light++, i++) {
        if (light->mKind == 1) {
            VecSetLength(&light->mDirection, &way, 0.0f, 10000.0f);
            PSVEC4Add(&head, &way, &to);
        } else {
            PSVEC4Subtract(&head, &light->mPosition, &way);
            VecSetLength(&way, &way, 0.0f, 2.0f * light->mRadius);
            PSVEC4Add(&light->mPosition, &way, &to);
        }
        if (fn_7F10B744(grounds, &head, &to, 0xF, 0x10, 0x10)) {
            fn_7F10B7C4(&lbl_805809D4[lbl_80580A14]);
            lbl_805809D4[lbl_80580A14].y += 1.0f;
            if (++lbl_80580A14 == kShadows) {
                break;
            }
        }
    }
    gShownGrounds = shown;
    return 0;
}

/* "n": the map's name, or the current one; "g": the number of the ground. */
s32 SnakeShadowCommand(void) {
    u32 grounds;
    s32 ground, map, i;

    if (sIsReady == 0) {
        for (i = 0; i < kShadowMaps; i++) {
            sGrounds[i] = -1;
        }
    }
    SnakeTriggerRemove(&sTrigger);
    SnakeTriggerAdd(&sTrigger, SnakeShadowAsk);
    if (ScriptFind('n')) {
        grounds = MapsGrounds(MapBitOfName(ScriptNextNumber()));
    } else {
        grounds = MapsGrounds(gCurrentMap);
    }
    ScriptFind('g');
    ground = MapBit(ScriptNextNumber());
    while (grounds != 0) {
        map = MapNumber(grounds);
        grounds &= ~MapBit(map);
        sGrounds[map] = ground;
    }
    sIsReady = 1;
    return 0;
}
