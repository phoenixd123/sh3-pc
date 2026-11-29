/* Steam006's PC Fix and a texture pack, staged into the game folder. See gfx_mod.h.
 *
 * Both are somebody else's: the fix is the d3d8.dll wrapper that gives the retail sh3.exe widescreen, the FOV and
 * shadow fixes and its .ini, and a texture pack is a set of the .arc files the game reads from data/. What this
 * file owns is the bookkeeping that makes the Options row reversible: every relative path it copied is listed in
 * graphics-mod.staged, and anything it found in the way is moved to <name>.sh3-pc-backup first, so the game's own
 * files come back untouched when the row is turned off.
 *
 * The fix and the camera mod are both a d3d8.dll: staging both would leave one of them in the other's backup, so
 * this row refuses while camera-mod.staged is there, and the launcher refuses the camera row the other way round.
 */
#include "gfx_mod.h"
#include "cam_mod.h" /* cam_mod_staged: the two d3d8.dll wrappers cannot both be beside sh3.exe */
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>  /* FindFirstFileA: what the launcher opens is a Windows folder */
#include <direct.h>
#define GFX_MKDIR(p) _mkdir(p)
#else
#include <dirent.h>
#include <sys/types.h>
#define GFX_MKDIR(p) mkdir((p), 0777)
#endif

/* rt_core.c's log. Declared here rather than through rt.h: that header's WINAPI macro collides with windows.h. */
void rt_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#define GFX_FIX_SRC "mods/pc-fix"          /* Steam006's PC Fix, unpacked by the player */
#define GFX_TEX_SRC "mods/texture-pack"    /* the texture pack, with its data/ tree */
#define GFX_MANIFEST "graphics-mod.staged" /* what the launcher copied, one relative path per line */
#define GFX_BACKUP ".sh3-pc-backup"        /* what a copied file replaced, beside it */
#define GFX_MAX 256                        /* files in one fix release and one texture pack */
#define GFX_PATH 512

static int is_file(const char *p) {
    struct stat st;
    return stat(p, &st) == 0 && (st.st_mode & S_IFMT) == S_IFREG;
}

#ifndef _WIN32
static int is_dir(const char *p) {
    struct stat st;
    return stat(p, &st) == 0 && (st.st_mode & S_IFMT) == S_IFDIR;
}
#endif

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

/* Every folder along a path, so data/ can be made for a pack on a game folder that somehow lacks it. */
static void make_dirs(const char *path) {
    char tmp[900];
    snprintf(tmp, sizeof tmp, "%s", path);
    for (char *p = tmp + 1; *p; p++)
        if (*p == '/' || *p == '\\') {
            char c = *p;
            *p = 0;
            GFX_MKDIR(tmp);
            *p = c;
        }
    GFX_MKDIR(tmp);
}

static int ends_arc(const char *n) {
    size_t l = strlen(n);
    return l > 4 && !strcasecmp(n + l - 4, ".arc");
}

/* One file of a pack or a fix: `rel` is where it sits in the download, `out` where it goes in the game folder.
 * A pack that is unpacked flat - a folder of .arc files rather than a data/ tree - goes where the game reads it. */
static void add_path(char from[][GFX_PATH], char out[][GFX_PATH], int *n, const char *rel, int tex) {
    if (*n >= GFX_MAX) return;
    snprintf(from[*n], GFX_PATH, "%s", rel);
    if (tex && !strchr(rel, '/') && ends_arc(rel))
        snprintf(out[*n], GFX_PATH, "data/%s", rel);
    else
        snprintf(out[*n], GFX_PATH, "%s", rel);
    (*n)++;
}

