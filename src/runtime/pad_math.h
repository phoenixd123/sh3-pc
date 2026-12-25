/* Gamepad stick shaping for the DirectInput bridge (src/win32/dinput.c) and the launcher's menus: a radial dead zone
 * with the rest of the travel stretched back out to full deflection. Header-only and free of SDL, so the host
 * test (tests/pad_test.c) can check it without a pad and every platform can include it.
 *
 * Why it is here: SDL reports a stick axis as -32768..32767, and a real stick never rests at exactly 0 (drift of
 * a few hundred counts is normal), nor does it reach the edge of the range on most pads. Fed straight to the
 * game, a resting stick walks Heather on its own and a full push is weaker than the game expects. */
#pragma once
#include <stdint.h>

/* About a quarter of the travel, the usual console dead zone (Xbox XInput's own defaults are 7849 and 8689). */
#define PAD_STICK_DEADZONE 8000
#define PAD_AXIS_MAX 32767

/* Integer square root (floor) for n >= 0: sqrt without libm, so the host tests need no extra library. */
static int pad_isqrt(int64_t n) {
    if (n <= 0) return 0;
    int64_t r = 0, bit = (int64_t)1 << 46;
    while (bit > n) bit >>= 2;
    while (bit) {
        if (n >= r + bit) {
            n -= r + bit;
            r = (r >> 1) + bit;
        } else
            r >>= 1;
        bit >>= 2;
    }
    return (int)r;
}

/* One axis on its own: 0 inside dz, full scale at the ends, stretched in between so the first value past the
 * dead zone is not a jump of a quarter of the range. Monotonic and symmetric. The launcher's menus use this
 * (with dz = 16000, half the travel) for the left stick. */
static int pad_axis_apply(int v, int dz) {
    if (v > PAD_AXIS_MAX) v = PAD_AXIS_MAX;
    if (v < -PAD_AXIS_MAX) v = -PAD_AXIS_MAX;
    if (dz < 0) dz = 0;
    if (dz >= PAD_AXIS_MAX) return 0;
    if (v > dz) return (int)((int64_t)(v - dz) * PAD_AXIS_MAX / (PAD_AXIS_MAX - dz));
    if (v < -dz) return -(int)((int64_t)(-v - dz) * PAD_AXIS_MAX / (PAD_AXIS_MAX - dz));
    return 0;
}

/* Both axes of one stick as a circle: a push shorter than dz in any direction is 0, and a longer one keeps its
 * direction with its length stretched from dz..max to 0..max. Per-axis dead zones would leave a square hole
 * (the stick is dead on the diagonals further out than on the axes) and would let a diagonal push travel
 * sqrt(2) times as far as a straight one; this keeps the length the same in every direction. `x` and `y` are
 * SDL's -32768..32767 values and are replaced by the shaped ones in the same range. */
static void pad_stick_apply(int *x, int *y, int dz) {
    int vx = *x, vy = *y;
    if (vx > PAD_AXIS_MAX) vx = PAD_AXIS_MAX;
    else if (vx < -PAD_AXIS_MAX) vx = -PAD_AXIS_MAX;
    if (vy > PAD_AXIS_MAX) vy = PAD_AXIS_MAX;
    else if (vy < -PAD_AXIS_MAX) vy = -PAD_AXIS_MAX;
    if (dz < 0) dz = 0;
    if (dz >= PAD_AXIS_MAX) {
        *x = *y = 0;
        return;
    }
    int64_t m2 = (int64_t)vx * vx + (int64_t)vy * vy;
    if (m2 == 0) {
        *x = *y = 0;
        return;
    }
    int m = pad_isqrt(m2);
    if ((int64_t)m * m < m2) m++;  /* round the length up: a push just past dz is never read as zero */
    if (m <= dz) {
        *x = *y = 0;
        return;
    }
    int mm = m > PAD_AXIS_MAX ? PAD_AXIS_MAX : m;  /* a square-range pad's diagonal counts as full travel */
    int64_t num = (int64_t)(mm - dz) * PAD_AXIS_MAX;
    int64_t den = (int64_t)m * (PAD_AXIS_MAX - dz);
    *x = (int)((int64_t)vx * num / den);
    *y = (int)((int64_t)vy * num / den);
}
