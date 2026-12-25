/* Discord Rich Presence mod staging: tenus69's SH3RichPresence beside sh3.exe. See rpc_mod.h.
 *
 * The mod is somebody else's: an ASI plugin for the retail 32-bit sh3.exe, shipped with Ultimate ASI Loader
 * (dinput8.dll, which the game loads and which loads SH3RichPresence.asi) and the discord-rpc.dll it talks to
 * Discord with. What this file owns is the bookkeeping that makes the Options row reversible: what it copied is
 * listed in discord-rpc.staged, and anything it found in the way is moved to <name>.sh3-pc-backup first, so a
 * dinput8.dll another ASI mod put there comes back untouched when the row is turned off. It also unpacks the
 * mod's download into mods/discord-rpc/ when the player drops it on the launcher window.
 *
 * The game writes SH3RichPresence.log in the game folder while the mod runs; that log is the mod's own and is
 * neither listed nor removed. */
#include "rpc_mod.h"
#include "miniz.h" /* reading the dropped download: a zip, never a .7z or a .rar */
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h> /* FindFirstFileA: what the launcher opens is a Windows folder */
#include <direct.h>
#define RPC_MKDIR(p) _mkdir(p)
#else
#define RPC_MKDIR(p) mkdir((p), 0777)
#endif
#include <dirent.h>
#include <unistd.h> /* rmdir */
#include <sys/types.h>

/* rt_core.c's log. Declared here rather than through rt.h: that header's WINAPI macro collides with windows.h. */
void rt_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#define RPC_SRC "mods/discord-rpc"        /* where the player unpacks the mod, or rpc_mod_import puts it */
#define RPC_MANIFEST "discord-rpc.staged" /* what the launcher copied, one name per line, in the game folder */
#define RPC_BACKUP ".sh3-pc-backup"       /* what a copied file replaced, beside it */
#define RPC_ASI "SH3RichPresence.asi"     /* the mod itself */
#define RPC_LOADER "dinput8.dll"          /* Ultimate ASI Loader: what makes sh3.exe load the .asi */
#define RPC_MAX 64                        /* files in one mod release: an .asi, the loader, discord-rpc.dll, docs */
#define RPC_NAME 256
#define RPC_PATH 512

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

/* Every folder along a path, so mods/discord-rpc/ can be made one level at a time. */
static void make_dirs(const char *path) {
    char tmp[900];
    snprintf(tmp, sizeof tmp, "%s", path);
    for (char *p = tmp + 1; *p; p++)
        if (*p == '/' || *p == '\\') {
            char c = *p;
            *p = 0;
            RPC_MKDIR(tmp);
            *p = c;
        }
    RPC_MKDIR(tmp);
}

/* A folder and everything under it: dropping a newer download replaces the old one's files rather than adding
 * to them. */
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

static const char *base_of(const char *p) {
    const char *b = p;
    for (const char *s = p; *s; s++)
        if (*s == '/' || *s == '\\') b = s + 1;
    return b;
}

/* The mod's own files: what the player unpacked, directly inside mods/discord-rpc/ (the mod lives flat beside
 * sh3.exe, so a folder in there is left where it is). */
static int listing(const char *game, char names[][RPC_NAME]) {
    char dir[700];
    snprintf(dir, sizeof dir, "%s/%s", game, RPC_SRC);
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
        snprintf(names[n++], RPC_NAME, "%s", fd.cFileName);
    } while (n < RPC_MAX && FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(dir);
    if (!d) return 0;
    struct dirent *e;
    while (n < RPC_MAX && (e = readdir(d))) {
        if (e->d_name[0] == '.' || strchr(e->d_name, '/') || strchr(e->d_name, '\\')) continue;
        char path[700];
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        if (!is_file(path)) continue;
        snprintf(names[n++], RPC_NAME, "%s", e->d_name);
    }
    closedir(d);
#endif
    return n;
}

void rpc_mod_find(const char *game, RpcFound *f) {
    static char names[RPC_MAX][RPC_NAME];
    if (f) memset(f, 0, sizeof *f);
    if (!game || !*game || !f) return;
    int n = listing(game, names);
    f->files = n;
    for (int i = 0; i < n; i++) {
        if (!strcasecmp(names[i], RPC_ASI)) f->asi = 1;
        if (!strcasecmp(names[i], RPC_LOADER)) f->loader = 1;
    }
}

int rpc_mod_have(const char *game) {
    RpcFound f;
    rpc_mod_find(game, &f);
    return f.files > 0;
}

int rpc_mod_staged(const char *game) {
    char m[700];
    if (!game || !*game) return 0;
    snprintf(m, sizeof m, "%s/%s", game, RPC_MANIFEST);
    return is_file(m);
}

