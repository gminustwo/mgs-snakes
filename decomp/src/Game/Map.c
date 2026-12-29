#include "Engine/Channel.h"
#include "Engine/Light.h"
#include "Engine/ModelLoad.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Shadow.h"
#include "Engine/ViewClear.h"
#include "Game/ChannelTextures.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/MapBoxes.h"
#include "Game/MapDoor.h"
#include "Game/ScriptEvents.h"
#include "Game/Situation.h"
#include "Game/Walls.h"

/* The list of the stage's maps, made by the script; their models; which of them each channel shows; and the passages between them. */

/* Where the ground's file has a box with this name, what comes through goes from one map to another. */
typedef struct Passage {
    s32 mName;                      /* 0x0 */
    s32 mFrom;                      /* 0x4  maps' bits */
    s32 mTo;                        /* 0x8 */
    s32 mWho;                       /* 0xC  only the control with this name, -1: all */
} Passage;
CHECK_SIZEOF(Passage, 0x10);

/* A control whose owner keeps the boxes it is in behind it. */
typedef struct BoxedControl {
    Control mControl;               /* 0x00 */
    BoxWatch mBoxes;                /* 0xE0 */
} BoxedControl;
CHECK_OFFSETOF(BoxedControl, mBoxes, 0xE0);

enum { kPassages = 8 };

extern Object* gMapObjects[];       /* 80556914 */
extern s32 gMapObjectCount;         /* 805569D4 */
extern Passage gPassages[kPassages];        /* 80556860 */
extern s32 gPassageCount;           /* 805568E0 */
extern s32 gShownMaps[kDrawnChannels];      /* 805568F4  what each channel shows */
extern s32 gAllMaps;                /* 8055690C */
extern s32 gMapCommandDepth;        /* 80556910 */

enum { kActorOnShownMaps = 0x20000 };       /* it waits until other maps are shown */


static void GroundsSetShown(s32 grounds);
static void SortCorners(Vec4* min, Vec4* max, const Vec4* a, const Vec4* b);

static Object* MapObject(s32 number) {
    return gMapObjects[number];
}

void MapObjectsHide(void) {
    s32 i;
    Object* object;

    for (i = 0; i < kMaps; i++) {
        object = MapObject(i);
        if (object != NULL) {
            object->mFlags |= 0x2000;
        }
    }
}

void MapObjectsShow(void) {
    s32 i;
    Object* object;

    for (i = 0; i < kMaps; i++) {
        object = MapObject(i);
        if (object != NULL) {
            object->mFlags &= ~0x2000;
        }
    }
}

u32 MapBitAgain(s32 number) {
    return MapBit(number);
}

s32 MapNumberAgain(s32 bit) {
    return MapNumber(bit);
}

static void MapsEnd(void* self) {
    s32 i;
    Object** at = gMapObjects;

    for (i = 0; i < gMapObjectCount; i++, at++) {
        ObjectHide(*at);
        ObjectFree(*at);
        *at = NULL;
    }
}

static s32 MapIndex(u32 name) {
    s32 i;

    for (i = 0; i < kMaps; i++) {
        if (name == gMapList[i].mName) {
            return i;
        }
    }
    return -1;
}

s32 GroundsMaps(s32 grounds) {
    s32 maps = 0;
    s32 i;

    for (i = 0; i < gMapCount; i++) {
        if (grounds & gMapList[i].mGround) {
            maps |= gMapList[i].mBit;
        }
    }
    return maps;
}

s32 ChannelMaps(s32 channel) {
    s32 groups = gChannels[channel].mGroups;
    s32 maps = 0;
    s32 i;

    for (i = 0; i < gMapCount; i++) {
        Map* map = &gMapList[i];

        if (groups & map->mGroups) {
            maps |= map->mBit;
        }
    }
    return maps;
}

s32 MapsGrounds(s32 maps) {
    s32 grounds = 0;

    while (maps != 0) {
        s32 number = MapNumber(maps);

        maps &= ~MapBit(number);
        grounds |= gMapList[number].mGround;
    }
    return grounds;
}

void* CurrentTexture(s32 maps) {
    s32 groups = 0;

    while (maps != 0) {
        s32 number = MapNumber(maps);

        maps &= ~MapBit(number);
        groups |= gMapList[number].mGroups;
    }
    return (void*)groups;
}

static void MapSetGround(Map* map, s32 name, s32 number) {
    map->mGround = MapBit(number);
    gAllGrounds |= MapBit(number);
}

static void MapSetLights(Map* map, s32 name) {
    map->mLights = ResourceGet(ResourceId(name, 'l'));
    LightFileAdd(map->mLights, map->mBit);
}

static void MapAddObject(Map* map, s32 name, s32* at) {
    Object* object = ObjectNew(ResourceGet(ResourceId(name, 'k')), 0x19, 0);

    object->mMatrix.mRow[3].x = at[0];
    object->mMatrix.mRow[3].y = at[1];
    object->mMatrix.mRow[3].z = at[2];
    ObjectSpreadPlace(object);
    object->mGroups = map->mGroups;
    ObjectShow(object);
    gShadowKind = 0;
    gMapObjects[gMapObjectCount] = object;
    gMapObjectCount++;
}



