/* Better graphics for the copy's own game: Steam006's Silent Hill 3 PC Fix and a texture pack, both of them the
 * player's own downloads, staged into the game folder by one Options row.
 *
 * The PC Fix is a d3d8.dll wrapper plus its .ini, and its own readme says to copy its files into the game folder;
 * a retail texture pack replaces the .arc files the game reads from data/. Neither is in this repository, and
 * neither is downloaded by the launcher: the player drops the fix's or the pack's .zip on the launcher window (or
 * unpacks it by hand) into mods/pc-fix/ or mods/texture-pack/, and Options > Graphics mod copies those in. What it
 * replaces is kept as <name>.sh3-pc-backup and listed in graphics-mod.staged, so Off puts the game folder back the
 * way it was.
 *
 * The fix is a d3d8.dll wrapper, and so is the camera mod: only one of them can sit beside sh3.exe, so turning
 * this row on while Options > Camera mod is staged is refused with that sentence rather than done half way. */
#pragma once
#include <stddef.h>

/* What the player's two folders hold now, for the row's own line. */
typedef struct {
    int fix_files;  /* files in mods/pc-fix/ */
    int fix_dll;    /* d3d8.dll among them: without it the fix does nothing */
    int tex_files;  /* files in mods/texture-pack/ */
    int tex_arcs;   /* .arc files among them, which is what replaces the game's data/ */
    int tex_new;    /* of those, how many the game has no file for */
} GfxFound;

int gfx_mod_have(const char *game);    /* mods/pc-fix/ or mods/texture-pack/ has files */
int gfx_mod_staged(const char *game);  /* the launcher has copied them into the game folder */

/* Reads both folders: what is there, and whether each .arc of the pack has a file of the game's own to replace.
 * A .arc the game has no file for is a pack for another version, or unpacked into the wrong shape. */
void gfx_mod_find(const char *game, GfxFound *f);

/* One line for the Options row: "nothing in mods/", "PC Fix only", "PC Fix + 14 textures", with
 * "(2 not in data/)" when part of the pack does not match the game. Returns that number. */
int gfx_mod_status(const char *game, char *out, size_t n);

/* Unpacks one of the two downloads into the folder the launcher stages it from, so the player does not have to
 * work out which folder a .zip belongs in: a d3d8.dll or Silent_Hill_3_PC_Fix.ini makes it the PC Fix, any .arc
 * makes it a texture pack. A wrapper folder around the archive's own files (PC_Fix_2.9/, SH3 HD/) is stripped;
 * __MACOSX/ and the other files a Mac zip leaves behind are skipped. A folder already there is replaced: dropping
 * a newer download does not leave the old one's files behind to be staged as well.
 *
 * Returns GFX_IMPORT_FIX or GFX_IMPORT_TEX with a sentence in what, GFX_IMPORT_NOT for an archive that is not a
 * graphics mod (the caller's own mod installer takes it), or GFX_IMPORT_REFUSED with the reason in err - a .7z
 * or .rar, which needs 7-Zip first, being the usual one. Nothing is written when it is not a graphics archive. */
#define GFX_IMPORT_NOT 0
#define GFX_IMPORT_FIX 1
#define GFX_IMPORT_TEX 2
#define GFX_IMPORT_REFUSED (-1)
int gfx_mod_import(const char *game, const char *zip, char *what, size_t what_n, char *err, size_t err_n);

/* 1 when the game folder is as asked for: on copies the files in mods/pc-fix/ beside sh3.exe and the pack in
 * mods/texture-pack/ into the game folder (a loose .arc at the top of the pack goes to data/, where the game
 * reads it), backing up what it replaces; off deletes what it copied and puts those backups back. 0 with a
 * sentence in note - the folders it makes and names when they are empty being the usual one. */
int gfx_mod_set(const char *game, int on, char *note, size_t note_n);
