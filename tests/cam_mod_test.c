/* tests/cam_mod_test.c: src/mods/cam_mod.c on a fake game folder, without the game or the mod.
 * Every test: bash tests/run.sh.
 *
 * What the Options > Camera mod row has to get right is that it is reversible: turning it off puts the game's
 * own d3d8.dll back byte for byte (a Steam006 fix lives at exactly that name), leaves every file the mod does not
 * replace alone, and refuses to claim it did anything when the player has not unpacked the mod yet.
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

int cam_mod_have(const char *game);
int cam_mod_staged(const char *game);
int cam_mod_set(const char *game, int on, char *note, size_t nn);

void rt_log(const char *fmt, ... ) { (void)fmt; }  /* cam_mod.c's log: this test reads the files instead */

#define GAME "cam_mod_test/game"

static int fails;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); fails++; } } while (0)

static void put(const char *path, const char *text) {
    FILE *f = fopen(path, "wb");
    if (f) { fputs(text, f); fclose(f); }
}

/* A file's bytes, or "" when it is not there: the difference between empty and absent is checked by is_file. */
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
    remove(GAME "/camera-mod.staged");
    remove(GAME "/sh3.ini");
    remove(GAME "/mods/camera-mod/d3d8.dll");
    remove(GAME "/mods/camera-mod/readme.txt");
    RMDIR(GAME "/mods/camera-mod");
    RMDIR(GAME "/mods");
    RMDIR(GAME);
    RMDIR("cam_mod_test");
}

int main(void) {
    char note[300] = "";

    clean();
    MKDIR("cam_mod_test");
    MKDIR(GAME);
    MKDIR(GAME "/mods");
    MKDIR(GAME "/mods/camera-mod");
    CHECK(!cam_mod_have(GAME), "an empty mods/camera-mod/ counts as the mod being there");
    CHECK(!cam_mod_staged(GAME), "an untouched game folder is reported as staged");

    /* Turning it on with nothing unpacked creates the folder and says where the mod goes, without touching the
     * game folder. */
    CHECK(!cam_mod_set(GAME, 1, note, sizeof note), "turning the mod on without any files succeeded");
    CHECK(strstr(note, "mods/camera-mod") != NULL, "the note does not say where the mod goes");
    CHECK(!is_file(GAME "/camera-mod.staged"), "a manifest was written for a mod that is not there");

    put(GAME "/sh3.ini", "resolution=1280x720\n");
    put(GAME "/mods/camera-mod/d3d8.dll", "the camera mod");
    put(GAME "/mods/camera-mod/readme.txt", "ZealotTormunds' readme");
    CHECK(cam_mod_have(GAME), "the unpacked mod is not detected");

    /* Over an existing d3d8.dll - a Steam006 fix - the mod's own goes in and the fix is kept. */
    put(GAME "/d3d8.dll", "the steam006 fix");
    CHECK(cam_mod_set(GAME, 1, note, sizeof note), note);
    CHECK(cam_mod_staged(GAME), "no manifest after staging");
    CHECK(!strcmp(slurp(GAME "/d3d8.dll"), "the camera mod"), "the mod's dll is not beside sh3.exe");
    CHECK(!strcmp(slurp(GAME "/d3d8.dll.sh3-pc-backup"), "the steam006 fix"), "the fix was not kept");
    CHECK(!strcmp(slurp(GAME "/mods/camera-mod/readme.txt"), "ZealotTormunds' readme"), "staging moved the mod's own file");

    /* Asking again changes nothing: the backup is the player's file, not the mod's dll. */
    CHECK(cam_mod_set(GAME, 1, note, sizeof note), "staging twice failed");
    CHECK(!strcmp(slurp(GAME "/d3d8.dll.sh3-pc-backup"), "the steam006 fix"), "staging twice overwrote the backup");

    /* Off puts the game's folder back, byte for byte, and leaves what the mod does not replace alone. */
    CHECK(cam_mod_set(GAME, 0, note, sizeof note), note);
    CHECK(!cam_mod_staged(GAME), "the manifest is still there after turning it off");
    CHECK(!strcmp(slurp(GAME "/d3d8.dll"), "the steam006 fix"), "the fix was not put back");
    CHECK(!is_file(GAME "/d3d8.dll.sh3-pc-backup"), "the backup was left in the game folder");
    CHECK(!is_file(GAME "/readme.txt"), "a file the mod brought was left beside sh3.exe");
    CHECK(!strcmp(slurp(GAME "/sh3.ini"), "resolution=1280x720\n"), "a file the mod does not replace changed");
    CHECK(cam_mod_set(GAME, 0, note, sizeof note), "turning it off twice failed");

    /* A game folder that never held a d3d8.dll: turning it back off removes only what was copied. */
    remove(GAME "/d3d8.dll");
    CHECK(cam_mod_set(GAME, 1, note, sizeof note), note);
    CHECK(!strcmp(slurp(GAME "/d3d8.dll"), "the camera mod"), "the mod's dll is not there on a clean folder");
    CHECK(cam_mod_set(GAME, 0, note, sizeof note), note);
    CHECK(!is_file(GAME "/d3d8.dll"), "the copied dll was left behind");
    CHECK(is_file(GAME "/mods/camera-mod/d3d8.dll"), "turning it off deleted the player's own copy");

    clean();
    RMDIR("cam_mod_test");
    printf(fails ? "%d check(s) failed\n" : "camera mod: all checks passed\n", fails);
    return fails != 0;
}
