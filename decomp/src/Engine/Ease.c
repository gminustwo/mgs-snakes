#include "Engine/Ease.h"

/* 4096 / the frames that are left */
const s16 kFrameParts[16] = {
    0, 2048, 1365, 1024, 819, 682, 585, 512, 455, 409, 372, 341, 315, 292, 273, 256
};

static inline s32 By2(s32 from, s32 to) {
    s32 way = to - from;

    if (way > -2 && way < 2) {
        return to;
    }
    return from + way / 2;
}

s32 EaseBy2(s32 from, s32 to) {
    return By2(from, to);
}

static inline s32 By4(s32 from, s32 to) {
    s32 way = to - from;

    if (way == 0) {
        return to;
    }
    if (way > -4 && way < 4) {
        way = way > 0 ? 4 : -4;
    }
    return from + way / 4;
}

s32 EaseBy4(s32 from, s32 to) {
    return By4(from, to);
}

static inline s32 By8(s32 from, s32 to) {
    s32 way = to - from;

    if (way == 0) {
        return to;
    }
    if (way > -8 && way < 8) {
        way = way > 0 ? 8 : -8;
    }
    return from + way / 8;
}

s32 EaseBy8(s32 from, s32 to) {
    return By8(from, to);
}

static inline s32 By16(s32 from, s32 to) {
    s32 way = to - from;

    if (way == 0) {
        return to;
    }
    if (way > -16 && way < 16) {
        way = way > 0 ? 16 : -16;
    }
    return from + way / 16;
}

s32 EaseBy16(s32 from, s32 to) {
    return By16(from, to);
}

static inline s32 By32(s32 from, s32 to) {
    s32 way = to - from;

    if (way == 0) {
        return to;
    }
    if (way > -32 && way < 32) {
        way = way > 0 ? 32 : -32;
    }
    return from + way / 32;
}

s32 EaseBy32(s32 from, s32 to) {
    return By32(from, to);
}

static inline s32 Near(s32 angle, s32 to) {
    s16 way = (angle - to) & 0xFFF;

    if (way > 0x800) {
        way -= 0x1000;
    }
    return to + way;
}

s32 AngleNear(s32 angle, s32 to) {
    return Near(angle, to);
}

static inline s32 Clamp(s32 value, s32 middle, s32 range) {
    if (value < middle - range) {
        return middle - range;
    }
    if (value > middle + range) {
        return middle + range;
    }
    return value;
}

s32 ClampAround(s32 value, s32 middle, s32 range) {
    return Clamp(value, middle, range);
}

s32 AngleClampAround(s32 angle, s32 middle, s32 range) {
    return Clamp(Near(angle, middle), middle, range);
}

static inline s32 Step(s32 from, s32 to, s32 step) {
    if (from < to) {
        from += step;
        if (from >= to) {
            from = to;
        }
    } else {
        from -= step;
        if (from <= to) {
            from = to;
        }
    }
    return from;
}

s32 EaseStep(s32 from, s32 to, s32 step) {
    return Step(from, to, step);
}

static inline s32 Part(s32 from, s32 to, s32 part) {
    if (part == 0) {
        return to;
    }
    return from + part * (to - from) / 4096;
}

s32 EaseIn(s32 from, s32 to, s32 frames) {
    if (frames > 15) {
        frames = 15;
    }
    return Part(from, to, kFrameParts[frames]);
}

static inline f32 FBy2(f32 from, f32 to) {
    return from + (to - from) / 2.0f;
}

f32 EaseFBy2(f32 from, f32 to) {
    return FBy2(from, to);
}

static inline f32 FBy4(f32 from, f32 to) {
    return from + (to - from) / 4.0f;
}

f32 EaseFBy4(f32 from, f32 to) {
    return FBy4(from, to);
}

static inline f32 FBy8(f32 from, f32 to) {
    return from + (to - from) / 8.0f;
}

f32 EaseFBy8(f32 from, f32 to) {
    return FBy8(from, to);
}

static inline f32 FBy16(f32 from, f32 to) {
    return from + (to - from) / 16.0f;
}

f32 EaseFBy16(f32 from, f32 to) {
    return FBy16(from, to);
}

static inline f32 FBy(f32 from, f32 to, f32 part) {
    return from + (to - from) / part;
}

f32 EaseFBy(f32 from, f32 to, f32 part) {
    return FBy(from, to, part);
}

static inline f32 ClampF(f32 value, f32 middle, f32 range) {
    if (value < middle - range) {
        return middle - range;
    }
    if (value > middle + range) {
        return middle + range;
    }
    return value;
}

f32 ClampFAround(f32 value, f32 middle, f32 range) {
    return ClampF(value, middle, range);
}

static inline f32 FStep(f32 from, f32 to, f32 step) {
    if (from < to) {
        from += step;
        if (from >= to) {
            from = to;
        }
    } else {
        from -= step;
        if (from <= to) {
            from = to;
        }
    }
    return from;
}

f32 EaseFStep(f32 from, f32 to, f32 step) {
    return FStep(from, to, step);
}

static inline f32 FIn(f32 from, f32 to, s32 frames) {
    if (frames == 0) {
        return to;
    }
    return from + (to - from) / frames;
}

f32 EaseFIn(f32 from, f32 to, s32 frames) {
    return FIn(from, to, frames);
}

static inline s32 AngleBy2(s32 from, s32 to) {
    return By2(Near(from, to), to);
}

s32 EaseAngleBy2(s32 from, s32 to) {
    return AngleBy2(from, to);
}

static inline s32 AngleBy4(s32 from, s32 to) {
    return By4(Near(from, to), to);
}

s32 EaseAngleBy4(s32 from, s32 to) {
    return AngleBy4(from, to);
}

