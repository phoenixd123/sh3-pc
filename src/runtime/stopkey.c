/* stop_key= in sh3.ini: one parser for the Options row, the log and the Linux launcher's X11 grab (rt_core.c).
 * See stopkey.h for what a combination is. */
#include "stopkey.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* Case does not count: "Ctrl+Alt+End" and "ctrl+alt+end" are the same combination. */
static int ci_eq(const char *a, size_t n, const char *b) {
    size_t i = 0;
    for (; i < n && b[i]; i++)
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return 0;
    return i == n && !b[i];
}

static int key_from_name(const char *t, size_t n) {
    if (n == 1) {
        unsigned char c = (unsigned char)t[0];
        if (c >= 'a' && c <= 'z') return RT_STOP_KEY_A + (c - 'a');
        if (c >= 'A' && c <= 'Z') return RT_STOP_KEY_A + (c - 'A');
        if (c >= '0' && c <= '9') return RT_STOP_KEY_0 + (c - '0');
        return 0;
    }
    if (ci_eq(t, n, "end")) return RT_STOP_KEY_END;
    if (ci_eq(t, n, "home")) return RT_STOP_KEY_HOME;
    if (ci_eq(t, n, "insert")) return RT_STOP_KEY_INSERT;
    if (ci_eq(t, n, "delete") || ci_eq(t, n, "del")) return RT_STOP_KEY_DELETE;
    if (ci_eq(t, n, "pause")) return RT_STOP_KEY_PAUSE;
    if (ci_eq(t, n, "escape") || ci_eq(t, n, "esc")) return RT_STOP_KEY_ESCAPE;
    if ((t[0] == 'f' || t[0] == 'F') && n >= 2 && n <= 3) {
        int num = 0;
        for (size_t i = 1; i < n; i++) {
            if (t[i] < '0' || t[i] > '9') return 0;
            num = num * 10 + (t[i] - '0');
        }
        if (num >= 1 && num <= 12) return RT_STOP_KEY_F1 + (num - 1);
    }
    return 0;
}

int rt_stop_key_parse(const char *spec, unsigned *mods, int *key) {
    char buf[64];
    unsigned m = 0;
    int k = RT_STOP_KEY_NONE, have_key = 0;
    if (!spec) return -1;
    while (*spec == ' ' || *spec == '\t') spec++;
    size_t l = strlen(spec);
    while (l && (spec[l - 1] == ' ' || spec[l - 1] == '\t')) l--;
    if (!l || l >= sizeof buf) return -1;
    memcpy(buf, spec, l);
    buf[l] = 0;
    if (ci_eq(buf, l, "off") || ci_eq(buf, l, "none")) {
        if (mods) *mods = 0;
        if (key) *key = RT_STOP_KEY_NONE;
        return 0;
    }
    for (char *tok = buf;;) {
        char *plus = strchr(tok, '+');
        size_t n = plus ? (size_t)(plus - tok) : strlen(tok);
        if (!n) return -1;  /* "ctrl++end", "+end", "ctrl+" */
        if (ci_eq(tok, n, "ctrl") || ci_eq(tok, n, "control")) m |= RT_STOP_CTRL;
        else if (ci_eq(tok, n, "alt")) m |= RT_STOP_ALT;
        else if (ci_eq(tok, n, "shift")) m |= RT_STOP_SHIFT;
        else if (ci_eq(tok, n, "super") || ci_eq(tok, n, "meta") || ci_eq(tok, n, "win")) m |= RT_STOP_SUPER;
        else {
            int kk = key_from_name(tok, n);
            if (!kk || have_key) return -1;
            k = kk;
            have_key = 1;
        }
        if (!plus) break;
        tok = plus + 1;
    }
    if (!have_key || !(m & (RT_STOP_CTRL | RT_STOP_ALT | RT_STOP_SUPER))) return -1;
    if (mods) *mods = m;
    if (key) *key = k;
    return 1;
}

int rt_stop_key_name(unsigned mods, int key, char *out, size_t n) {
    static const char *const fkeys[12] = {"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12"};
    if (mods & ~(RT_STOP_CTRL | RT_STOP_ALT | RT_STOP_SHIFT | RT_STOP_SUPER)) return 0;
    if (!(mods & (RT_STOP_CTRL | RT_STOP_ALT | RT_STOP_SUPER))) return 0;
    char kb[2] = "", *kn = kb;
    const char *fixed = NULL;
    if (key >= RT_STOP_KEY_F1 && key <= RT_STOP_KEY_F12) fixed = fkeys[key - RT_STOP_KEY_F1];
    else if (key >= RT_STOP_KEY_A && key <= RT_STOP_KEY_Z) kb[0] = (char)('A' + key - RT_STOP_KEY_A);
    else if (key >= RT_STOP_KEY_0 && key <= RT_STOP_KEY_9) kb[0] = (char)('0' + key - RT_STOP_KEY_0);
    else if (key == RT_STOP_KEY_END) fixed = "End";
    else if (key == RT_STOP_KEY_HOME) fixed = "Home";
    else if (key == RT_STOP_KEY_INSERT) fixed = "Insert";
    else if (key == RT_STOP_KEY_DELETE) fixed = "Delete";
    else if (key == RT_STOP_KEY_PAUSE) fixed = "Pause";
    else if (key == RT_STOP_KEY_ESCAPE) fixed = "Esc";
    else return 0;
    if (fixed) kn = (char *)fixed;
    snprintf(out, n, "%s%s%s%s%s", mods & RT_STOP_CTRL ? "Ctrl+" : "", mods & RT_STOP_ALT ? "Alt+" : "",
             mods & RT_STOP_SHIFT ? "Shift+" : "", mods & RT_STOP_SUPER ? "Super+" : "", kn);
    return 1;
}

int rt_stop_key_xname(int key, char *out, size_t n) {
    static const char *const fkeys[12] = {"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12"};
    char kb[2] = "";
    const char *name = NULL;
    if (key >= RT_STOP_KEY_F1 && key <= RT_STOP_KEY_F12) name = fkeys[key - RT_STOP_KEY_F1];
    else if (key >= RT_STOP_KEY_A && key <= RT_STOP_KEY_Z) kb[0] = (char)('a' + key - RT_STOP_KEY_A), name = kb;
    else if (key >= RT_STOP_KEY_0 && key <= RT_STOP_KEY_9) kb[0] = (char)('0' + key - RT_STOP_KEY_0), name = kb;
    else if (key == RT_STOP_KEY_END) name = "End";
    else if (key == RT_STOP_KEY_HOME) name = "Home";
    else if (key == RT_STOP_KEY_INSERT) name = "Insert";
    else if (key == RT_STOP_KEY_DELETE) name = "Delete";
    else if (key == RT_STOP_KEY_PAUSE) name = "Pause";
    else if (key == RT_STOP_KEY_ESCAPE) name = "Escape";
    if (!name) return 0;
    snprintf(out, n, "%s", name);
    return 1;
}
