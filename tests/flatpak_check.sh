#!/usr/bin/env bash
# The Flatpak files and the release scripts' version, checked without flatpak-builder (there is no Linux or
# flatpak here): the manifest is a well-formed YAML file naming the app, the runtime, SDL2 and the launcher
# module; the desktop entry and the AppStream metainfo parse and name the app id; the make script is valid shell;
# and every script that names the release version agrees with PORT_VERSION.
#
#   bash tests/flatpak_check.sh    (bash tests/run.sh does this)
set -u
cd "$(dirname "$0")/.." || exit 1
fail=0
bad() { echo "FAILED: $1"; fail=1; }

APP=org.phoenixd123.sh3pc
MAN=flatpak/$APP.yml
DESK=flatpak/$APP.desktop
META=flatpak/$APP.metainfo.xml
VER=$(sed -n 's/^#define PORT_VERSION "\(.*\)"/\1/p' src/d3d8/updater.h)

for f in "$MAN" "$DESK" "$META" tools/make-flatpak.sh flatpak/flatpak.yml; do
    [ -f "$f" ] || bad "$f is missing"
done

# The manifest: what flatpak-builder needs to build the launcher-only Linux port.
grep -q "^app-id: $APP\$" "$MAN" || bad "the manifest does not name $APP as the app id"
grep -q "^runtime: org.freedesktop.Platform\$" "$MAN" || bad "the manifest does not use org.freedesktop.Platform"
grep -q "^sdk: org.freedesktop.Sdk\$" "$MAN" || bad "the manifest does not use org.freedesktop.Sdk"
grep -q "^command: sh3-pc\$" "$MAN" || bad "the manifest does not start sh3-pc"
grep -q "SDL/releases/download/release-2.30.9/SDL2-2.30.9.tar.gz" "$MAN" || bad "the manifest does not fetch SDL2 2.30.9"
grep -q "sha256: 24b574f71c87a763f50704bbb630cbe38298d544a1f890f099a4696b1d6beba4" "$MAN" || bad "the manifest has no sha256 for the SDL2 tarball"
grep -q -- "-DLAUNCHER_ONLY=ON" "$MAN" || bad "the manifest does not build the launcher only"
grep -q "install -Dm755 _build/sh3 /app/bin/sh3-pc" "$MAN" || bad "the manifest does not install the launcher as sh3-pc"
grep -q -- "--socket=wayland" "$MAN" && grep -q -- "--socket=x11" "$MAN" || bad "the manifest allows neither Wayland nor X11"
grep -q -- "--device=all" "$MAN" || bad "the manifest gives the gamepads no input devices"
grep -q -- "--filesystem=home" "$MAN" || bad "the manifest cannot read the game folder in home"
grep -q "path: .." "$MAN" || bad "the manifest does not build this tree"
grep -q "skip:" "$MAN" && grep -q "flatpak" "$MAN" || bad "the manifest does not skip its own folder when copying the tree"

# The desktop entry: the app id, an Exec that matches the installed binary, the icon and Games.
grep -q "^\[Desktop Entry\]" "$DESK" || bad "the desktop file has no [Desktop Entry]"
grep -q "^Exec=sh3-pc\$" "$DESK" || bad "the desktop file's Exec is not sh3-pc"
grep -q "^Icon=$APP\$" "$DESK" || bad "the desktop file's icon is not $APP"
grep -q "^Categories=Game;" "$DESK" || bad "the desktop file is not in Game"
grep -q "^Type=Application\$" "$DESK" || bad "the desktop file is not an Application"

# The metainfo and the desktop file parse as XML / survive a XML parse of the metainfo, and the metainfo names the
# same app id, the desktop file, the binary and this release.
py=python
command -v python >/dev/null 2>&1 || py=python3
"$py" - "$META" "$DESK" "$APP" "$VER" "$MAN" <<'PY' || bad "the metainfo, the desktop file, the manifest or the scripts do not agree"
import sys, xml.etree.ElementTree as ET
meta, desk, app, ver, man = sys.argv[1:6]
root = ET.parse(meta).getroot()
assert root.tag == "component", root.tag
assert root.findtext("id") == app, root.findtext("id")
assert root.findtext("metadata_license"), "no metadata licence"
assert root.findtext("project_license") == "MIT", root.findtext("project_license")
assert (root.findtext("launchable") or "").strip() == app + ".desktop", root.findtext("launchable")
assert root.find("provides/binary").text == "sh3-pc"
rels = [r.get("version") for r in root.findall("releases/release")]
assert ver in rels, (ver, rels)
# The desktop file: every line is a key=value or a [section], and the required keys are there.
keys = {}
for line in open(desk, encoding="utf-8"):
    line = line.strip()
    if not line or line.startswith("#") or line.startswith("["):
        continue
    assert "=" in line, line
    k, v = line.split("=", 1)
    keys[k] = v
