/* stop_key= in sh3.ini: the key combination that ends the copy's own sh3.exe when it stops answering, on
 * Linux (Options > Stop key; the launcher grabs it on the X display while the game runs, rt_core.c). One parser
 * for the Options row, the log and the grab, so all three agree on what a combination means and what it is
 * called.
 *
 *   stop_key=ctrl+alt+end     the default: Ctrl, Alt and a key
 *   stop_key=off              no stop key
 *
 * Modifiers: ctrl (control), alt, shift, super (meta, win). Keys: end, home, insert, delete, pause, escape
 * (esc), f1 to f12, a to z, 0 to 9. At least one of Ctrl, Alt or Super is needed: Shift alone or no modifier
 * would take a key away from the game itself. */
#pragma once
#include <stddef.h>

#define RT_STOP_CTRL 1u
#define RT_STOP_ALT 2u
#define RT_STOP_SHIFT 4u
#define RT_STOP_SUPER 8u

enum {
    RT_STOP_KEY_NONE = 0,
    RT_STOP_KEY_END, RT_STOP_KEY_HOME, RT_STOP_KEY_INSERT, RT_STOP_KEY_DELETE, RT_STOP_KEY_PAUSE,
    RT_STOP_KEY_ESCAPE,
    RT_STOP_KEY_F1, RT_STOP_KEY_F12 = RT_STOP_KEY_F1 + 11,
    RT_STOP_KEY_A, RT_STOP_KEY_Z = RT_STOP_KEY_A + 25,
    RT_STOP_KEY_0, RT_STOP_KEY_9 = RT_STOP_KEY_0 + 9
};

#define RT_STOP_DEFAULT "ctrl+alt+end"

/* 1: a key combination, in *mods and *key; 0: "off" or "none" (no stop key); -1: not understood. */
int rt_stop_key_parse(const char *spec, unsigned *mods, int *key);
/* "Ctrl+Alt+End" for a combination rt_stop_key_parse returned 1 for; 0 for anything else. */
int rt_stop_key_name(unsigned mods, int key, char *out, size_t n);
/* The X11 keysym name of a key: "End", "F12", "a", "0"; 1 when written. */
int rt_stop_key_xname(int key, char *out, size_t n);
