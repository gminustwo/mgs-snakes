#include "Runtime/Math.h"

/* math.h's powf, tanf and so on. Those names are the game module's copies here (Engine/Math.h). */

f32 PowFloat(f32 x, f32 y) { return (f32)pow(x, y); }

f32 TanFloat(f32 x) { return (f32)tan(x); }

f32 SinFloat(f32 x) { return (f32)sin(x); }

f32 CosFloat(f32 x) { return (f32)cos(x); }

f32 AtanFloat(f32 x) { return (f32)atan(x); }

s32 FloatKind(f32 x) {
    s32 bits = *(s32*)&x;
    switch (bits & 0x7F800000) {
    case 0x7F800000:
        if (bits & 0x7FFFFF) return kFloatNan;
        return kFloatInfinite;
    case 0:
        if (bits & 0x7FFFFF) return kFloatTiny;
        return kFloatZero;
    }
    return kFloatNormal;
}
