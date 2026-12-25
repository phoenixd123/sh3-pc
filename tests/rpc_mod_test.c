/* tests/rpc_mod_test.c: src/mods/rpc_mod.c on a fake game folder, without the game or the mod.
 * Every test: bash tests/run.sh.
 *
 * What the Options > Discord Rich Presence row has to get right is that it is reversible and honest: turning it
 * off puts the game's own files back byte for byte (a dinput8.dll another ASI mod put there, for example),
 * leaves every file the mod does not replace alone, refuses to stage a folder without SH3RichPresence.asi, and
 * names on the row what mods/discord-rpc/ holds - including a folder with only the loader or only the .asi.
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

#include "../src/mods/rpc_mod.h"

void rt_log(const char *fmt, ... ) { (void)fmt; }  /* rpc_mod.c's log: this test reads the files instead */

#define GAME "rpc_mod_test/game"
#define SRC GAME "/mods/discord-rpc"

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
    remove(GAME "/SH3RichPresence.asi");
    remove(GAME "/SH3RichPresence.asi.sh3-pc-backup");
    remove(GAME "/dinput8.dll");
    remove(GAME "/dinput8.dll.sh3-pc-backup");
    remove(GAME "/discord-rpc.dll");
    remove(GAME "/discord-rpc.dll.sh3-pc-backup");
    remove(GAME "/readme.txt");
    remove(GAME "/discord-rpc.staged");
    remove(GAME "/sh3.ini");
    remove(SRC "/SH3RichPresence.asi");
    remove(SRC "/dinput8.dll");
    remove(SRC "/discord-rpc.dll");
    remove(SRC "/readme.txt");
    RMDIR(SRC);
    RMDIR(GAME "/mods");
    RMDIR(GAME);
    RMDIR("rpc_mod_test");
}

