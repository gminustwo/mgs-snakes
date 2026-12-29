#include "Game/Map.h"
#include "Game/Situation.h"
#include "Game/WaterEntry.h"
#include "Sdk/MTX.h"

/* Something small falls into water: a splash and a noise where it goes in. */

s32 WaterEntry(Vec4* from, Vec4* step, f32 radius, f32 height) {
    f32 water = fn_7F0224C0(from->x + step->x);

    if (lbl_80580974 != NULL && from->y > water && from->y + step->y <= water) {
        Vec4 at;
        Vec4 way;

        way = *step;
        at = *from;
        if (AbsF(at.y - water) > 1.0f && AbsF(way.y) > 0.1f) {
            PSVEC4Scale(&way, &way, AbsF((at.y - water) / way.y));
            PSVEC4Add(&at, &way, &at);
        } else {
            at.y = water;
        }
        NoiseMake(9, from, MapsAt(gAllMaps, from));
        lbl_80580974(&at, radius, 0.5f * height, 0);
        return 1;
    }
    return 0;
}
