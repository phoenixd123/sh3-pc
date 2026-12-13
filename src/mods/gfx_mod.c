/* Steam006's PC Fix and a texture pack, staged into the game folder. See gfx_mod.h.
 *
 * Both are somebody else's: the fix is the d3d8.dll wrapper that gives the retail sh3.exe widescreen, the FOV and
 * shadow fixes and its .ini, and a texture pack is a set of the .arc files the game reads from data/. What this
 * file owns is the bookkeeping that makes the Options row reversible: every relative path it copied is listed in
 * graphics-mod.staged, and anything it found in the way is moved to <name>.sh3-pc-backup first, so the game's own
 * files come back untouched when the row is turned off. It also unpacks the two downloads into the folders it
 * stages from, and reads them back for the row, so the player never has to work out which folder a .zip belongs in.
 *
 * The fix and the camera mod are both a d3d8.dll: staging both would leave one of them in the other's backup, so
 * this row refuses while camera-mod.staged is there, and the launcher refuses the camera row the other way round.
 */
#include "gfx_mod.h"
#include "cam_mod.h" /* cam_mod_staged: the two d3d8.dll wrappers cannot both be beside sh3.exe */
#include "miniz.h"   /* reading the download itself: a zip, never a .7z or a .rar */
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h> /* FindFirstFileA: what the launcher opens is a Windows folder */
#include <direct.h>
#define GFX_MKDIR(p) _mkdir(p)
#else
#define GFX_MKDIR(p) mkdir((p), 0777)
#endif
#include <dirent.h>
#include <unistd.h>  /* unlink, rmdir */
#include <sys/types.h>

/* rt_core.c's log. Declared here rather than through rt.h: that header's WINAPI macro collides with windows.h. */
void rt_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#define GFX_FIX_SRC "mods/pc-fix"          /* Steam006's PC Fix, unpacked by the player or by gfx_mod_import */
#define GFX_TEX_SRC "mods/texture-pack"    /* the texture pack, with its data/ tree */
#define GFX_MANIFEST "graphics-mod.staged" /* what the launcher copied, one relative path per line */
#define GFX_BACKUP ".sh3-pc-backup"        /* what a copied file replaced, beside it */
#define GFX_MAX 256                        /* files in one fix release and one texture pack */
#define GFX_PATH 512

static int is_file(const char *p) {
    struct stat st;
    return stat(p, &st) == 0 && (st.st_mode & S_IFMT) == S_IFREG;
}

static int is_dir(const char *p) {
    struct stat st;
    return stat(p, &st) == 0 && (st.st_mode & S_IFMT) == S_IFDIR;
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

/* A folder and everything under it: dropping a newer download replaces the old one's files rather than adding to
 * them, which would stage two texture packs at once. */
static void rm_tree(const char *path) {
    struct stat st;
    if (!path || !*path || stat(path, &st)) return;
    if ((st.st_mode & S_IFMT) != S_IFDIR) {
        remove(path);
        return;
    }
    DIR *d = opendir(path);
    if (d) {
        struct dirent *e;
        while ((e = readdir(d))) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            char child[900];
            snprintf(child, sizeof child, "%s/%s", path, e->d_name);
            rm_tree(child);
        }
        closedir(d);
    }
    rmdir(path);
}

static int ends_arc(const char *n) {
    size_t l = strlen(n);
    return l > 4 && !strcasecmp(n + l - 4, ".arc");
}

