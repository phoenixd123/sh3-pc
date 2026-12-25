#!/usr/bin/env bash
# The Windows release zip: the launcher, SDL2.dll, the launcher's README.txt and recomplauncher.json, all at the top.
#
#   VERSION=1.20.0 bash tools/make-windows-zip.sh
#
# Needs dist/sh3-pc-launcher.exe (the built launcher) and dist/SDL2.dll in place; writes
# dist/sh3-pc-<version>-Windows-x64.zip.
set -eu
cd "$(dirname "$0")/.." || exit 1
VERSION=${VERSION:-1.20.0}
EXE=${EXE:-dist/sh3-pc-launcher.exe}
OUT=${OUT:-dist/sh3-pc-$VERSION-Windows-x64.zip}

for f in "$EXE" dist/SDL2.dll dist/README.txt recomplauncher.json; do
    if [ ! -f "$f" ]; then
        echo "$f is not there"
        exit 1
    fi
done

mkdir -p dist
python - "$EXE" "$OUT" <<'PY'
import sys, zipfile
exe, out = sys.argv[1:3]
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
    z.write(exe, "sh3-pc-launcher.exe")
    z.write("dist/SDL2.dll", "SDL2.dll")
    z.write("dist/README.txt", "README.txt")
    z.write("recomplauncher.json", "recomplauncher.json")
print("built", out)
PY