int main(void) {
    char note[400] = "", st[160] = "";

    clean();
    MKDIR("rpc_mod_test");
    MKDIR(GAME);
    MKDIR(GAME "/mods");
    MKDIR(SRC);
    CHECK(!rpc_mod_have(GAME), "an empty mods/discord-rpc/ counts as the mod being there");
    CHECK(!rpc_mod_staged(GAME), "an untouched game folder is reported as staged");
    CHECK(!rpc_mod_status(GAME, st, sizeof st), "an empty folder is reported as complete");
    CHECK(!strcmp(st, "nothing in mods/"), "the row does not say the folder is empty");

    /* Turning it on with nothing unpacked creates the folder and says where the mod goes, without touching the
     * game folder. */
    CHECK(!rpc_mod_set(GAME, 1, note, sizeof note), "turning it on without any files succeeded");
    CHECK(strstr(note, "mods/discord-rpc") != NULL, "the note does not say where the mod goes");
    CHECK(!is_file(GAME "/discord-rpc.staged"), "a manifest was written for a mod that is not there");
    CHECK(!is_file(GAME "/SH3RichPresence.asi"), "the empty row still changed the game folder");

    /* The player's ASI edition, laid out flat the way the Nexus zip unpacks: the .asi, the loader and the RPC
     * dll, with one unrelated DLL another mod had put beside sh3.exe already. */
    put(GAME "/sh3.ini", "resolution=1280x720\n");
    put(GAME "/dinput8.dll", "another asi mod's loader");
    put(SRC "/SH3RichPresence.asi", "the rich presence asi");
    put(SRC "/dinput8.dll", "ultimate asi loader");
    put(SRC "/discord-rpc.dll", "the rpc dll");
    put(SRC "/readme.txt", "tenus69's readme");
    CHECK(rpc_mod_have(GAME), "the unpacked mod is not detected");
    RpcFound f;
    rpc_mod_find(GAME, &f);
    CHECK(f.files == 4 && f.asi == 1 && f.loader == 1, "the mod's files are not counted");
    CHECK(rpc_mod_status(GAME, st, sizeof st), "the complete mod is not reported as complete");
    CHECK(!strcmp(st, "SH3RichPresence.asi + dinput8.dll"), "the row's line does not name the .asi and the loader");

    /* On: the mod's files go beside sh3.exe and the loader that was in the way is kept. */
    CHECK(rpc_mod_set(GAME, 1, note, sizeof note), note);
    CHECK(rpc_mod_staged(GAME), "no manifest after staging");
    CHECK(!strcmp(slurp(GAME "/SH3RichPresence.asi"), "the rich presence asi"), "the .asi is not beside sh3.exe");
    CHECK(!strcmp(slurp(GAME "/dinput8.dll"), "ultimate asi loader"), "the loader is not beside sh3.exe");
    CHECK(!strcmp(slurp(GAME "/discord-rpc.dll"), "the rpc dll"), "discord-rpc.dll is not beside sh3.exe");
    CHECK(!strcmp(slurp(GAME "/readme.txt"), "tenus69's readme"), "the mod's readme was not copied");
    CHECK(!strcmp(slurp(GAME "/dinput8.dll.sh3-pc-backup"), "another asi mod's loader"),
          "the loader that was in the way was not kept");
    CHECK(is_file(SRC "/SH3RichPresence.asi"), "staging moved the player's own copy");

    /* Asking again changes nothing: the backup is the player's file, not the mod's dll. */
    CHECK(rpc_mod_set(GAME, 1, note, sizeof note), "staging twice failed");
    CHECK(!strcmp(slurp(GAME "/dinput8.dll.sh3-pc-backup"), "another asi mod's loader"), "staging twice overwrote the backup");

    /* Off puts the game folder back, byte for byte, and leaves what the mod does not replace alone. */
    CHECK(rpc_mod_set(GAME, 0, note, sizeof note), note);
    CHECK(!rpc_mod_staged(GAME), "the manifest is still there after turning it off");
    CHECK(!strcmp(slurp(GAME "/dinput8.dll"), "another asi mod's loader"), "the other mod's loader was not put back");
    CHECK(!is_file(GAME "/dinput8.dll.sh3-pc-backup"), "the backup was left in the game folder");
    CHECK(!is_file(GAME "/SH3RichPresence.asi"), "the .asi was left beside sh3.exe");
    CHECK(!is_file(GAME "/discord-rpc.dll"), "discord-rpc.dll was left beside sh3.exe");
    CHECK(!is_file(GAME "/readme.txt"), "the mod's readme was left beside sh3.exe");
    CHECK(!strcmp(slurp(GAME "/sh3.ini"), "resolution=1280x720\n"), "a file the mod does not replace changed");
    CHECK(is_file(SRC "/SH3RichPresence.asi"), "turning it off deleted the player's own copy");
    CHECK(rpc_mod_set(GAME, 0, note, sizeof note), "turning it off twice failed");

    /* A clean game folder with no dinput8.dll: On copies, Off removes only what was copied. */
    remove(GAME "/dinput8.dll");
    CHECK(rpc_mod_set(GAME, 1, note, sizeof note), note);
    CHECK(!strcmp(slurp(GAME "/SH3RichPresence.asi"), "the rich presence asi"), "the .asi is not there on a clean folder");
    CHECK(rpc_mod_set(GAME, 0, note, sizeof note), note);
    CHECK(!is_file(GAME "/SH3RichPresence.asi"), "the copied .asi was left behind");
    CHECK(!is_file(GAME "/discord-rpc.dll"), "the copied discord-rpc.dll was left behind");

    /* Without the loader the row says so, and still stages the .asi (the player may have the loader already). */
    remove(SRC "/dinput8.dll");
    CHECK(!rpc_mod_status(GAME, st, sizeof st), "a folder without the loader is reported as complete");
    CHECK(!strcmp(st, "SH3RichPresence.asi only"), "the row does not say the loader is missing");
    CHECK(rpc_mod_set(GAME, 1, note, sizeof note), "a folder with only the .asi was not staged");
    CHECK(rpc_mod_set(GAME, 0, note, sizeof note), note);

    /* Only the loader, or neither: the row names it and On refuses rather than copying a mod that does nothing. */
    remove(SRC "/SH3RichPresence.asi");
    put(SRC "/dinput8.dll", "ultimate asi loader");
    CHECK(!rpc_mod_status(GAME, st, sizeof st), "a folder with only the loader is reported as complete");
    CHECK(!strcmp(st, "dinput8.dll only"), "the row does not say the .asi is missing");
    CHECK(!rpc_mod_set(GAME, 1, note, sizeof note), "a folder without SH3RichPresence.asi was staged");
    CHECK(strstr(note, "SH3RichPresence.asi") != NULL, "the refusal does not name the missing .asi");
    CHECK(!is_file(GAME "/discord-rpc.staged"), "a manifest was written for a folder without the .asi");
    CHECK(!is_file(GAME "/dinput8.dll"), "the refusal still changed the game folder");

    remove(SRC "/dinput8.dll");
    put(SRC "/readme.txt", "tenus69's readme");
    CHECK(!rpc_mod_status(GAME, st, sizeof st), "a folder with unrelated files is reported as complete");
    CHECK(!strcmp(st, "no SH3RichPresence.asi"), "the row does not say the .asi is missing");

    /* No game folder at all: the row says so instead of writing anywhere. */
    CHECK(!rpc_mod_set("", 1, note, sizeof note), "an empty game folder was staged");
    CHECK(strstr(note, "no game folder") != NULL, "the empty game folder was not named");

    clean();
    RMDIR("rpc_mod_test");
    printf(fails ? "%d check(s) failed\n" : "discord rpc mod: all checks passed\n", fails);
    return fails != 0;
}
