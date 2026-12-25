/* tests/pad_test.c: src/runtime/pad_math.h, the gamepad stick shaping the DirectInput bridge applies to SDL's
 * axes. No SDL and no pad: the checks call the pure helpers with values an SDL stick reports.
 *
 * What it has to get right: a stick that rests off-center (drift) reads as exactly 0; a small push does not jump
 * to a large value; the full travel still reaches the ends of DirectInput's range; the result is symmetric and
 * monotonic; and the dead zone is a circle, so a diagonal push is neither dead further out nor stronger than a
 * straight one. Every test: bash tests/run.sh.
 */
#include <stdio.h>
#include <stdlib.h>
#include "../src/runtime/pad_math.h"

static int fails;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); fails++; } } while (0)

#define DZ PAD_STICK_DEADZONE
#define MAXV PAD_AXIS_MAX

static int absi(int v) { return v < 0 ? -v : v; }

int main(void) {
    /* Single axis: dead inside, stretched past it, full at the ends. */
    CHECK(pad_axis_apply(0, DZ) == 0, "a resting axis is not zero");
    CHECK(pad_axis_apply(7999, DZ) == 0, "a value inside the dead zone is not zero");
    CHECK(pad_axis_apply(-7999, DZ) == 0, "a negative value inside the dead zone is not zero");
    CHECK(pad_axis_apply(8001, DZ) > 0 && pad_axis_apply(8001, DZ) < 100, "just past the dead zone jumps instead of easing out");
    CHECK(pad_axis_apply(MAXV, DZ) == MAXV, "full deflection does not reach the top of the range");
    CHECK(pad_axis_apply(-MAXV, DZ) == -MAXV, "full deflection does not reach the bottom of the range");
    CHECK(pad_axis_apply(32767, DZ) == -pad_axis_apply(-32767, DZ), "the shaped axis is not symmetric at full deflection");
    CHECK(pad_axis_apply(20000, DZ) > 0 && pad_axis_apply(20000, DZ) == -pad_axis_apply(-20000, DZ),
          "the shaped axis is not symmetric past the dead zone");
    CHECK(pad_axis_apply(-20000, DZ) < 0, "a negative push past the dead zone does not stay negative");
    CHECK(pad_axis_apply(30000, 0) == 30000, "dead zone 0 changes the value");
    CHECK(pad_axis_apply(-12345, 0) == -12345, "dead zone 0 does not leave negatives alone");
    int prev = 0, mono = 1;
    for (int v = 0; v <= MAXV; v += 37)
        if (pad_axis_apply(v, DZ) < prev) mono = 0;
        else prev = pad_axis_apply(v, DZ);
    CHECK(mono, "the shaped axis is not monotonic");
    CHECK(pad_axis_apply(MAXV, MAXV) == 0, "a dead zone of the full travel still lets a value through");

    /* Radial dead zone: x and y as one circle. */
    int x = 0, y = 0;
    pad_stick_apply(&x, &y, DZ);
    CHECK(x == 0 && y == 0, "a centered stick is not zero");

    x = 3000, y = -2000; /* normal drift around the center: length 3605 < 8000 */
    pad_stick_apply(&x, &y, DZ);
    CHECK(x == 0 && y == 0, "resting drift is not removed by the radial dead zone");

    x = 6000, y = 5000; /* length 7810 < 8000: dead even though both axes are large */
    pad_stick_apply(&x, &y, DZ);
    CHECK(x == 0 && y == 0, "a diagonal push inside the dead circle is not zero");

    x = 32767, y = 0;
    pad_stick_apply(&x, &y, DZ);
    CHECK(x == MAXV && y == 0, "full right is not full right");

    x = 0, y = -32767;
    pad_stick_apply(&x, &y, DZ);
    CHECK(x == 0 && y == -MAXV, "full up is not full up");

    /* Symmetry and direction: the sign of each axis survives the shaping. */
    x = -20000, y = 15000;
    pad_stick_apply(&x, &y, DZ);
    CHECK(x < 0 && y > 0, "the radial dead zone turned the stick around");
    CHECK(-x * 3 / 4 == y || absi(-x * 3 / 4 - y) <= 2, "the radial dead zone bent the stick's direction");
    CHECK(absi(x) <= MAXV && absi(y) <= MAXV, "the shaped stick leaves DirectInput's range");

    /* A square-range pad at the corner: each axis is reduced so the length is the full travel, not sqrt(2). */
    x = 32767, y = 32767;
    pad_stick_apply(&x, &y, DZ);
    int corner = x;
    CHECK(corner > 23150 && corner < 23200, "a diagonal full push is not scaled to the circle");
    int len = pad_isqrt((int64_t)x * x + (int64_t)y * y);
    CHECK(len <= MAXV && len >= MAXV - 16, "a diagonal full push is not the full travel long");

    /* Every direction at 30000 counts: the shaped length is the same (stretched from dz..max to 0..max), so the
     * dead zone is a circle and not a square. Expected ~ (30000 - 8000) / (32767 - 8000) * 32767 = 29106. */
    static const double c[17] = {1.0,        0.9659,   0.8660,   0.7071,   0.5,         0.2588, 0.0,
                                 -0.2588,    -0.5,     -0.7071,  -0.8660,  -0.9659,     -1.0,   -0.9659,
                                 -0.8660,    -0.7071,  -0.5};
    static const double s[17] = {0.0,        0.2588,   0.5,      0.7071,   0.8660,      0.9659, 1.0,
                                 0.9659,     0.8660,   0.7071,   0.5,      0.2588,      0.0,    -0.2588,
                                 -0.5,       -0.7071,  -0.8660};
    int circle_ok = 1;
    for (int i = 0; i < 17; i++) {
        x = (int)(30000 * c[i] + (c[i] < 0 ? -0.5 : 0.5));
        y = (int)(30000 * s[i] + (s[i] < 0 ? -0.5 : 0.5));
        pad_stick_apply(&x, &y, DZ);
        int l = pad_isqrt((int64_t)x * x + (int64_t)y * y);
        if (l < 29098 || l > 29114) circle_ok = 0;
    }
    CHECK(circle_ok, "the radial dead zone is not a circle: equal pushes in different directions give different lengths");

    /* Dead zone 0 leaves the stick alone; a huge dead zone makes it rest. */
    x = 12345, y = -23456;
    pad_stick_apply(&x, &y, 0);
    CHECK(x == 12345 && y == -23456, "dead zone 0 changed the stick");
    x = 32767, y = -32767;
    pad_stick_apply(&x, &y, MAXV);
    CHECK(x == 0 && y == 0, "a dead zone of the full travel still lets the stick through");

    /* pad_isqrt on its own. */
    CHECK(pad_isqrt(0) == 0 && pad_isqrt(1) == 1 && pad_isqrt(3) == 1 && pad_isqrt(4) == 2, "pad_isqrt is wrong on small values");
    CHECK(pad_isqrt((int64_t)32767 * 32767) == 32767, "pad_isqrt is wrong at 32767 squared");
    CHECK(pad_isqrt((int64_t)32767 * 32767 * 2) == 46339, "pad_isqrt is wrong at a full diagonal");
    CHECK(pad_isqrt(1000000007LL) == 31622, "pad_isqrt is wrong on a large value");

    printf(fails ? "%d check(s) failed\n" : "pad: all checks passed\n", fails);
    return fails != 0;
}