static const char *base_of(const char *p) {
    const char *b = p;
    for (const char *s = p; *s; s++)
        if (*s == '/' || *s == '\\') b = s + 1;
    return b;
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

void gfx_mod_find(const char *game, GfxFound *f) {
    static char ff[GFX_MAX][GFX_PATH], fo[GFX_MAX][GFX_PATH];
    static char tf[GFX_MAX][GFX_PATH], to[GFX_MAX][GFX_PATH];
    if (f) memset(f, 0, sizeof *f);
    if (!game || !*game || !f) return;
    int nfix = collect(game, GFX_FIX_SRC, ff, fo, 0);
    int ntex = collect(game, GFX_TEX_SRC, tf, to, 1);
    /* When the row is on, the game's own .arc is beside the pack's as <name>.sh3-pc-backup; when it is off, it is
     * the file itself. Either way that backup is the only proof the game had a file of that name. */
    int staged = gfx_mod_staged(game);
    for (int i = 0; i < nfix; i++) {
        f->fix_files++;
        if (!strcasecmp(base_of(fo[i]), "d3d8.dll")) f->fix_dll = 1;
    }
    for (int i = 0; i < ntex; i++) {
        f->tex_files++;
        if (!ends_arc(to[i])) continue;
        f->tex_arcs++;
        char own[900], bak[900];
        snprintf(own, sizeof own, "%s/%s", game, to[i]);
        snprintf(bak, sizeof bak, "%s/%s%s", game, to[i], GFX_BACKUP);
        if (staged ? !is_file(bak) : !is_file(own)) f->tex_new++;
    }
}

int gfx_mod_status(const char *game, char *out, size_t n) {
    GfxFound f;
    char a[96] = "", b[96] = "";
    if (!out || !n) return 0;
    gfx_mod_find(game, &f);
    if (!f.fix_files && !f.tex_files) {
        snprintf(out, n, "nothing in mods/");
        return 0;
    }
    if (f.fix_files) {
        if (f.fix_dll) snprintf(a, sizeof a, "PC Fix");
        else snprintf(a, sizeof a, "PC Fix (no d3d8.dll)");
    }
    if (f.tex_arcs) snprintf(b, sizeof b, "%d texture%s", f.tex_arcs, f.tex_arcs == 1 ? "" : "s");
    else if (f.tex_files) snprintf(b, sizeof b, "%d file%s", f.tex_files, f.tex_files == 1 ? "" : "s");
    if (a[0] && b[0]) snprintf(out, n, "%s + %s", a, b);
    else snprintf(out, n, "%s%s", a, b);
    if (f.tex_arcs && f.tex_new) {
        size_t l = strlen(out);
        snprintf(out + l, n > l ? n - l : 0, " (%d not in data/)", f.tex_new);
    }
    return f.tex_new;
}

/* ---- unpacking one of the downloads ---------------------------------------------------------------- */

static int ext_is(const char *path, const char *ext) {
    size_t n = strlen(path), m = strlen(ext);
    return n > m && path[n - m - 1] == '.' && !strcasecmp(path + n - m, ext);
}

/* A zip's own name, with the separators the game folder uses and nothing that could climb out of it. */
static int clean_name(const char *in, char *out, size_t n) {
    if (!in || !*in || n < 2) return 0;
    size_t k = 0;
    for (const char *s = in; *s && k + 1 < n; s++) {
        char c = *s == '\\' ? '/' : *s;
        if (c == ':' || c == 0) return 0;
        out[k++] = c;
    }
    out[k] = 0;
    if (!k || out[0] == '/' || strstr(out, "..")) return 0;
    return 1;
}

/* What a Mac zip leaves beside the files the player wants, and the thumbnails Windows adds to a folder. */
static int junk_name(const char *rel) {
    if (!strncmp(rel, "__MACOSX/", 9)) return 1;
    const char *b = base_of(rel);
    if (b[0] == '.') return 1;
    return !strcasecmp(b, "Thumbs.db") || !strcasecmp(b, "desktop.ini");
}

/* The single folder an archive wraps everything in ("PC_Fix_2.9/", "SH3 HD/"), or "" when there is none. A
 * folder of the game's own paths is not a wrapper: data/ and files/ are what the pack means. */
static size_t wrapper_len(mz_zip_archive *z, int n, char *wrap, size_t wn) {
    int have = 0;
    for (int i = 0; i < n; i++) {
        mz_zip_archive_file_stat st;
        char name[GFX_PATH];
        if (!mz_zip_reader_file_stat(z, i, &st) || mz_zip_reader_is_file_a_directory(z, i)) continue;
        if (!clean_name(st.m_filename, name, sizeof name) || junk_name(name)) continue;
        const char *slash = strchr(name, '/');
        if (!slash) {
            wrap[0] = 0;
            return 0;
        }
        size_t l = (size_t)(slash - name);
        if (!have) {
            if (l >= wn) {
                wrap[0] = 0;
                return 0;
            }
            memcpy(wrap, name, l);
            wrap[l] = 0;
            have = 1;
        } else if (strlen(wrap) != l || strncasecmp(wrap, name, l)) {
            wrap[0] = 0;
            return 0;
        }
    }
    if (!have || !strcasecmp(wrap, "data") || !strcasecmp(wrap, "files")) {
        wrap[0] = 0;
        return 0;
    }
    return strlen(wrap);
}

int gfx_mod_import(const char *game, const char *zip, char *what, size_t wn, char *err, size_t en) {
    if (what && wn) what[0] = 0;
    if (err && en) err[0] = 0;
    if (!zip || !*zip) return GFX_IMPORT_NOT;
    /* A .7z or a .rar cannot be read by the launcher's zip reader: say so in one sentence, the way the camera
     * mod's own release arrives, rather than opening it as a zip and failing with something about a header. */
    if (ext_is(zip, "7z") || ext_is(zip, "rar")) {
        if (err && en) snprintf(err, en, "A .7z or .rar cannot be opened here: unpack it with 7-Zip, then drop the .zip");
        return GFX_IMPORT_REFUSED;
    }
    if (!ext_is(zip, "zip")) return GFX_IMPORT_NOT;

    mz_zip_archive z;
    memset(&z, 0, sizeof z);
    if (!mz_zip_reader_init_file(&z, zip, 0)) {
        if (err && en) snprintf(err, en, "That archive cannot be read: %s", base_of(zip));
        return GFX_IMPORT_REFUSED;
    }
    int n = (int)mz_zip_reader_get_num_files(&z);
    char wrap[260];
    size_t wl = wrapper_len(&z, n, wrap, sizeof wrap);

    /* What the archive is: the fix's d3d8.dll or .ini, or .arc files, and never a game or an HD pack for
     * mods/ - those go to their own rows. */
    int dll = 0, fixini = 0, arcs = 0, gameexe = 0, portmod = 0, files = 0;
    for (int i = 0; i < n; i++) {
        mz_zip_archive_file_stat st;
        char name[GFX_PATH];
        if (!mz_zip_reader_file_stat(&z, i, &st) || mz_zip_reader_is_file_a_directory(&z, i)) continue;
        if (!clean_name(st.m_filename, name, sizeof name) || junk_name(name)) continue;
        const char *rel = wl ? name + wl + 1 : name;
        if (!*rel) continue;
        files++;
        const char *b = base_of(rel);
        if (!strcasecmp(b, "d3d8.dll")) dll = 1;
        if (!strncasecmp(b, "silent_hill_3", 13)) fixini = 1;
        if (!strcasecmp(b, "sh3.exe")) gameexe = 1;
        if (!strchr(rel, '/') && !strcasecmp(rel, "mod.ini")) portmod = 1;
        if (!strncasecmp(rel, "files/", 6)) portmod = 1;
        if (ends_arc(rel)) arcs++;
    }
    if (!files) {
        mz_zip_reader_end(&z);
        if (err && en) snprintf(err, en, "That archive has no files in it: %s", base_of(zip));
        return GFX_IMPORT_REFUSED;
    }
    int kind = (gameexe || portmod) ? GFX_IMPORT_NOT : (dll || fixini) ? GFX_IMPORT_FIX : arcs ? GFX_IMPORT_TEX
                                                                                              : GFX_IMPORT_NOT;
    if (kind == GFX_IMPORT_NOT) {
        mz_zip_reader_end(&z);
        return GFX_IMPORT_NOT;
    }
    if (!game || !*game) {
        mz_zip_reader_end(&z);
        if (err && en) snprintf(err, en, "There is no game folder yet");
        return GFX_IMPORT_REFUSED;
    }

    const char *src = kind == GFX_IMPORT_FIX ? GFX_FIX_SRC : GFX_TEX_SRC;
    char dest[700];
    snprintf(dest, sizeof dest, "%s/%s", game, src);
    rm_tree(dest); /* a newer download replaces the one before it, rather than joining it */
    make_dirs(dest);

    int written = 0;
    for (int i = 0; i < n; i++) {
        mz_zip_archive_file_stat st;
        char name[GFX_PATH], dst[900], parent[900];
        if (!mz_zip_reader_file_stat(&z, i, &st) || mz_zip_reader_is_file_a_directory(&z, i)) continue;
        if (!clean_name(st.m_filename, name, sizeof name) || junk_name(name)) continue;
        const char *rel = wl ? name + wl + 1 : name;
        if (!*rel) continue;
        snprintf(dst, sizeof dst, "%s/%s", dest, rel);
        snprintf(parent, sizeof parent, "%s", dst);
        char *slash = strrchr(parent, '/');
        if (slash) {
            *slash = 0;
            make_dirs(parent);
        }
        if (!mz_zip_reader_extract_to_file(&z, i, dst, 0)) {
            rm_tree(dest);
            mz_zip_reader_end(&z);
            if (err && en) snprintf(err, en, "Could not unpack %s into mods/%s/", rel, kind == GFX_IMPORT_FIX ? "pc-fix" : "texture-pack");
            rt_log("graphics mod: could not unpack %s", rel);
            return GFX_IMPORT_REFUSED;
        }
        written++;
    }
    mz_zip_reader_end(&z);

    const char *where = kind == GFX_IMPORT_FIX ? "mods/pc-fix/" : "mods/texture-pack/";
    if (what && wn)
        snprintf(what, wn, "%s in %s (%d file%s)%s", kind == GFX_IMPORT_FIX ? "The PC Fix is" : "The texture pack is",
                 where, written, written == 1 ? "" : "s", gfx_mod_staged(game) ? " - turn the row off and on" : "");
    rt_log("graphics mod: imported %d file(s) into %s", written, where);
    return kind;
}

/* Off: everything the manifest names goes, and whatever was there before it came back. */
static int unstage(const char *game, char *note, size_t nn) {
    char m[700], line[GFX_PATH], dst[900], bak[900];
    snprintf(m, sizeof m, "%s/%s", game, GFX_MANIFEST);
    FILE *f = fopen(m, "r");
    if (!f) return 1; /* nothing staged: already what was asked for */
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

    if (gfx_mod_staged(game)) return 1; /* already in the game folder */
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
            snprintf(note, nn, "Drop the PC Fix or a texture pack .zip on the window, or unpack it into mods/pc-fix/ or mods/texture-pack/");
        rt_log("graphics mod: mods/pc-fix/ and mods/texture-pack/ are empty - Steam006's PC Fix is at "
               "https://community.pcgamingwiki.com/files/file/1331-silent-hill-3-pc-fix-by-steam006/ and a texture "
               "pack comes from wherever the player got it; either .zip can be dropped on the launcher window");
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
