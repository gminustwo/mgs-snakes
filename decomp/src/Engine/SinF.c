#include "Engine/Math.h"

/* The library's sinf, on its own: the whole module calls this copy (187 places). */

f64 sin(f64 x);

f32 sinf(f32 x) {
    return (f32)sin(x);
}