Map* MapDefine(s32 name) {
    Map* map;
    s32 index = MapIndex(name);
    char* at;
    s32 model;
    s8 letter;

    if (index == -1) {
        map = &gMapList[gMapCount];
        map->mBit = MapBitAgain(gMapCount);
        map->mName = name;
        map->mGroups = map->mBit;
        map->mGround = 0;
        map->mLights = NULL;
        gAllMaps |= map->mBit;
        gMapCount++;
    } else {
        map = &gMapList[index];
    }
    at = gScript.mAt;
    while ((letter = ScriptNextOption()) != 0) {
        if (letter == 'h') {
            s32 ground = ScriptNextNumber();

            MapSetGround(map, ground, ScriptMore() ? ScriptNextNumber() : 0);
        } else if (letter == 'l') {
            MapSetLights(map, ScriptNextNumber());
        }
    }
    ScriptGoOnAt(at);
    while ((letter = ScriptNextOption()) != 0) {
        if (letter == 'k') {
            Ints4 place;

            model = ScriptNextNumber();
            if (ScriptMore()) {
                ScriptNextVector((s32*)&place);
            } else {
                place = lbl_7F493210;
            }
            MapAddObject(map, model, (s32*)&place);
        }
    }
    if (ScriptFind('g')) {
        map->mGround = MapBit(ScriptNextNumber());
    }
    return map;
}

Actor* MapsInit(void) {
    Actor* self;
    s32 i;

    LightFilesForget();
    gMapCount = 0;
    gMapObjectCount = 0;
    gCurrentMap = 0x7FFFFFFF;
    gAllMaps = 0;
    gTextureSet = 0;
    gActorMap = 0x7FFFFFFF;
    gShownGroups = 0;
    gShowAllMaps = 0;
    for (i = 0; i < kMaps; i++) {
        gMapList[i].mName = 0;
        gMapList[i].mBit = 0;
        gMapList[i].mGroups = 0;
        gMapList[i].mGround = 0;
        gMapList[i].mLights = NULL;
    }
    gPassageCount = 0;
    self = ActorNew(6, 0x2000, 0x20, 0);
    if (self != NULL) {
        ActorSetFuncs(self, NULL, MapsEnd);
    }
    for (i = 0; i < kDrawnChannels; i++) {
        gShownMaps[i] = 0;
        gChannelMaps[i] = 0;
    }
    return self;
}

Map* MapOfBits(s32 maps) {
    s32 i;

    for (i = 0; i < kMaps; i++) {
        if (maps & gMapList[i].mBit) {
            return &gMapList[i];
        }
    }
    return NULL;
}

Map* MapFind(u32 name) {
    s32 i;

    for (i = 0; i < kMaps; i++) {
        if (name == gMapList[i].mName) {
            return &gMapList[i];
        }
    }
    return NULL;
}

s32 MapBitOfName(u32 name) {
    s32 i;

    for (i = 0; i < kMaps; i++) {
        if (name == gMapList[i].mName) {
            return gMapList[i].mBit;
        }
    }
    return 0;
}

s32 MapNameOfBits(s32 maps) {
    s32 i;

    for (i = 0; i < gMapCount; i++) {
        if (maps & gMapList[i].mBit) {
            return gMapList[i].mName;
        }
    }
    return 0;
}

/* Runs the block "s" with new actors and drawings in these maps. */
s32 MapsDoCommand(void) {
    s32 kind;
    s32 value;
    char* code;
    s32 before;
    char* start;
    char* at;
    Map* map;

    start = at = ScriptMore();
    gMapCommandDepth++;
    ScriptFind('s');
    ScriptRead(ScriptMore(), &kind, &code);
    ScriptGoOnAt(start);
    before = gCurrentMap;
    gActorMap = 0;
    for (;;) {
        at = ScriptRead(at, &kind, &value);
        if (!(kind & 6) && !(kind & 9)) {
            break;
        }
        map = MapFind(value);
        if (map != NULL) {
            gActorMap |= map->mBit;
        }
    }
    gCurrentMap = gActorMap;
    ScriptRun(code, NULL);
    if (--gMapCommandDepth == 0) {
        gActorMap = 0x7FFFFFFF;
    }
    gCurrentMap = before;
    return 1;
}

static void ActorMapsChanged(void* actor) {
    if (((Actor*)actor)->mFlags & kActorOnShownMaps) {
        ActorClearFlags(actor, kActorOnShownMaps);
    }
}

/* "a", "s": shows maps, "d": hides them */
s32 MapsShowCommand(void) {
    s32 maps = gTextureSet;
    s32 letter;

    while ((letter = (s8)ScriptNextOption()) != 0) {
        if (letter == 'a' || letter == 's' || letter == 'd') {
            while (ScriptMore()) {
                s32 bit = MapBitOfName(ScriptNextNumber());

                if (letter == 'd') {
                    maps &= ~bit;
                } else {
                    maps |= bit;
                }
            }
        }
    }
    ChannelSetMaps(0, maps);
    MapsShow();
    return 1;
}

