/* Better graphics for the copy's own game: Steam006's Silent Hill 3 PC Fix and a texture pack, both of them the
 * player's own downloads, staged into the game folder by one Options row.
 *
 * The PC Fix is a d3d8.dll wrapper plus its .ini, and its own readme says to copy its files into the game folder;
 * a retail texture pack replaces the .arc files the game reads from data/. Neither is in this repository, and
 * neither is downloaded by the launcher: the player unpacks the fix into mods/pc-fix/ and the pack into
 * mods/texture-pack/, and Options > Graphics mod copies them in. What it replaces is kept as
 * <name>.sh3-pc-backup and listed in graphics-mod.staged, so Off puts the game folder back the way it was.
 *
 * The fix is a d3d8.dll wrapper, and so is the camera mod: only one of them can sit beside sh3.exe, so turning
 * this row on while Options > Camera mod is staged is refused with that sentence rather than done half way. */
#pragma once
#include <stddef.h>

int gfx_mod_have(const char *game);    /* mods/pc-fix/ or mods/texture-pack/ has files */
int gfx_mod_staged(const char *game);  /* the launcher has copied them into the game folder */

/* 1 when the game folder is as asked for: on copies the files in mods/pc-fix/ beside sh3.exe and the pack in
 * mods/texture-pack/ into the game folder (a loose .arc at the top of the pack goes to data/, where the game
 * reads it), backing up what it replaces; off deletes what it copied and puts those backups back. 0 with a
 * sentence in note - the folders it makes and names when they are empty being the usual one. */
int gfx_mod_set(const char *game, int on, char *note, size_t note_n);
