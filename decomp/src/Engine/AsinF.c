#include "Engine/Math.h"

/* The library's asinf and powf, on their own as sinf is in SinF.c: the whole module calls these copies. */

f64 asin(f64 x);
f64 pow(f64 x, f64 y);

f32 asinf(f32 x) {
    return (f32)asin(x);
}

f32 powf(f32 x, f32 y) {
    return (f32)pow(x, y);
}