static inline s32 AngleBy8(s32 from, s32 to) {
    return By8(Near(from, to), to);
}

s32 EaseAngleBy8(s32 from, s32 to) {
    return AngleBy8(from, to);
}

static inline s32 AngleBy16(s32 from, s32 to) {
    return By16(Near(from, to), to);
}

s32 EaseAngleBy16(s32 from, s32 to) {
    return AngleBy16(from, to);
}

static inline s32 AngleStep(s32 from, s32 to, s32 step) {
    return Step(Near(from, to), to, step);
}

s32 EaseAngleStep(s32 from, s32 to, s32 step) {
    return AngleStep(from, to, step);
}

s32 EaseAngleIn(s32 from, s32 to, s32 frames) {
    if (frames > 15) {
        frames = 15;
    }
    frames = kFrameParts[frames];
    return Part(Near(from, to), to, frames);
}

void EaseAllBy8(void* values, const void* to, s32 count) {
    s16* valueAt = values;
    const s16* endAt = to;

    while (--count >= 0) {
        *valueAt = By8(*valueAt, *endAt);
        valueAt++;
        endAt++;
    }
}

void EaseFAllBy2(void* values, const void* to, s32 count) {
    f32* valueAt = values;
    const f32* endAt = to;

    while (--count >= 0) {
        *valueAt = FBy2(*valueAt, *endAt);
        valueAt++;
        endAt++;
    }
}

void EaseFAllBy4(void* values, const void* to, s32 count) {
    f32* valueAt = values;
    const f32* endAt = to;

    while (--count >= 0) {
        *valueAt = FBy4(*valueAt, *endAt);
        valueAt++;
        endAt++;
    }
}

void EaseFAllBy8(void* values, const void* to, s32 count) {
    f32* valueAt = values;
    const f32* endAt = to;

    while (--count >= 0) {
        *valueAt = FBy8(*valueAt, *endAt);
        valueAt++;
        endAt++;
    }
}

void EaseFAllBy16(void* values, const void* to, s32 count) {
    f32* valueAt = values;
    const f32* endAt = to;

    while (--count >= 0) {
        *valueAt = FBy16(*valueAt, *endAt);
        valueAt++;
        endAt++;
    }
}

void EaseFAllBy(void* values, const void* to, s32 count, f32 part) {
    f32* valueAt = values;
    const f32* endAt = to;

    while (--count >= 0) {
        *valueAt = FBy(*valueAt, *endAt, part);
        valueAt++;
        endAt++;
    }
}

void ClampFAllAround(void* values, const void* middle, const void* range, s32 count) {
    f32* valueAt = values;
    const f32* centerAt = middle;
    const f32* widthAt = range;

    while (--count >= 0) {
        *valueAt = ClampF(*valueAt, *centerAt, *widthAt);
        valueAt++;
        centerAt++;
        widthAt++;
    }
}

void EaseFAllIn(void* values, const void* to, s32 frames, s32 count) {
    f32* valueAt = values;
    const f32* endAt = to;

    while (--count >= 0) {
        *valueAt = FIn(*valueAt, *endAt, frames);
        valueAt++;
        endAt++;
    }
}

void EaseAnglesBy2(void* angles, const void* to, s32 count) {
    s16* angleAt = angles;
    const s16* endAt = to;

    while (--count >= 0) {
        *angleAt = AngleBy2(*angleAt, *endAt);
        angleAt++;
        endAt++;
    }
}

void EaseAnglesBy4(void* angles, const void* to, s32 count) {
    s16* angleAt = angles;
    const s16* endAt = to;

    while (--count >= 0) {
        *angleAt = AngleBy4(*angleAt, *endAt);
        angleAt++;
        endAt++;
    }
}

void EaseAnglesBy8(void* angles, const void* to, s32 count) {
    s16* angleAt = angles;
    const s16* endAt = to;

    while (--count >= 0) {
        *angleAt = AngleBy8(*angleAt, *endAt);
        angleAt++;
        endAt++;
    }
}

void EaseAnglesBy16(void* angles, const void* to, s32 count) {
    s16* angleAt = angles;
    const s16* endAt = to;

    while (--count >= 0) {
        *angleAt = AngleBy16(*angleAt, *endAt);
        angleAt++;
        endAt++;
    }
}

static inline s32 AngleBy32(s32 from, s32 to) {
    return By32(Near(from, to), to);
}

void EaseAnglesBy32(void* angles, const void* to, s32 count) {
    s16* angleAt = angles;
    const s16* endAt = to;

    while (--count >= 0) {
        *angleAt = AngleBy32(*angleAt, *endAt);
        angleAt++;
        endAt++;
    }
}

void EaseAnglesStep(void* angles, const void* to, s32 count, s32 step) {
    s16* angleAt = angles;
    const s16* endAt = to;

    while (--count >= 0) {
        *angleAt = AngleStep(*angleAt, *endAt, step);
        angleAt++;
        endAt++;
    }
}

void EaseAnglesIn(void* angles, const void* to, s32 frames, s32 count) {
    s32 end;
    s16* angleAt;
    const s16* endAt;

    if (frames > 15) {
        frames = 15;
    }
    frames = kFrameParts[frames];
    angleAt = angles;
    endAt = to;
    while (--count >= 0) {
        end = *endAt;
        *angleAt = Part(Near(*angleAt, end), end, frames);
        angleAt++;
        endAt++;
    }
}

void EaseAnglesInExactly(void* angles, const void* to, s32 frames, s32 count) {
    s32 end;
    s16* angleAt = angles;
    const s16* endAt = to;

    while (--count >= 0) {
        end = *endAt;
        *angleAt = FIn(Near(*angleAt, end), end, frames);
        angleAt++;
        endAt++;
    }
}
