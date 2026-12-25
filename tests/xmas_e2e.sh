#!/usr/bin/env bash
# Christmas mode, end to end: with SH3_XMAS=1 the launcher log says so, the menu has the MERRY CHRISTMAS greeting
# (green MERRY, red CHRISTMAS, a gold star either side, centred over the logo) and snow on the screen; with
# SH3_XMAS=0 the same run has no Christmas line, no greeting and no snow. SH3_XMAS also takes on/yes/true and
# off/no/false. On December 24 and 25 the mode is on without SH3_XMAS, and SH3_XMAS=0 turns it off on those days.
#
#   bash tests/xmas_e2e.sh    (bash tests/run.sh does this after building the launcher)
#
# A scripted Return at 6 s passes the warning screen (port-credits is there, so no credits roll), SH3_SHOT keeps
# the latest menu frame in frames/menu.ppm, and timeout -s KILL ends each run on the menu, which has no Exit row.
set -u
cd "$(dirname "$0")/.." || exit 1
OUT=build/tests/xmas
fail=0
bad() { echo "FAILED: $1"; fail=1; }
py=python
command -v python >/dev/null 2>&1 || py=python3

[ -f build/wcheck/sh3.exe ] || { echo "build/wcheck/sh3.exe is missing: run bash build/wcheck.sh first"; exit 1; }
[ -f dist/SDL2.dll ] || { echo "dist/SDL2.dll is missing: the launcher opens its window with it"; exit 1; }

rm -rf "$OUT"
for variant in on off; do
    mkdir -p "$OUT/$variant/frames"
    cp build/wcheck/sh3.exe "$OUT/$variant/sh3-pc-launcher.exe" || exit 1
    cp dist/SDL2.dll "$OUT/$variant/" || exit 1
    printf 'resolution=1280x720\nfullscreen=0\nmute=1\nautoupdate=0\n' > "$OUT/$variant/sh3.ini"
    touch "$OUT/$variant/port-credits"
done
( cd "$OUT/on" && SH3_XMAS=1 SH3_LAUNCHER=1 SH3_KEYS="6:Return" SH3_SHOT=frames \
    timeout -s KILL 10 ./sh3-pc-launcher.exe > run.log 2>&1 )
( cd "$OUT/off" && SH3_XMAS=0 SH3_LAUNCHER=1 SH3_KEYS="6:Return" SH3_SHOT=frames \
    timeout -s KILL 10 ./sh3-pc-launcher.exe > run.log 2>&1 )

grep -q "launcher: Christmas mode:" "$OUT/on/run.log" || bad "SH3_XMAS=1 did not put the launcher in Christmas mode"
grep -q "launcher: Christmas mode:" "$OUT/off/run.log" && bad "SH3_XMAS=0 still logged Christmas mode"
# The other spellings, in the log only: the launcher says which mode it is in as soon as it starts.
for value in on false; do
    mkdir -p "$OUT/v_$value"
    cp build/wcheck/sh3.exe "$OUT/v_$value/sh3-pc-launcher.exe" || exit 1
    cp dist/SDL2.dll "$OUT/v_$value/" || exit 1
    printf 'resolution=1280x720\nfullscreen=0\nmute=1\nautoupdate=0\n' > "$OUT/v_$value/sh3.ini"
    touch "$OUT/v_$value/port-credits"
    ( cd "$OUT/v_$value" && SH3_XMAS=$value SH3_LAUNCHER=1 SH3_KEYS="20:Return" \
        timeout -s KILL 2 ./sh3-pc-launcher.exe > run.log 2>&1 )
done
grep -q "launcher: Christmas mode:" "$OUT/v_on/run.log" || bad "SH3_XMAS=on did not put the launcher in Christmas mode"
grep -q "launcher: Christmas mode:" "$OUT/v_false/run.log" && bad "SH3_XMAS=false still logged Christmas mode"
grep -q "launcher: scripted key .* at 6.0s" "$OUT/on/run.log" || bad "the scripted Return did not pass the warning screen"
grep -q "launcher: scripted key .* at 6.0s" "$OUT/off/run.log" || bad "the scripted Return did not pass the warning screen (off)"