int rpc_mod_status(const char *game, char *out, size_t n) {
    RpcFound f;
    if (!out || !n) return 0;
    rpc_mod_find(game, &f);
    if (!f.files) {
        snprintf(out, n, "nothing in mods/");
        return 0;
    }
    if (f.asi && f.loader) snprintf(out, n, "%s + %s", RPC_ASI, RPC_LOADER);
    else if (f.asi) snprintf(out, n, "%s only", RPC_ASI);
    else if (f.loader) snprintf(out, n, "%s only", RPC_LOADER);
    else snprintf(out, n, "no %s", RPC_ASI);
    return f.asi && f.loader;
}

/* ---- unpacking the download ------------------------------------------------------------------------ */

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

/* The single folder an archive wraps everything in ("SH3RichPresence/", "SH3RichPresence-v1.0.0/"), or "" when
 * there is none, or when that folder is the mod's own source folder name (mods/ is not a wrapper). */
static size_t wrapper_len(mz_zip_archive *z, int n, char *wrap, size_t wn) {
    int have = 0;
    for (int i = 0; i < n; i++) {
        mz_zip_archive_file_stat st;
        char name[RPC_PATH];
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
    if (!have) {
        wrap[0] = 0;
        return 0;
    }
    return strlen(wrap);
}

int rpc_mod_import(const char *game, const char *zip, char *what, size_t wn, char *err, size_t en) {
    if (what && wn) what[0] = 0;
    if (err && en) err[0] = 0;
    if (!zip || !*zip || !ext_is(zip, "zip")) return RPC_IMPORT_NOT;

    mz_zip_archive z;
    memset(&z, 0, sizeof z);
    if (!mz_zip_reader_init_file(&z, zip, 0)) {
        if (err && en) snprintf(err, en, "That archive cannot be read: %s", base_of(zip));
        return RPC_IMPORT_REFUSED;
    }
    int n = (int)mz_zip_reader_get_num_files(&z);
    char wrap[260];
    size_t wl = wrapper_len(&z, n, wrap, sizeof wrap);

    /* What the archive is: a zip with SH3RichPresence.asi in it, wrapper or not. Anything else belongs to the
     * caller's other paths (the graphics importer, the mod installer, the game). */
    int asi = 0, files = 0;
    for (int i = 0; i < n; i++) {
        mz_zip_archive_file_stat st;
        char name[RPC_PATH];
        if (!mz_zip_reader_file_stat(&z, i, &st) || mz_zip_reader_is_file_a_directory(&z, i)) continue;
        if (!clean_name(st.m_filename, name, sizeof name) || junk_name(name)) continue;
        const char *rel = wl ? name + wl + 1 : name;
        if (!*rel) continue;
        files++;
        if (!strcasecmp(base_of(rel), RPC_ASI)) asi = 1;
    }
    if (!files) {
        mz_zip_reader_end(&z);
        if (err && en) snprintf(err, en, "That archive has no files in it: %s", base_of(zip));
        return RPC_IMPORT_REFUSED;
    }
    if (!asi) {
        mz_zip_reader_end(&z);
        return RPC_IMPORT_NOT;
    }
    if (!game || !*game) {
        mz_zip_reader_end(&z);
        if (err && en) snprintf(err, en, "There is no game folder yet");
        return RPC_IMPORT_REFUSED;
    }

    char dest[700];
    snprintf(dest, sizeof dest, "%s/%s", game, RPC_SRC);
    rm_tree(dest); /* a newer download replaces the one before it, rather than joining it */
    make_dirs(dest);

    int written = 0;
    for (int i = 0; i < n; i++) {
        mz_zip_archive_file_stat st;
        char name[RPC_PATH], dst[900], parent[900];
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
            if (err && en) snprintf(err, en, "Could not unpack %s into mods/discord-rpc/", rel);
            rt_log("discord rpc: could not unpack %s", rel);
            return RPC_IMPORT_REFUSED;
        }
        written++;
    }
    mz_zip_reader_end(&z);

    if (what && wn)
        snprintf(what, wn, "The Discord Rich Presence mod is in mods/discord-rpc/ (%d file%s)%s", written,
                 written == 1 ? "" : "s", rpc_mod_staged(game) ? " - turn the row off and on" : "");
    rt_log("discord rpc: imported %d file(s) into mods/discord-rpc/", written);
    return RPC_IMPORT_MOD;
}

/* ---- staging beside sh3.exe ------------------------------------------------------------------------ */