for k in ("Type", "Name", "Comment", "Exec", "Icon", "Categories"):
    assert keys.get(k), "desktop file lacks " + k
# The manifest: no tabs (YAML forbids them for indentation), balanced quotes, the modules are named.
text = open(man, encoding="utf-8").read()
assert "\t" not in text, "tab in the YAML manifest"
assert text.count('"') % 2 == 0, "unbalanced double quotes in the YAML manifest"
assert "  - name: SDL2" in text and "  - name: sh3-pc" in text, "the manifest's modules are not SDL2 and sh3-pc"
print("flatpak files: metainfo, desktop entry and manifest agree on", app, ver)
PY

# The make script is valid shell and names the same version as PORT_VERSION by default, like the other release
# scripts (make-appimage.sh, make-macos-app.sh, make-windows-zip.sh), and the workflow copy builds it.
bash -n tools/make-flatpak.sh || bad "tools/make-flatpak.sh is not valid shell"
for s in tools/make-flatpak.sh tools/make-appimage.sh tools/make-macos-app.sh tools/make-windows-zip.sh; do
    grep -q "VERSION=\${VERSION:-$VER}" "$s" || bad "$s does not default to VERSION $VER (PORT_VERSION is $VER)"
done
grep -q "tools/make-flatpak.sh" flatpak/flatpak.yml || bad "flatpak/flatpak.yml does not run tools/make-flatpak.sh"
grep -q "dist/\*.flatpak" flatpak/flatpak.yml || bad "flatpak/flatpak.yml does not upload the .flatpak"
# On a v* tag the workflow also attaches the bundle to the release for that tag: it needs contents: write, the tag
# check, the upload to an existing release (draft or published) and a draft release when the tag has none yet.
grep -q "permissions:" flatpak/flatpak.yml && grep -q "contents: write" flatpak/flatpak.yml || bad "flatpak/flatpak.yml does not ask for contents: write, so it cannot put the .flatpak on the release"
grep -qF "if: startsWith(github.ref, 'refs/tags/v')" flatpak/flatpak.yml || bad "flatpak/flatpak.yml does not limit the release attach to v* tags"
grep -qF 'gh release upload "$TAG" dist/*.flatpak --clobber' flatpak/flatpak.yml || bad "flatpak/flatpak.yml does not attach the .flatpak to the release"
grep -qF 'gh release create "$TAG" dist/*.flatpak --verify-tag --draft --generate-notes' flatpak/flatpak.yml || bad "flatpak/flatpak.yml does not create a draft release when the tag has none"
grep -q "bash tools/make-flatpak.sh" README.md || bad "the README does not say how to build the Flatpak bundle"
# The Linux AppImage job's script builds the Flatpak on CI and puts it in the tarball the workflow uploads.
grep -q "bash tools/make-flatpak.sh" tools/make-appimage.sh || bad "tools/make-appimage.sh does not build the Flatpak bundle on CI"
grep -q "sh3-pc-\$VERSION-Linux-x64.flatpak" tools/make-appimage.sh || bad "tools/make-appimage.sh does not carry the .flatpak in the tarball"
grep -q "elfutils" tools/make-appimage.sh || bad "tools/make-appimage.sh does not install elfutils (eu-strip) for flatpak-builder"
grep -q "elfutils" flatpak/flatpak.yml || bad "flatpak/flatpak.yml does not install elfutils (eu-strip) for flatpak-builder"
grep -q "eu-strip" tools/make-flatpak.sh || bad "tools/make-flatpak.sh does not name eu-strip (elfutils)"
grep -q 'FLATPAK_ID' src/runtime/rt_core.c || bad "the launcher does not move its settings folder inside a Flatpak"
grep -q 'SH3_HOME' src/runtime/rt_core.c || bad "the Linux side ignores SH3_HOME"
grep -q "set(PORT_VERSION \"$VER\"" CMakeLists.txt || bad "CMakeLists.txt's PORT_VERSION is not $VER (updater.h says $VER)"
# The workflow under .github/workflows/ is the same file as the source copy beside the manifest. The release token
# has no "workflow" scope, so workflow edits go in through the GitHub web editor (or another token); the two files
# must not drift apart.
if [ -f .github/workflows/flatpak.yml ]; then
    # Compared without CR and without caring about a missing final newline (the web editor may add or drop it).
    a=$(tr -d '\r' < flatpak/flatpak.yml)
    b=$(tr -d '\r' < .github/workflows/flatpak.yml)
    [ "$a" = "$b" ] || bad ".github/workflows/flatpak.yml differs from flatpak/flatpak.yml"
fi

if [ "$fail" = 0 ]; then echo "flatpak: the files, the desktop entry, the metainfo and the version ($VER) agree"; fi
exit "$fail"