"$py" - "$OUT/on/frames/menu.ppm" "$OUT/off/frames/menu.ppm" <<'PY'
import sys

def read_ppm(path):
    try:
        with open(path, "rb") as f:
            data = f.read()
    except OSError:
        sys.exit("FAILED: no menu frame in %s" % path)
    parts = data.split(b"\n", 3)
    if len(parts) != 4 or parts[0] != b"P6":
        sys.exit("FAILED: %s is not a PPM frame" % path)
    w, h = map(int, parts[1].split())
    if len(parts[3]) != w * h * 3 or (w, h) != (1280, 720):
        sys.exit("FAILED: %s is not a whole 1280x720 frame" % path)
    return parts[3]

on, off = read_ppm(sys.argv[1]), read_ppm(sys.argv[2])
W, H = 1280, 720

def classes(px, x0, y0, x1, y1):
    c = {"gold": 0, "green": 0, "red": 0, "bright": 0, "xs": []}
    for y in range(y0, y1):
        for x in range(x0, x1):
            i = (y * W + x) * 3
            r, g, b = px[i], px[i + 1], px[i + 2]
            hit = False
            if r > 200 and g > 150 and b < 160 and r - b > 60:
                c["gold"] += 1
                hit = True
            if g > 120 and g - r > 50 and g - b > 40:
                c["green"] += 1
                hit = True
            if r > 150 and r - g > 80 and r - b > 80:
                c["red"] += 1
                hit = True
            if hit:
                c["xs"].append(x)
            if r > 30 or g > 30 or b > 30:
                c["bright"] += 1
    return c

# The greeting sits in the top band, over the logo: green MERRY, red CHRISTMAS, gold stars, centred.
top_on = classes(on, 0, 60, W, 160)
top_off = classes(off, 0, 60, W, 160)
if not (top_on["green"] >= 100 and top_on["red"] >= 100 and top_on["gold"] >= 10):
    sys.exit("FAILED: the Christmas menu has no green/red/gold greeting over the logo (green %d, red %d, gold %d)"
             % (top_on["green"], top_on["red"], top_on["gold"]))
if top_off["green"] or top_off["red"] or top_off["gold"] or top_off["bright"]:
    sys.exit("FAILED: SH3_XMAS=0 drew something in the greeting band over the logo")
if top_on["xs"]:
    centre = (min(top_on["xs"]) + max(top_on["xs"])) / 2
    if abs(centre - W / 2) > 30:
        sys.exit("FAILED: the greeting is not centred over the logo (centre at x=%d)" % centre)

# The left margin beside the logo is empty on the menu: only snow can be there in Christmas mode.
side_on = classes(on, 0, 170, 230, H)
side_off = classes(off, 0, 170, 230, H)
if side_on["bright"] < 20:
    sys.exit("FAILED: no snow in the left margin with SH3_XMAS=1 (%d lit pixels)" % side_on["bright"])
if side_off["bright"]:
    sys.exit("FAILED: SH3_XMAS=0 drew %d lit pixels in the empty left margin (snow is on without SH3_XMAS)"
             % side_off["bright"])

diff = sum(1 for i in range(0, W * H * 3, 3) if on[i:i + 3] != off[i:i + 3])
if diff < 200:
    sys.exit("FAILED: the Christmas menu differs from the plain menu in only %d pixels" % diff)
print("xmas: greeting green %d red %d gold %d, snow %d px in the left margin, %d pixels differ from SH3_XMAS=0"
      % (top_on["green"], top_on["red"], top_on["gold"], side_on["bright"], diff))
PY
[ "$?" = 0 ] || fail=1

if [ "$fail" = 0 ]; then echo "xmas: SH3_XMAS=1 gives the greeting and the snow, SH3_XMAS=0 gives neither"; fi
exit "$fail"
