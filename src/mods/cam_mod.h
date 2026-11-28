/* The over the shoulder camera mod: ZealotTormunds' Silent Hill 3 Camera Mod is a d3d8.dll wrapper that goes next
 * to sh3.exe and moves the game's own camera behind Heather's shoulder (F2 in game, F1 in the pause menu for its
 * settings). The launcher-only build starts the copy's own sh3.exe, so that mod - not camera= in sh3.ini, which
 * this port's renderer reads - is what gives the retail game an over the shoulder view.
 *
 * None of it is in this repository: the player downloads it (github.com/zealottormunds/sh3cammod) and unpacks it
 * into mods/camera-mod/. Options > Camera mod then copies those files next to sh3.exe, which is how the mod
 * installs itself, keeping a copy of anything it replaces - a Steam006 fix's d3d8.dll, for one - and a list of
 * what it copied, so turning the row off puts the game's folder back the way it was. */
#pragma once
#include <stddef.h>

int cam_mod_have(const char *game);    /* the player's copy is in mods/camera-mod/ */
int cam_mod_staged(const char *game);  /* the launcher has copied it beside sh3.exe */

/* 1 when the game folder is as asked for: on copies the files in mods/camera-mod/ next to sh3.exe (backing up
 * what it replaces), off restores those backups and removes what it copied. 0 with a sentence in note - "unpack
 * the mod into mods/camera-mod/", which it creates, being the usual one. */
int cam_mod_set(const char *game, int on, char *note, size_t note_n);
