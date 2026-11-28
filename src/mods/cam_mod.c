/* The over the shoulder camera mod, staged next to sh3.exe. See cam_mod.h.
 *
 * The mod is somebody else's: a d3d8.dll wrapper (Lin Min's, per its readme) that the retail sh3.exe loads, and
 * the only file it needs beside the game. What this file owns is the bookkeeping that makes the Options row
 * reversible: what it copied is listed in camera-mod.staged, and anything it found in the way is moved to
 * <name>.sh3-pc-backup first, so a Steam006 fix's d3d8.dll comes back untouched when the row is turned off.
 */
#include "cam_mod.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>  /* FindFirstFileA: what the launcher opens is a Windows folder */
#include <direct.h>
#define CAM_MKDIR(p) _mkdir(p)
#else
#include <dirent.h>
#include <sys/types.h>
#define CAM_MKDIR(p) mkdir((p), 0777)
#endif

/* rt_core.c's log. Declared here rather than through rt.h: that header's WINAPI macro collides with windows.h. */
void rt_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#define CAM_SRC "mods/camera-mod"         /* where the player unpacks the mod's .rar */
#define CAM_MANIFEST "camera-mod.staged"  /* what the launcher copied, one name per line, in the game folder */
#define CAM_BACKUP ".sh3-pc-backup"       /* what a copied file replaced, beside it */
#define CAM_MAX 64                        /* files in one mod release: the .rar holds a dll and a readme */
#define CAM_NAME 256

static int is_file(const char *p) {
    struct stat st;
    return stat(p, &st) == 0 && (st.st_mode & S_IFMT) == S_IFREG;
}

static int copy_file(const char *src, const char *dst) {
    FILE *in = fopen(src, "rb"), *out = in ? fopen(dst, "wb") : NULL;
    if (!out) {
        if (in) fclose(in);
        return 0;
    }
    char buf[16384];
    size_t n;
    int ok = 1;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0)
        if (fwrite(buf, 1, n, out) != n) {
            ok = 0;
            break;
        }
    if (ferror(in)) ok = 0;
    fclose(in);
    if (fclose(out)) ok = 0;
    if (!ok) remove(dst);
    return ok;
}

/* The mod's own files: what the player unpacked, directly inside mods/camera-mod/ (a folder in there is not a
 * file the game would load, so it is left where it is). */
static int listing(const char *game, char names[][CAM_NAME]) {
    char dir[700];
    snprintf(dir, sizeof dir, "%s/%s", game, CAM_SRC);
    int n = 0;
#ifdef _WIN32
    char pattern[720];
    snprintf(pattern, sizeof pattern, "%s/*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.') continue;
        if (strchr(fd.cFileName, '/') || strchr(fd.cFileName, '\\')) continue;
        snprintf(names[n++], CAM_NAME, "%s", fd.cFileName);
    } while (n < CAM_MAX && FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(dir);
    if (!d) return 0;
    struct dirent *e;
    while (n < CAM_MAX && (e = readdir(d))) {
        if (e->d_name[0] == '.' || strchr(e->d_name, '/') || strchr(e->d_name, '\\')) continue;
        char path[700];
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        if (!is_file(path)) continue;
        snprintf(names[n++], CAM_NAME, "%s", e->d_name);
    }
    closedir(d);
#endif
    return n;
}

int cam_mod_have(const char *game) {
    static char names[CAM_MAX][CAM_NAME];
    return game && *game && listing(game, names) > 0;
}

int cam_mod_staged(const char *game) {
    char m[700];
    if (!game || !*game) return 0;
    snprintf(m, sizeof m, "%s/%s", game, CAM_MANIFEST);
    return is_file(m);
}

/* Off: everything the manifest names goes, and whatever was there before it came back. */
static int unstage(const char *game, char *note, size_t nn) {
    char m[700], line[CAM_NAME], dst[700], bak[700];
    snprintf(m, sizeof m, "%s/%s", game, CAM_MANIFEST);
    FILE *f = fopen(m, "r");
    if (!f) return 1;  /* nothing staged: already what was asked for */
    int restored = 0;
    while (fgets(line, sizeof line, f)) {
        size_t l = strlen(line);
        while (l && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = 0;
        if (!l || strchr(line, '/') || strchr(line, '\\')) continue;
        snprintf(dst, sizeof dst, "%s/%s", game, line);
        snprintf(bak, sizeof bak, "%s/%s%s", game, line, CAM_BACKUP);
        if (is_file(bak)) {
            remove(dst);
            if (rename(bak, dst)) {
                snprintf(note, nn, "Could not put the game's own %s back", line);
                fclose(f);
                return 0;
            }
            restored++;
        } else
            remove(dst);
    }
    fclose(f);
    remove(m);
    rt_log("camera mod: off, %d of the game's own file(s) back", restored);
    return 1;
}

int cam_mod_set(const char *game, int on, char *note, size_t nn) {
    if (note && nn) note[0] = 0;
    if (!game || !*game) {
        if (note && nn) snprintf(note, nn, "There is no game folder yet");
        return 0;
    }
    if (!on) return unstage(game, note, nn);

    if (cam_mod_staged(game)) return 1;  /* already beside sh3.exe */
    static char names[CAM_MAX][CAM_NAME];
    int n = listing(game, names);
    if (!n) {
        /* Make the folder so the player knows where it goes, then say so. */
        char mods[700], dir[700];
        snprintf(mods, sizeof mods, "%s/mods", game);
        snprintf(dir, sizeof dir, "%s/%s", game, CAM_SRC);
        CAM_MKDIR(mods);
        CAM_MKDIR(dir);
        if (note && nn) snprintf(note, nn, "Unpack the camera mod into mods/camera-mod/");
        rt_log("camera mod: mods/camera-mod/ is empty - download ZealotTormunds' camera mod from "
               "https://github.com/zealottormunds/sh3cammod/releases and unpack it there");
        return 0;
    }

    char m[700], src[700], dst[700], bak[700];
    snprintf(m, sizeof m, "%s/%s", game, CAM_MANIFEST);
    FILE *man = fopen(m, "w");
    if (!man) {
        if (note && nn) snprintf(note, nn, "The game folder cannot be written to");
        return 0;
    }
    for (int i = 0; i < n; i++) {
        snprintf(src, sizeof src, "%s/%s/%s", game, CAM_SRC, names[i]);
        snprintf(dst, sizeof dst, "%s/%s", game, names[i]);
        snprintf(bak, sizeof bak, "%s/%s%s", game, names[i], CAM_BACKUP);
        if (is_file(dst) && !is_file(bak) && rename(dst, bak)) {
            snprintf(note, nn, "Could not move the game's own %s aside", names[i]);
            fclose(man);
            return 0;
        }
        if (!copy_file(src, dst)) {
            snprintf(note, nn, "Could not copy %s beside sh3.exe", names[i]);
            fclose(man);
            return 0;
        }
        fprintf(man, "%s\n", names[i]);
        rt_log("camera mod: staged %s", names[i]);
    }
    if (fclose(man)) {
        if (note && nn) snprintf(note, nn, "The game folder cannot be written to");
        return 0;
    }
    rt_log("camera mod: on, %d file(s) beside sh3.exe - F2 turns it off in game", n);
    return 1;
}
