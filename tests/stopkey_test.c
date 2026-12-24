/* tests/stopkey_test.c: stop_key= in sh3.ini (src/runtime/stopkey.c): what a combination is, what it is called
 * in the log and Options row, and what the Linux launcher hands the X server for it. Every test: bash tests/run.sh.
 */
#include <stdio.h>
#include <string.h>
#include "stopkey.h"

static int fails;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); fails++; } } while (0)

/* One spec that is understood: its modifiers, key, name and X11 keysym name. */
static void parses(const char *spec, unsigned want_mods, int want_key, const char *want_name, const char *want_x) {
    unsigned mods = 0;
    int key = 0;
    char name[64] = "", x[16] = "";
    if (rt_stop_key_parse(spec, &mods, &key) != 1) {
        printf("FAIL: %s was not understood\n", spec);
        fails++;
        return;
    }
    if (mods != want_mods || key != want_key || !rt_stop_key_name(mods, key, name, sizeof name) ||
        strcmp(name, want_name) || !rt_stop_key_xname(key, x, sizeof x) || strcmp(x, want_x)) {
        printf("FAIL: %s: mods %u (want %u) key %d (want %d) name %s (want %s) x11 %s (want %s)\n", spec, mods,
               want_mods, key, want_key, name, want_name, x, want_x);
        fails++;
    }
}

int main(void) {
    unsigned mods = 99;
    int key = 99;
    parses(RT_STOP_DEFAULT, RT_STOP_CTRL | RT_STOP_ALT, RT_STOP_KEY_END, "Ctrl+Alt+End", "End");
    parses("ctrl+alt+home", RT_STOP_CTRL | RT_STOP_ALT, RT_STOP_KEY_HOME, "Ctrl+Alt+Home", "Home");
    parses("CTRL+ALT+F12", RT_STOP_CTRL | RT_STOP_ALT, RT_STOP_KEY_F12, "Ctrl+Alt+F12", "F12");
    parses("alt+shift+p", RT_STOP_ALT | RT_STOP_SHIFT, RT_STOP_KEY_A + 15, "Alt+Shift+P", "p");
    parses("super+f1", RT_STOP_SUPER, RT_STOP_KEY_F1, "Super+F1", "F1");
    parses("meta+f9", RT_STOP_SUPER, RT_STOP_KEY_F1 + 8, "Super+F9", "F9");
    parses("ctrl+alt+pause", RT_STOP_CTRL | RT_STOP_ALT, RT_STOP_KEY_PAUSE, "Ctrl+Alt+Pause", "Pause");
    parses("alt+0", RT_STOP_ALT, RT_STOP_KEY_0, "Alt+0", "0");
    parses("control+esc", RT_STOP_CTRL, RT_STOP_KEY_ESCAPE, "Ctrl+Esc", "Escape");
    parses("alt+del", RT_STOP_ALT, RT_STOP_KEY_DELETE, "Alt+Delete", "Delete");
    parses("ctrl+alt+insert", RT_STOP_CTRL | RT_STOP_ALT, RT_STOP_KEY_INSERT, "Ctrl+Alt+Insert", "Insert");
    parses("ctrl+alt+end ", RT_STOP_CTRL | RT_STOP_ALT, RT_STOP_KEY_END, "Ctrl+Alt+End", "End"); /* blanks at the end */
    parses("ctrl+alt+ctrl+end", RT_STOP_CTRL | RT_STOP_ALT, RT_STOP_KEY_END, "Ctrl+Alt+End", "End"); /* twice is once */

    CHECK(rt_stop_key_parse("off", &mods, &key) == 0 && key == RT_STOP_KEY_NONE, "\"off\" is not the no-key answer");
    CHECK(rt_stop_key_parse("NONE", &mods, &key) == 0, "\"NONE\" is not the no-key answer");
    CHECK(rt_stop_key_parse("", &mods, &key) == -1, "an empty spec was accepted");
    CHECK(rt_stop_key_parse("ctrl+alt", &mods, &key) == -1, "a spec with no key was accepted");
    CHECK(rt_stop_key_parse("ctrl+alt+end+home", &mods, &key) == -1, "two keys were accepted");
    CHECK(rt_stop_key_parse("shift+end", &mods, &key) == -1, "Shift alone was accepted");
    CHECK(rt_stop_key_parse("end", &mods, &key) == -1, "a bare key was accepted");
    CHECK(rt_stop_key_parse("ctrl+alt+f13", &mods, &key) == -1, "F13 was accepted");
    CHECK(rt_stop_key_parse("ctrl+alt+f0", &mods, &key) == -1, "F0 was accepted");
    CHECK(rt_stop_key_parse("ctrl+alt+banana", &mods, &key) == -1, "an unknown key was accepted");
    CHECK(rt_stop_key_parse("ctrl++end", &mods, &key) == -1, "an empty modifier was accepted");
    CHECK(rt_stop_key_parse("ctrl+alt+15", &mods, &key) == -1, "a two-digit key name was accepted");
    CHECK(rt_stop_key_parse("ctrl+alt+aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
                            &mods, &key) == -1, "an over-long spec was accepted");
    CHECK(rt_stop_key_parse(NULL, &mods, &key) == -1, "NULL was accepted");

    char name[8];
    CHECK(!rt_stop_key_name(RT_STOP_SHIFT, RT_STOP_KEY_END, name, sizeof name), "Shift alone got a name");
    CHECK(!rt_stop_key_name(0, RT_STOP_KEY_END, name, sizeof name), "no modifier got a name");
    CHECK(!rt_stop_key_name(RT_STOP_ALT, 999, name, sizeof name), "an unknown key got a name");
    CHECK(!rt_stop_key_name(RT_STOP_ALT | 16, RT_STOP_KEY_END, name, sizeof name), "an unknown modifier got a name");
    CHECK(!rt_stop_key_xname(999, name, sizeof name), "an unknown key got an X11 name");

    printf(fails ? "%d check(s) failed\n" : "stopkey: all checks passed\n", fails);
    return fails != 0;
}
