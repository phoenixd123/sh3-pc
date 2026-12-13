/* tests/gfx_mod_test.c: src/mods/gfx_mod.c on a fake game folder, without the game or either download.
 * Every test: bash tests/run.sh.
 *
 * What the Options > Graphics mod row has to get right is that it is reversible and that it puts each download
 * where its own readme says: Steam006's PC Fix beside sh3.exe, the texture pack's .arc files over the game's own
 * in data/. Turning the row off has to bring those .arc files back byte for byte, leave everything else alone, and
 * refuse to touch a folder while the camera mod - the other d3d8.dll - is staged.
 */
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#define RMDIR(p) _rmdir(p)
#else
#include <sys/stat.h>
#include <unistd.h>
#define MKDIR(p) mkdir((p), 0777)
#define RMDIR(p) rmdir(p)
#endif

#include "../src/mods/gfx_mod.h"

void rt_log(const char *fmt, ... ) { (void)fmt; }  /* gfx_mod.c's log: this test reads the files instead */

#define GAME "gfx_mod_test/game"

static int fails;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); fails++; } } while (0)

static void put(const char *path, const char *text) {
    FILE *f = fopen(path, "wb");
    if (f) { fputs(text, f); fclose(f); }
}

/* A file's bytes, or "" when it is not there: empty and absent are told apart by is_file. */
static const char *slurp(const char *path) {
    static char buf[512];
    FILE *f = fopen(path, "rb");
    size_t n = f ? fread(buf, 1, sizeof buf - 1, f) : 0;
    if (f) fclose(f);
    buf[n] = 0;
    return buf;
}

static int is_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != NULL;
}

static void clean(void) {
    remove(GAME "/d3d8.dll");
    remove(GAME "/d3d8.dll.sh3-pc-backup");
    remove(GAME "/Silent_Hill_3_PC_Fix.ini");
    remove(GAME "/Silent_Hill_3_PC_Fix.ini.sh3-pc-backup");
    remove(GAME "/graphics-mod.staged");
    remove(GAME "/camera-mod.staged");
    remove(GAME "/sh3.ini");
    remove(GAME "/data/arc.arc");
    remove(GAME "/data/arc.arc.sh3-pc-backup");
    remove(GAME "/data/loose.arc");
    remove(GAME "/data/loose.arc.sh3-pc-backup");
    remove(GAME "/extra/extra.dll");
    RMDIR(GAME "/extra");
    remove(GAME "/mods/pc-fix/d3d8.dll");
    remove(GAME "/mods/pc-fix/Silent_Hill_3_PC_Fix.ini");
    remove(GAME "/mods/pc-fix/extra/extra.dll");
    remove(GAME "/mods/texture-pack/data/arc.arc");
    remove(GAME "/mods/texture-pack/loose.arc");
    remove(GAME "/mods/camera-mod/d3d8.dll");
    RMDIR(GAME "/mods/pc-fix/extra");
    RMDIR(GAME "/mods/pc-fix");
    RMDIR(GAME "/mods/texture-pack/data");
    RMDIR(GAME "/mods/texture-pack");
    RMDIR(GAME "/mods/camera-mod");
    RMDIR(GAME "/mods");
    RMDIR(GAME "/data");
    RMDIR(GAME);
    RMDIR("gfx_mod_test");
}

