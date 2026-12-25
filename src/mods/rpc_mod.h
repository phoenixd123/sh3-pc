/* Discord Rich Presence for the copy's own game: tenus69's Silent Hill 3 Discord Rich Presence (SH3RichPresence)
 * is an ASI mod that runs inside the retail sh3.exe and shows the area and the game in Discord. It is not part of
 * this repository and is not downloaded here: the player gets its ASI edition (Nexus mod 85, or
 * github.com/tenus69/SH3RichPresence) and drops its .zip on the launcher window or unpacks it into
 * mods/discord-rpc/. Options > Discord Rich Presence then copies its files beside sh3.exe - SH3RichPresence.asi,
 * the Ultimate ASI Loader's dinput8.dll that loads it, and discord-rpc.dll - keeping a copy of anything they
 * replace as <name>.sh3-pc-backup and a list of what it copied in discord-rpc.staged, so turning the row off puts
 * the game folder back the way it was.
 *
 * It works with Play on Windows only: it is a 32-bit Windows library for the 2003 sh3.exe, which is what the
 * launcher-only build starts. The port's own recompiled game is 64-bit and never loads it. */
#pragma once
#include <stddef.h>

/* What mods/discord-rpc/ holds now, for the row's own line. */
typedef struct {
    int files;   /* files in mods/discord-rpc/ */
    int asi;     /* SH3RichPresence.asi among them: the mod itself */
    int loader;  /* dinput8.dll among them: Ultimate ASI Loader, which loads the .asi into sh3.exe */
} RpcFound;

int rpc_mod_have(const char *game);    /* mods/discord-rpc/ has files */
int rpc_mod_staged(const char *game);  /* the launcher has copied them beside sh3.exe */

/* Reads mods/discord-rpc/: how many files, whether the .asi is there, whether the loader dll is. */
void rpc_mod_find(const char *game, RpcFound *f);

/* One line for the Options row: "nothing in mods/", "SH3RichPresence.asi + dinput8.dll",
 * "SH3RichPresence.asi only", "dinput8.dll only" or "no SH3RichPresence.asi". Returns 1 when both the mod and
 * its loader are there (the combination that shows anything in Discord). */
int rpc_mod_status(const char *game, char *out, size_t n);

/* Unpacks a dropped .zip that holds SH3RichPresence.asi into mods/discord-rpc/, so the player does not have to
 * work out where the mod's files go: a wrapper folder around the archive's files (SH3RichPresence/, a version
 * folder) is stripped and the junk a Mac zip leaves behind is skipped. A folder already there is replaced, so a
 * newer download does not leave the old one's files to be staged as well.
 *
 * Returns RPC_IMPORT_MOD with a sentence in what, RPC_IMPORT_NOT for an archive that is not this mod (the
 * graphics importer or the mod installer takes it), or RPC_IMPORT_REFUSED with the reason in err (a .zip that
 * cannot be read, or no game folder yet). Nothing is written when it is not this mod. */
#define RPC_IMPORT_NOT 0
#define RPC_IMPORT_MOD 1
#define RPC_IMPORT_REFUSED (-1)
int rpc_mod_import(const char *game, const char *zip, char *what, size_t what_n, char *err, size_t err_n);

/* 1 when the game folder is as asked for: on copies the files in mods/discord-rpc/ next to sh3.exe (backing up
 * what they replace), off deletes what it copied and puts those backups back. 0 with a sentence in note - the
 * folder it makes and names when it is empty, or a folder without SH3RichPresence.asi, being the usual ones. */
int rpc_mod_set(const char *game, int on, char *note, size_t note_n);