void ControlSetGround(Control* control, u32 ground) {
    s32 i;

    for (i = 0; i < gMapCount; i++) {
        if (ground == gMapList[i].mGround) {
            control->mMap = ground;
            control->mMapBit = gMapList[i].mBit;
            control->mGroups = gMapList[i].mGroups;
            return;
        }
    }
}

void ControlSetMaps(Control* control, s32 maps) {
    s32 grounds = 0;
    s32 groups = 0;

    control->mMapBit = maps;
    while (maps != 0) {
        s32 number = MapNumber(maps);

        maps &= ~MapBit(number);
        grounds |= gMapList[number].mGround;
        groups |= gMapList[number].mGroups;
    }
    control->mMap = grounds;
    control->mGroups = groups;
}

s32 MapsAt(s32 maps, const Vec4* at) {
    s32 zone;

    if (maps == 0) {
        maps = gAllMaps;
    }
    if (MapIsNormal(maps)) {
        return maps;
    }
    return GroundsMaps(fn_7F103E28(MapsGrounds(maps), at, &zone, 1));
}

static void ActorsMapsChanged(void);

void MapsShow(void) {
    s32 all = 0;
    s32 before = gShownMaps[0];
    s32 i;

    for (i = 0; i < kDrawnChannels; i++) {
        if (gChannels[i].mFlags != 0) {
            s32 maps = MapDoorsJoinAgain(gChannelMaps[i]);

            if (maps != 0) {
                gShownMaps[i] = maps;
                gChannels[i].mGroups = (s32)CurrentTexture(maps);
                all |= maps;
            }
        } else {
            gShownMaps[i] = 0;
        }
    }
    if (all != 0) {
        GroundsSetShown(MapsGrounds(all));
        gTextureSet = all;
        if (before != gShownMaps[0]) {
            ScriptArgs args;
            s32 value;

            args.mCount = 2;
            args.mValues = &value;
            value = gShownMaps[0];
            ScriptEventCallWith(8, &args);
            ActorsMapsChanged();
        }
    }
}

static void ActorsMapsChanged(void) {
    ActorsForEach(ActorMapsChanged);
}

void ChannelSetOn(s32 channel, s32 flags) {
    gChannels[channel].mFlags = flags;
    if (channel < kDrawnChannels) {
        MapsShow();
    }
}

s32 ControlPass(Control* control, const Vec4* before) {
    GroundCell* cell;
    s32 count = gPassageCount;
    s32 hasWay;
    s32 left;
    s32 isIn;
    NamedBox* box;
    Passage* passage;

    if (count == 0) {
        return 0;
    }
    hasWay = 0;
    for (passage = gPassages; count > 0; count--, passage++) {
        Vec4 min;
        Vec4 max;
        s32 i;

        if (control->mMapBit != passage->mFrom || control->mMapBit == passage->mTo) {
            continue;
        }
        if (passage->mWho != -1 && passage->mWho != control->mName) {
            continue;
        }
        if (!(control->mFlags & 0x10)) {
            for (i = 0; i < ((BoxedControl*)control)->mBoxes.mCount; i++) {
                if (((BoxedControl*)control)->mBoxes.mNames[i] == passage->mName) {
                    goto pass;
                }
            }
        } else {
            isIn = 0;
            cell = fn_7F107124(control->mMap, &control->mPosition);
            if (cell == NULL) {
                continue;
            }
            left = cell->mBoxCount;
            for (box = cell->mBoxes; --left >= 0; box++) {
                if (passage->mName == box->mName) {
                    f32 x0 = cell->mX + box->mMinX;
                    f32 y0 = cell->mY + box->mMinY;
                    f32 z0 = cell->mZ + box->mMinZ;
                    f32 x1 = cell->mX + box->mMaxX;
                    f32 y1 = cell->mY + box->mMaxY;
                    f32 z1 = cell->mZ + box->mMaxZ;

                    if (!hasWay) {
                        SortCorners(&min, &max, before, &control->mPosition);
                        hasWay = 1;
                    }
                    if (!(min.x > x1) && !(max.x < x0) && !(min.y > y1) && !(max.y < y0) && !(min.z > z1) && !(max.z < z0)) {
                        isIn = 1;
                        break;
                    }
                }
            }
            if (isIn) {
pass:
                ControlSetMaps(control, passage->mTo);
                control->mPlace = fn_7F1025F8(control->mMap, &control->mPosition, -1);
                return 1;
            }
        }
    }
    return 0;
}

static void SortCorners(Vec4* min, Vec4* max, const Vec4* a, const Vec4* b) {
    if (a->x < b->x) {
        min->x = a->x;
        max->x = b->x;
    } else {
        max->x = a->x;
        min->x = b->x;
    }
    if (a->y < b->y) {
        min->y = a->y;
        max->y = b->y;
    } else {
        max->y = a->y;
        min->y = b->y;
    }
    if (a->z < b->z) {
        min->z = a->z;
        max->z = b->z;
    } else {
        max->z = a->z;
        min->z = b->z;
    }
}

s32 MapBit(s32 number) {
    return 0x40000000 >> number;
}

static void GroundsSetShown(s32 grounds) {
    gShownGrounds = grounds;
}