int main(void) {
    char note[400] = "";

    clean();
    MKDIR("gfx_mod_test");
    MKDIR(GAME);
    MKDIR(GAME "/data");
    MKDIR(GAME "/mods");
    MKDIR(GAME "/mods/pc-fix");
    MKDIR(GAME "/mods/pc-fix/extra");
    MKDIR(GAME "/mods/texture-pack");
    MKDIR(GAME "/mods/texture-pack/data");
    CHECK(!gfx_mod_have(GAME), "two empty folders count as a graphics mod being there");
    CHECK(!gfx_mod_staged(GAME), "an untouched game folder is reported as staged");

    /* Turning it on with nothing unpacked makes both folders and says where the downloads go, without touching
     * the game folder. */
    char st[160];
    gfx_mod_status(GAME, st, sizeof st);
    CHECK(!strcmp(st, "nothing in mods/"), "the row does not say the two folders are empty");
    CHECK(!gfx_mod_set(GAME, 1, note, sizeof note), "turning it on without any files succeeded");
    CHECK(strstr(note, "mods/pc-fix") && strstr(note, "mods/texture-pack"), "the note does not name both folders");
    CHECK(!is_file(GAME "/graphics-mod.staged"), "a manifest was written for downloads that are not there");
    CHECK(!is_file(GAME "/d3d8.dll"), "the empty row still changed the game folder");

    /* The player's two downloads, laid out the way their readmes say: the fix flat (with one subfolder of its
     * own), the pack with its data/ tree, plus a loose .arc a flat zip would leave. */
    put(GAME "/sh3.ini", "resolution=1280x720\n");
    put(GAME "/data/arc.arc", "the game's own arc");
    put(GAME "/mods/pc-fix/d3d8.dll", "the pc fix");
    put(GAME "/mods/pc-fix/Silent_Hill_3_PC_Fix.ini", "[fix]");
    put(GAME "/mods/pc-fix/extra/extra.dll", "the fix's extra");
    put(GAME "/mods/texture-pack/data/arc.arc", "the texture pack's arc");
    put(GAME "/mods/texture-pack/loose.arc", "a flat pack's arc");
    CHECK(gfx_mod_have(GAME), "the unpacked downloads are not detected");

    /* What the row says it found: the fix has its d3d8.dll, the pack's two .arc files count, and one of them has
     * no file of the game's own to replace - the check that a pack is for this release. */
    GfxFound f;
    gfx_mod_find(GAME, &f);
    CHECK(f.fix_files == 3 && f.fix_dll == 1, "the fix's files are not counted");
    CHECK(f.tex_files == 2 && f.tex_arcs == 2, "the pack's .arc files are not counted");
    CHECK(f.tex_new == 1, "the loose .arc is not reported as one the game has no file for");
    gfx_mod_status(GAME, st, sizeof st);
    CHECK(strstr(st, "PC Fix") && strstr(st, "2 textures") && strstr(st, "1 not in data/"),
          "the row's line does not name what it found and what does not match");

    CHECK(gfx_mod_set(GAME, 1, note, sizeof note), note);
    CHECK(gfx_mod_staged(GAME), "no manifest after staging");
    CHECK(!strcmp(slurp(GAME "/d3d8.dll"), "the pc fix"), "the fix's dll is not beside sh3.exe");
    CHECK(!strcmp(slurp(GAME "/Silent_Hill_3_PC_Fix.ini"), "[fix]"), "the fix's ini is not beside sh3.exe");
    CHECK(!strcmp(slurp(GAME "/extra/extra.dll"), "the fix's extra"), "the fix's subfolder was not copied");
    CHECK(!strcmp(slurp(GAME "/data/arc.arc"), "the texture pack's arc"), "the pack's arc is not in data/");
    CHECK(!strcmp(slurp(GAME "/data/loose.arc"), "a flat pack's arc"), "a loose .arc was not put in data/");
    CHECK(!strcmp(slurp(GAME "/data/arc.arc.sh3-pc-backup"), "the game's own arc"), "the game's own arc was not kept");
    CHECK(!strcmp(slurp(GAME "/mods/pc-fix/d3d8.dll"), "the pc fix"), "staging moved the player's own copy");

    /* Asking again changes nothing: the backup is the game's file, not the pack's. */
    CHECK(gfx_mod_set(GAME, 1, note, sizeof note), "staging twice failed");
    CHECK(!strcmp(slurp(GAME "/data/arc.arc.sh3-pc-backup"), "the game's own arc"),
          "staging twice overwrote the backup");
    gfx_mod_find(GAME, &f);
    CHECK(f.tex_new == 1, "a staged pack counts its own copied .arc as one of the game's");

    /* The other d3d8.dll wrapper is staged: the row refuses instead of copying one over the other. */
    CHECK(gfx_mod_set(GAME, 0, note, sizeof note), note);
    put(GAME "/camera-mod.staged", "d3d8.dll\n");
    CHECK(!gfx_mod_set(GAME, 1, note, sizeof note), "the row staged over the camera mod");
    CHECK(strstr(note, "Camera mod") != NULL, "the refusal does not name the camera mod");
    CHECK(!gfx_mod_staged(GAME), "a manifest was written over the camera mod");
    remove(GAME "/camera-mod.staged");

    /* Off puts the game folder back, byte for byte, and leaves what neither download replaces alone. */
    CHECK(gfx_mod_set(GAME, 0, note, sizeof note), note);
    CHECK(!gfx_mod_staged(GAME), "the manifest is still there after turning it off");
    CHECK(!strcmp(slurp(GAME "/data/arc.arc"), "the game's own arc"), "the game's own arc was not put back");
    CHECK(!is_file(GAME "/data/arc.arc.sh3-pc-backup"), "the backup was left in the game folder");
    CHECK(!is_file(GAME "/d3d8.dll"), "a fix file with nothing to replace was left behind");
    CHECK(!is_file(GAME "/Silent_Hill_3_PC_Fix.ini"), "the fix's ini was left behind");
    CHECK(!is_file(GAME "/extra/extra.dll"), "the fix's subfolder file was left behind");
    CHECK(!is_file(GAME "/data/loose.arc"), "the loose arc was left behind");
    CHECK(!strcmp(slurp(GAME "/sh3.ini"), "resolution=1280x720\n"), "a file neither download replaces changed");
    CHECK(is_file(GAME "/mods/texture-pack/data/arc.arc"), "turning it off deleted the player's own copy");
    CHECK(gfx_mod_set(GAME, 0, note, sizeof note), "turning it off twice failed");
    gfx_mod_status(GAME, st, sizeof st);
    CHECK(strstr(st, "PC Fix") && strstr(st, "1 not in data/"), "the row's line changed after turning it off");

    /* A fix without its d3d8.dll does nothing: the row says so instead of claiming the PC Fix is there. */
    remove(GAME "/mods/pc-fix/d3d8.dll");
    gfx_mod_status(GAME, st, sizeof st);
    CHECK(strstr(st, "no d3d8.dll"), "a fix without its d3d8.dll is not flagged");

    /* A .7z or .rar is refused in one sentence, and nothing is written. */
    char what[200] = "";
    note[0] = 0;
    CHECK(gfx_mod_import(GAME, "some-mod.7z", what, sizeof what, note, sizeof note) == GFX_IMPORT_REFUSED,
          "a .7z was not refused");
    CHECK(strstr(note, "7-Zip") != NULL, "the refusal does not say what to do with a .7z");
    CHECK(!strcmp(st, gfx_mod_status(GAME, st, sizeof st) ? st : ""), "");

    /* No game folder at all: the row says so instead of writing anywhere. */
    CHECK(!gfx_mod_set("", 1, note, sizeof note), "an empty game folder was staged");
    CHECK(strstr(note, "no game folder") != NULL, "the empty game folder was not named");

    clean();
    RMDIR("gfx_mod_test");
    printf(fails ? "%d check(s) failed\n" : "graphics mod: all checks passed\n", fails);
    return fails != 0;
}