static void walk(const char *base, const char *rel, char from[][GFX_PATH], char out[][GFX_PATH], int *n, int tex) {
    char dir[900];
    if (*rel) snprintf(dir, sizeof dir, "%s/%s", base, rel);
    else snprintf(dir, sizeof dir, "%s", base);
#ifdef _WIN32
    char pattern[920];
    snprintf(pattern, sizeof pattern, "%s/*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.cFileName[0] == '.') continue;
        char child[GFX_PATH];
        if (*rel) snprintf(child, sizeof child, "%s/%s", rel, fd.cFileName);
        else snprintf(child, sizeof child, "%s", fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) walk(base, child, from, out, n, tex);
        else add_path(from, out, n, child, tex);
    } while (*n < GFX_MAX && FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while (*n < GFX_MAX && (e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char child[GFX_PATH], path[900];
        if (*rel) snprintf(child, sizeof child, "%s/%s", rel, e->d_name);
        else snprintf(child, sizeof child, "%s", e->d_name);
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        if (is_dir(path)) walk(base, child, from, out, n, tex);
        else add_path(from, out, n, child, tex);
    }
    closedir(d);
#endif
}

static int collect(const char *game, const char *src, char from[][GFX_PATH], char out[][GFX_PATH], int tex) {
    char base[700];
    snprintf(base, sizeof base, "%s/%s", game, src);
    int n = 0;
    walk(base, "", from, out, &n, tex);
    return n;
}

int gfx_mod_have(const char *game) {
    static char from[GFX_MAX][GFX_PATH], to[GFX_MAX][GFX_PATH];
    return game && *game &&
           (collect(game, GFX_FIX_SRC, from, to, 0) + collect(game, GFX_TEX_SRC, from, to, 1)) > 0;
}

int gfx_mod_staged(const char *game) {
    char m[700];
    if (!game || !*game) return 0;
    snprintf(m, sizeof m, "%s/%s", game, GFX_MANIFEST);
    return is_file(m);
}

/* Off: everything the manifest names goes, and whatever was there before it came back. */
static int unstage(const char *game, char *note, size_t nn) {
    char m[700], line[GFX_PATH], dst[900], bak[900];
    snprintf(m, sizeof m, "%s/%s", game, GFX_MANIFEST);
    FILE *f = fopen(m, "r");
    if (!f) return 1;  /* nothing staged: already what was asked for */
    int restored = 0;
    while (fgets(line, sizeof line, f)) {
        size_t l = strlen(line);
        while (l && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = 0;
        /* Only paths it wrote itself: nothing absolute, nothing climbing out of the game folder. */
        if (!l || line[0] == '/' || strstr(line, "..")) continue;
        snprintf(dst, sizeof dst, "%s/%s", game, line);
        snprintf(bak, sizeof bak, "%s/%s%s", game, line, GFX_BACKUP);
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
    rt_log("graphics mod: off, %d of the game's own file(s) back", restored);
    return 1;
}

/* The files of one source, copied in and listed. The game's own copy of anything in the way is moved aside once,
 * so staging twice does not turn the fix into its own backup. */
static int stage_list(const char *game, FILE *man, const char *src, char rels[][GFX_PATH],
                      char names[][GFX_PATH], int n, char *note, size_t nn) {
    char from[900], dst[900], bak[900], parent[900];
    for (int i = 0; i < n; i++) {
        snprintf(from, sizeof from, "%s/%s/%s", game, src, rels[i]);
        snprintf(dst, sizeof dst, "%s/%s", game, names[i]);
        snprintf(parent, sizeof parent, "%s", dst);
        char *slash = strrchr(parent, '/');
        if (slash) {
            *slash = 0;
            make_dirs(parent);
        }
        snprintf(bak, sizeof bak, "%s%s", dst, GFX_BACKUP);
        if (is_file(dst) && !is_file(bak) && rename(dst, bak)) {
            snprintf(note, nn, "Could not move the game's own %s aside", names[i]);
            return 0;
        }
        if (!copy_file(from, dst)) {
            snprintf(note, nn, "Could not copy %s into the game folder", names[i]);
            return 0;
        }
        fprintf(man, "%s\n", names[i]);
        rt_log("graphics mod: staged %s", names[i]);
    }
    return 1;
}

int gfx_mod_set(const char *game, int on, char *note, size_t nn) {
    if (note && nn) note[0] = 0;
    if (!game || !*game) {
        if (note && nn) snprintf(note, nn, "There is no game folder yet");
        return 0;
    }
    if (!on) return unstage(game, note, nn);

    if (gfx_mod_staged(game)) return 1;  /* already in the game folder */
    if (cam_mod_staged(game)) {
        if (note && nn) snprintf(note, nn, "Turn Camera mod off first: both replace d3d8.dll");
        rt_log("graphics mod: not staged - the camera mod's d3d8.dll is already beside sh3.exe");
        return 0;
    }

    static char fix_from[GFX_MAX][GFX_PATH], fix[GFX_MAX][GFX_PATH];
    static char tex_from[GFX_MAX][GFX_PATH], tex[GFX_MAX][GFX_PATH];
    int nfix = collect(game, GFX_FIX_SRC, fix_from, fix, 0);
    int ntex = collect(game, GFX_TEX_SRC, tex_from, tex, 1);
    if (!nfix && !ntex) {
        /* Make the folders so the player knows where they go, then say so. */
        char mods[700], a[700], b[700];
        snprintf(mods, sizeof mods, "%s/mods", game);
        snprintf(a, sizeof a, "%s/%s", game, GFX_FIX_SRC);
        snprintf(b, sizeof b, "%s/%s", game, GFX_TEX_SRC);
        GFX_MKDIR(mods);
        GFX_MKDIR(a);
        GFX_MKDIR(b);
        if (note && nn)
            snprintf(note, nn, "Unpack the PC Fix into mods/pc-fix/ and a texture pack into mods/texture-pack/");
        rt_log("graphics mod: mods/pc-fix/ and mods/texture-pack/ are empty - Steam006's PC Fix is at "
               "https://community.pcgamingwiki.com/files/file/1331-silent-hill-3-pc-fix-by-steam006/ and a texture "
               "pack comes from wherever the player got it");
        return 0;
    }

    char m[700];
    snprintf(m, sizeof m, "%s/%s", game, GFX_MANIFEST);
    FILE *man = fopen(m, "w");
    if (!man) {
        if (note && nn) snprintf(note, nn, "The game folder cannot be written to");
        return 0;
    }
    if (!stage_list(game, man, GFX_FIX_SRC, fix_from, fix, nfix, note, nn) ||
        !stage_list(game, man, GFX_TEX_SRC, tex_from, tex, ntex, note, nn)) {
        fclose(man);
        /* Undo the half that made it, so the row never claims a folder it could not finish. */
        unstage(game, note, nn);
        rt_log("graphics mod: not staged - %s", note);
        return 0;
    }
    if (fclose(man)) {
        if (note && nn) snprintf(note, nn, "The game folder cannot be written to");
        return 0;
    }
    rt_log("graphics mod: on, %d file(s) in the game folder", nfix + ntex);
    return 1;
}
