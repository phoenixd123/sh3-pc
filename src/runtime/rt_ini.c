/* sh3.ini, one key at a time: the last line that sets a key gets the new value, or one is appended, and every other
 * line - comments, the player's own keys, a nexus_key - is copied back as it was. Both the game (rt_set_resolution,
 * fullscreen_save in user32.c) and the launcher write their settings this way. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void rt_log(const char *fmt, ...); /* rt_core.c */
int rt_config_dir(char *out, size_t n); /* rt_core.c */

/* Where sh3.ini is: "sh3.ini" in the game folder, or RecompLauncher's data folder ({data}/sh3.ini, given as
 * RECOMPLAUNCHER_DATA) when the launcher runs us. RecompLauncher keeps a game's settings in {data} and never
 * writes into the player's own copy. On Android the port's own folder (.../files/recompdata, rt_config_dir) holds
 * it: the launcher saves options before a game folder is chosen and the process then moves into the game folder,
 * so a relative sh3.ini would lose those options and put the settings in the game copy. */
const char *rt_ini_path(void) {
    static char path[1024];
    const char *data = getenv("RECOMPLAUNCHER_DATA");
    if (!data || !*data) {
#ifdef __ANDROID__
        char dir[900];
        if (rt_config_dir(dir, sizeof dir)) {
            snprintf(path, sizeof path, "%s/sh3.ini", dir);
            return path;
        }
#endif
        return "sh3.ini";
    }
    snprintf(path, sizeof path, "%s/sh3.ini", data);
    return path;
}

/* An uncommented "key = value" line: spaces around the key and the '=' are optional, as in the game's own
 * sscanf(" key = ") parsers. */
static int sets_key(const char *line, const char *key) {
    while (*line == ' ' || *line == '\t') line++;
    size_t n = strlen(key);
    if (strncmp(line, key, n)) return 0;
    line += n;
    while (*line == ' ' || *line == '\t') line++;
    return *line == '=';
}

void rt_ini_set(const char *key, const char *val) {
    char *lines[512], line[288], set[288];
    int n = 0, last = -1;
    const char *ini = rt_ini_path();
    FILE *f = fopen(ini, "r");
    while (f && n < 512 && fgets(line, sizeof line, f)) lines[n++] = strdup(line);
    if (f) fclose(f);
    for (int i = 0; i < n; i++)
        if (sets_key(lines[i], key)) last = i;
    snprintf(set, sizeof set, "%s=%s\n", key, val);
    if (last >= 0) { free(lines[last]); lines[last] = strdup(set); }
    else if (n && lines[n - 1][strlen(lines[n - 1]) - 1] != '\n') {
        /* A last line with no newline would take the new key onto itself; keep that line, then add one. */
        size_t len = strlen(lines[n - 1]), add = strlen(set);
        char *joined = n < 512 ? malloc(len + add + 2) : NULL;
        if (joined) {
            snprintf(joined, len + add + 2, "%s\n%s", lines[n - 1], set);
            free(lines[n - 1]);
            lines[n - 1] = joined;
        }
    } else if (n < 512) lines[n++] = strdup(set);
    if (!(f = fopen(ini, "w"))) {
        for (int i = 0; i < n; i++) free(lines[i]);
        rt_log("sh3.ini: can't write %s", key);
        return;
    }
    for (int i = 0; i < n; i++) { fputs(lines[i], f); free(lines[i]); }
    fclose(f);
}

/* The value of key= in sh3.ini, the last line that sets it: the blanks around it and a ; comment after it
 * are dropped. 1 when the key is there; val[0] is empty when it is not. Comment lines are not keys. */
int rt_ini_get(const char *key, char *val, size_t n) {
    FILE *f = fopen(rt_ini_path(), "r");
    char line[288];
    int found = 0;
    if (n) val[0] = 0;
    while (f && fgets(line, sizeof line, f)) {
        const char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == ';') continue;
        if (!sets_key(p, key)) continue;
        while (*p && *p != '=') p++;
        if (!*p) continue;
        p++;
        while (*p == ' ' || *p == '\t') p++;
        const char *e = p + strcspn(p, ";");
        while (e > p && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) e--;
        size_t l = (size_t)(e - p);
        if (n) {
            if (l >= n) l = n - 1;
            memcpy(val, p, l);
            val[l] = 0;
        }
        found = 1;
    }
    if (f) fclose(f);
    return found;
}