/* Off: everything the manifest names goes, and whatever was there before it came back. */
static int unstage(const char *game, char *note, size_t nn) {
    char m[700], line[RPC_NAME], dst[900], bak[900];
    snprintf(m, sizeof m, "%s/%s", game, RPC_MANIFEST);
    FILE *f = fopen(m, "r");
    if (!f) return 1; /* nothing staged: already what was asked for */
    int restored = 0;
    while (fgets(line, sizeof line, f)) {
        size_t l = strlen(line);
        while (l && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = 0;
        if (!l || strchr(line, '/') || strchr(line, '\\')) continue;
        snprintf(dst, sizeof dst, "%s/%s", game, line);
        snprintf(bak, sizeof bak, "%s/%s%s", game, line, RPC_BACKUP);
        if (is_file(bak)) {
            remove(dst);
            if (rename(bak, dst)) {
                if (note && nn) snprintf(note, nn, "Could not put the game's own %s back", line);
                fclose(f);
                return 0;
            }
            restored++;
        } else
            remove(dst);
    }
    fclose(f);
    remove(m);
    rt_log("discord rpc: off, %d of the game's own file(s) back", restored);
    return 1;
}

int rpc_mod_set(const char *game, int on, char *note, size_t nn) {
    if (note && nn) note[0] = 0;
    if (!game || !*game) {
        if (note && nn) snprintf(note, nn, "There is no game folder yet");
        return 0;
    }
    if (!on) return unstage(game, note, nn);

    if (rpc_mod_staged(game)) return 1; /* already beside sh3.exe */
    static char names[RPC_MAX][RPC_NAME];
    int n = listing(game, names);
    if (!n) {
        /* Make the folder so the player knows where it goes, then say so. */
        char mods[700], dir[700];
        snprintf(mods, sizeof mods, "%s/mods", game);
        snprintf(dir, sizeof dir, "%s/%s", game, RPC_SRC);
        RPC_MKDIR(mods);
        make_dirs(dir);
        if (note && nn) snprintf(note, nn, "Drop the Discord Rich Presence .zip on the window, or unpack it into mods/discord-rpc/");
        rt_log("discord rpc: mods/discord-rpc/ is empty - tenus69's Silent Hill 3 Discord Rich Presence (ASI edition) is "
               "Nexus mod 85 (https://www.nexusmods.com/silenthill3/mods/85) and https://github.com/tenus69/SH3RichPresence; "
               "drop its .zip on the launcher window and the launcher unpacks it there");
        return 0;
    }

    int asi = 0, loader = 0;
    for (int i = 0; i < n; i++) {
        if (!strcasecmp(names[i], RPC_ASI)) asi = 1;
        if (!strcasecmp(names[i], RPC_LOADER)) loader = 1;
    }
    if (!asi) {
        if (note && nn) snprintf(note, nn, "mods/discord-rpc/ needs %s from the mod's .zip", RPC_ASI);
        rt_log("discord rpc: not staged - mods/discord-rpc/ has %d file(s) but no %s", n, RPC_ASI);
        return 0;
    }

    char m[700], src[900], dst[900], bak[900];
    snprintf(m, sizeof m, "%s/%s", game, RPC_MANIFEST);
    FILE *man = fopen(m, "w");
    if (!man) {
        if (note && nn) snprintf(note, nn, "The game folder cannot be written to");
        return 0;
    }
    for (int i = 0; i < n; i++) {
        snprintf(src, sizeof src, "%s/%s/%s", game, RPC_SRC, names[i]);
        snprintf(dst, sizeof dst, "%s/%s", game, names[i]);
        snprintf(bak, sizeof bak, "%s/%s%s", game, names[i], RPC_BACKUP);
        if (is_file(dst) && !is_file(bak) && rename(dst, bak)) {
            if (note && nn) snprintf(note, nn, "Could not move the game's own %s aside", names[i]);
            fclose(man);
            unstage(game, NULL, 0);
            return 0;
        }
        if (!copy_file(src, dst)) {
            if (note && nn) snprintf(note, nn, "Could not copy %s beside sh3.exe", names[i]);
            fclose(man);
            unstage(game, NULL, 0);
            return 0;
        }
        fprintf(man, "%s\n", names[i]);
        rt_log("discord rpc: staged %s", names[i]);
    }
    if (fclose(man)) {
        if (note && nn) snprintf(note, nn, "The game folder cannot be written to");
        return 0;
    }
    if (!loader)
        rt_log("discord rpc: no %s in mods/discord-rpc/ - the .asi only loads when Ultimate ASI Loader's dinput8.dll is "
               "beside sh3.exe too", RPC_LOADER);
    rt_log("discord rpc: on, %d file(s) beside sh3.exe - the next Play shows the game in Discord", n);
    return 1;
}
