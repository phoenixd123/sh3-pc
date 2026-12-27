/* Guest memory, the exe loader, the guest heap and call dispatch. */
#ifdef _WIN32
#include "win_platform.h"  /* before the CRT-only headers, see win_platform.h */
#endif
#include "rt.h"
#include "stopkey.h"  /* stop_key= in sh3.ini: the combinations, their names (stopkey.c) */
#ifndef __ANDROID__
#include "rl_achievements.h"  /* Recomp Achievements (third_party/recomp_achievements) */
#endif
#include "../d3d8/updater.h"   /* PORT_VERSION: the version reported to RecompLauncher */
#include "../mods/mods.h"
#include "fs.h"  /* stat_t, S_ISDIR: is this folder the game? */
#include <stdarg.h>
#include <ctype.h>  /* tolower: ISO 9660 names are upper case */
#ifndef _WIN32
#include <pthread.h>
#include <strings.h>  /* strcasecmp, for the paths a player drags in */
#include <unistd.h>
#endif
#include "host.h"
#ifdef __APPLE__
#include <mach-o/dyld.h>  /* _NSGetExecutablePath: macOS has no /proc/self/exe */
#endif
#ifdef __SWITCH__
#include <switch.h>
#include <netinet/in.h>  /* __nxlink_host */
#endif
#if !defined(_WIN32) && !defined(__SWITCH__)
#include <SDL2/SDL.h>
#ifdef __ANDROID__
#include <SDL2/SDL_system.h>  /* SDL_AndroidGetExternalStoragePath: where the port's own files go */
#endif
#include <dirent.h>
#include <errno.h>
#include <glob.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>  /* clock_gettime: how long the copy's own game ran (play_through) */
#ifdef __linux__
#include <dlfcn.h>  /* libX11 at run time: the stop key (stop_key_grab) is not a link dependency */
#include <poll.h>
#endif
#endif
#ifdef _WIN32
#include <shellapi.h>  /* ShellExecute: the PCSX2 page */
#include <direct.h>    /* _mkdir: the folder Silent Hill 3 Modernized goes in */
#include "miniz.h"     /* the built-in zip reader: Proton has no tar.exe */
#endif

#ifdef __ANDROID__
/* Recomp Achievements is not built for Android (see CMakeLists.txt): the four calls the runtime makes are empty. */
typedef uint32_t (*rl_ach_read_fn)(uint32_t address, uint8_t *buffer, uint32_t num_bytes, void *ud);
void rl_ach_set_info(const char *game_id, const char *version) { (void)game_id; (void)version; }
int rl_ach_init(const char *console, rl_ach_read_fn read, void *ud) { (void)console; (void)read; (void)ud; return 0; }
void rl_ach_frame(void) {}
void rl_ach_event(const char *name) { (void)name; }
#endif

/* ---- register file and runtime globals the generated code links against ---- */
#ifndef RECOMP_MMX_DEFINED  /* recomp_types.h only declares it for generated code */
#define RECOMP_MMX_DEFINED
typedef union RecompMmx { int8_t b[8]; uint8_t ub[8]; int16_t w[4]; uint16_t uw[4];
                          int32_t d[2]; uint32_t ud[2]; uint64_t q; } RecompMmx;
#endif
ptrdiff_t g_xbox_mem_offset;
uint32_t g_xbox_code_lo, g_xbox_code_hi;
int g_force_return;
RECOMP_TLS uint32_t g_eax, g_ecx, g_edx, g_esp, g_ebx, g_esi, g_edi, g_ebp;
RECOMP_TLS uint32_t g_fs_base, g_seh_ebp;
RECOMP_TLS double g_fp_stack[8];
RECOMP_TLS int g_fp_top, g_fp_cmp, g_df;
RECOMP_TLS uint16_t g_fp_control_word = 0x027F, g_fp_cc;
RECOMP_TLS RecompXmm g_xmm0, g_xmm1, g_xmm2, g_xmm3, g_xmm4, g_xmm5, g_xmm6, g_xmm7;
RECOMP_TLS RecompMmx g_mm0, g_mm1, g_mm2, g_mm3, g_mm4, g_mm5, g_mm6, g_mm7;
RECOMP_TLS volatile uint32_t g_icall_trace[ICALL_TRACE_SIZE];  /* per thread: see recomp_types.h */
RECOMP_TLS volatile uint32_t g_icall_trace_idx;
RECOMP_TLS volatile uint64_t g_icall_count;

int rt_trace;
char rt_game_dir[512] = ".";
int rt_shot_request;  /* F12 (user32.c rt_pump_events) asked for a screenshot at the next frame */
int rt_hd_textures = 1;  /* hd=0 in sh3.ini turns mod texture packs off */
int rt_aniso = 8;        /* aniso=1 in sh3.ini turns anisotropic filtering off */
int rt_ws = 1;char rt_nexus_key[128];   /* nexus_key= in sh3.ini: the player's own Nexus API key */
           /* widescreen=0 in sh3.ini keeps the 4:3 framing */
int rt_filter;           /* filter=1 CRT, 2 VHS in sh3.ini; 0 (the default) blits as before */
int rt_fullscreen = 0;   /* a window, unless fullscreen=1 in sh3.ini, Options > Window or Alt+Enter */
int rt_vsync = 1;        /* vsync=0 in sh3.ini unlocks the frame rate: draw as fast as the PC can */
int rt_camera;           /* camera= in sh3.ini and F2 in game (src/d3d8/camera.c) */
int rt_cam_custom;       /* cam_forward=/cam_right=/cam_up= in sh3.ini replace the preset's offsets */
float rt_cam_forward, rt_cam_right, rt_cam_up;

/* log=1 in sh3.ini also writes sh3.log next to the game. On the Switch it is off unless asked for (launched
 * by nxlink, or log=1): writing it costs an SD card write per line. On PC the console always gets the output,
 * and log=1 adds the file, which is what the README has always promised. */
static int log_on;

static int is_folder(const char *p);  /* below: is this folder the game? */

#ifndef __SWITCH__
/* The launcher log: sh3-pc.log, a new file each run. On Windows the launcher is a windowed program with no
 * console, so everything rt_log printed on the way to Play went nowhere. Now every run keeps it: under
 * RecompLauncher in {data}/logs/sh3-pc.log (the logs place recomplauncher.json names, which RecompLauncher
 * shows and sends with a crash report), anywhere else sh3-pc.log in the launcher's settings folder (the
 * executable's folder; macOS: ~/Library/Application Support/sh3-pc). A log that cannot be opened is not an
 * error: it is only there to go with a report. */
static FILE *pc_log(void) {
    static FILE *f;
    static int tried;
    if (tried) return f;
    tried = 1;
    char dir[1100], path[1200];
    const char *data = getenv("RECOMPLAUNCHER_DATA");
    if (data && *data && strlen(data) + 17 <= sizeof path && strlen(data) + 6 <= sizeof dir) {
        snprintf(dir, sizeof dir, "%s/logs", data);
        if (!is_folder(dir)) mkdir(dir, 0755);
        snprintf(path, sizeof path, "%s/sh3-pc.log", dir);
    } else if (rt_config_dir(dir, sizeof dir) && strlen(dir) + 12 < sizeof path) {
        snprintf(path, sizeof path, "%s/sh3-pc.log", dir);
    } else
        return NULL;
    f = fopen(path, "w");
    return f;
}
#endif

void rt_log(const char *fmt, ...) {
#ifdef __SWITCH__
    if (!log_on) return;
#endif
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
#ifndef __SWITCH__
    FILE *pl = pc_log();
    if (pl) {
        va_start(ap, fmt);
        vfprintf(pl, fmt, ap);
        va_end(ap);
        fputc('\n', pl);
        fflush(pl);
    }
#endif
    if (log_on) {
        static FILE *log;  /* sh3.log in the game folder (the Switch has no console at all) */
        if (!log) log = fopen("sh3.log", "w");
        if (log) {
            va_start(ap, fmt);
            vfprintf(log, fmt, ap);
            va_end(ap);
            fputc('\n', log);
            fflush(log);
        }
    }
}

static void dump_icall_trace(FILE *f) {
    fprintf(f, "last indirect calls:");
    for (int i = 0; i < ICALL_TRACE_SIZE; i++)
        fprintf(f, " %08X", g_icall_trace[(g_icall_trace_idx + i) & (ICALL_TRACE_SIZE - 1)]);
    fprintf(f, "\nregs: eax=%08X ecx=%08X edx=%08X ebx=%08X esi=%08X edi=%08X esp=%08X\n",
            g_eax, g_ecx, g_edx, g_ebx, g_esi, g_edi, g_esp);
}

/* Guest return addresses on the guest stack: the nearest thing to a guest backtrace. */
static void dump_guest_stack(FILE *f) {
    fprintf(f, "guest stack code addresses:");
    for (uint32_t a = g_esp, n = 0; n < 24 && a < g_esp + 0x2000; a += 4) {
        uint32_t v = MEM32(a);
        if (v >= g_xbox_code_lo && v < g_xbox_code_hi) { fprintf(f, " %08X", v); n++; }
    }
    fputc('\n', f);
}

/* Where this thread is, guest and host side: for hangs (SH3_DUMP_AFTER) and fatal errors. */
void rt_dump_thread(void) {
    dump_icall_trace(stderr);
    dump_guest_stack(stderr);
    host_backtrace(2);
}

/* Fatal errors go to stderr and to sh3-crash.log in the game folder (the Switch has no console). */
_Noreturn void rt_fatal(const char *fmt, ...) {
    char msg[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    FILE *log = fopen("sh3-crash.log", "a");  /* appends to what an exception handler wrote first */
    FILE *outs[2] = {stderr, log};
#ifndef __SWITCH__
    FILE *pl = pc_log();
#endif
    for (int i = 0; i < 2 && outs[i]; i++) {
        fprintf(outs[i], "FATAL: %s\n", msg);
        dump_icall_trace(outs[i]);
        dump_guest_stack(outs[i]);
        fflush(outs[i]);
        host_backtrace(fileno(outs[i]));
    }
    if (log) fclose(log);
#ifndef __SWITCH__
    if (pl) {  /* the launcher log gets the line too: it is what a report carries */
        fprintf(pl, "FATAL: %s\n", msg);
        fflush(pl);
    }
#endif
    _exit(1);
}

static void on_crash(uintptr_t a) {
    uintptr_t base = (uintptr_t)g_xbox_mem_offset;
    if (a >= base && a - base < 0x100000000ull) rt_fatal("crash at guest address %08X", (uint32_t)(a - base));
    rt_fatal("crash at host address %p", (void *)a);
}

/* ---- guest address space: one 4 GB arena, guest VA = offset into it ---- */
#define GUEST_LOW_GUARD 0x10000u     /* null pointer reads fault */
#define HEAP_LO 0x10000000u
#define HEAP_HI 0xF0000000u
#define HOSTFN_BASE 0xFE000000u      /* synthetic call targets, never dereferenced */
#define HOSTFN_STRIDE 16u

/* Only the exe image and the heap are backed; anything else the guest touches faults, on Linux
 * as on the Switch. */
static void arena_init(void) { g_xbox_mem_offset = (ptrdiff_t)host_arena_reserve(); }
static uint32_t image_lo, image_hi;  /* the loaded exe */

/* ---- guest heap ----
 * ponytail: power-of-two size classes with per-class free lists, never returned to the
 * system. Wastes up to half of each block; swap for a real allocator if Switch RAM runs out. */
typedef struct { uint32_t cls, req, magic, pad; } BlockHdr;
#define BLOCK_MAGIC 0x53483248u
static uint32_t heap_top = HEAP_LO, heap_committed = HEAP_LO, free_head[33];
#define HEAP_COMMIT_STEP (8u << 20)
static pthread_mutex_t heap_mx = PTHREAD_MUTEX_INITIALIZER;

uint32_t galloc(uint32_t size) {
    uint32_t cls = 5;
    while ((1ull << cls) < (uint64_t)size + sizeof(BlockHdr)) cls++;
    pthread_mutex_lock(&heap_mx);
    uint32_t blk = free_head[cls];
    if (blk) free_head[cls] = ((BlockHdr *)GPTR(blk))->pad;  /* the free list links through the header */
    else {
        if ((uint64_t)heap_top + (1ull << cls) > HEAP_HI) rt_fatal("guest heap exhausted (%u bytes)", size);
        blk = heap_top;
        heap_top += 1u << cls;
        if (heap_top > heap_committed) {
            uint32_t to = (heap_top + HEAP_COMMIT_STEP - 1) & ~(HEAP_COMMIT_STEP - 1);
            host_arena_commit(heap_committed, to - heap_committed);
            heap_committed = to;
        }
    }
    pthread_mutex_unlock(&heap_mx);
    BlockHdr *h = GPTR(blk);
    *h = (BlockHdr){cls, size, BLOCK_MAGIC, 0};
    memset(h + 1, 0, size);
    return blk + sizeof(BlockHdr);
}

static BlockHdr *hdr(uint32_t va) {
    BlockHdr *h = GPTR(va - sizeof(BlockHdr));
    if (va < HEAP_LO || h->magic != BLOCK_MAGIC) rt_fatal("bad guest heap pointer %08X", va);
    return h;
}

/* Freed blocks wait in a quarantine before they are reused, and their contents stay intact: the game
 * (written for Windows' heap, which does not hand a block back at once) still reads a block just after
 * freeing it, and an immediate LIFO reuse turned that into a crash at some resolutions (the screen-sized
 * image surface and the Konami logo texture share a size class at 1280x720). */
#define QUARANTINE_BYTES (64u << 20)
#define QUARANTINE_SLOTS 4096
static uint32_t quarantine[QUARANTINE_SLOTS], q_head, q_count, q_bytes;

static void release_block(uint32_t blk) {
    BlockHdr *h = GPTR(blk);
    h->pad = free_head[h->cls];
    free_head[h->cls] = blk;
}

void gfree(uint32_t va) {
    if (!va) return;
    BlockHdr *h = hdr(va);
    pthread_mutex_lock(&heap_mx);
    h->magic = 0;
    if (q_count == QUARANTINE_SLOTS || q_bytes + (1u << h->cls) > QUARANTINE_BYTES) {
        while (q_count && (q_count == QUARANTINE_SLOTS || q_bytes + (1u << h->cls) > QUARANTINE_BYTES)) {
            uint32_t old = quarantine[q_head];
            q_head = (q_head + 1) % QUARANTINE_SLOTS;
            q_count--;
            q_bytes -= 1u << ((BlockHdr *)GPTR(old))->cls;
            release_block(old);
        }
    }
    if (q_bytes + (1u << h->cls) > QUARANTINE_BYTES) release_block(va - sizeof(BlockHdr));  /* bigger than the quarantine */
    else {
        quarantine[(q_head + q_count++) % QUARANTINE_SLOTS] = va - sizeof(BlockHdr);
        q_bytes += 1u << h->cls;
    }
    pthread_mutex_unlock(&heap_mx);
}

uint32_t gsize(uint32_t va) { return hdr(va)->req; }
uint32_t rt_heap_used(void) { return heap_top - HEAP_LO; }

uint32_t grealloc(uint32_t va, uint32_t size) {
    if (!va) return galloc(size);
    BlockHdr *h = hdr(va);
    if ((uint64_t)size + sizeof(BlockHdr) <= (1ull << h->cls)) {
        if (size > h->req) memset((uint8_t *)GPTR(va) + h->req, 0, size - h->req);
        h->req = size;
        return va;
    }
    uint32_t n = galloc(size);
    memcpy(GPTR(n), GPTR(va), h->req);
    gfree(va);
    return n;
}

uint32_t gstrdup(const char *s) {
    uint32_t va = galloc(strlen(s) + 1);
    strcpy(GPTR(va), s);
    return va;
}

/* ---- host functions callable from the guest ---- */
typedef struct { const char *name; void (*fn)(void); } HostFn;
static HostFn hostfn[8192];
static uint32_t n_hostfn;

uint32_t rt_host_fn(const char *name, void (*fn)(void)) {
    if (n_hostfn == sizeof hostfn / sizeof *hostfn) rt_fatal("host function table full");
    hostfn[n_hostfn] = (HostFn){name, fn};
    return HOSTFN_BASE + HOSTFN_STRIDE * n_hostfn++;
}

uint32_t com_vtable(const ComEntry *e, int n) {
    uint32_t vt = galloc(4 * n);
    for (int i = 0; i < n; i++) MEM32(vt + 4 * i) = rt_host_fn(e[i].name, e[i].fn);
    return vt;
}

uint32_t com_new(uint32_t vtable, uint32_t size) {
    uint32_t o = galloc(size);
    MEM32(o) = vtable;
    return o;
}

static void trace_and_call(uint32_t i) {
    rt_log("[%x] %s(%08X, %08X, %08X, %08X) <- %08X", MEM32(g_fs_base + 0x24), hostfn[i].name,
           MEM32(g_esp + 4), MEM32(g_esp + 8), MEM32(g_esp + 12), MEM32(g_esp + 16), MEM32(g_esp));
}

/* ---- oracle snapshots (SH3_ORACLE=<hex va>[,<nth call>]): with the function built with
 * --trace-functions, its entry and exit state go to oracle_in.snap / oracle_out.snap, together with
 * what every bridged call returned in between. tools/oracle.py replays it on the original x86. ---- */
static uint32_t oracle_va, oracle_nth;
static __thread int oracle_depth, oracle_armed;
static __thread recomp_func_t oracle_pending;
static __thread FILE *oracle_calls;

static void snap_write(const char *path) {
    FILE *f = fopen(path, "wb");
    uint32_t regs[10] = {g_eax, g_ecx, g_edx, g_ebx, g_esp, g_seh_ebp, g_esi, g_edi, g_fs_base, (uint32_t)g_fp_top};
    fwrite(regs, 4, 10, f);
    fwrite(g_fp_stack, 8, 8, f);
    uint32_t ranges[3][2] = {{image_lo, image_hi}, {HEAP_LO, heap_top}, {0, 0}};
    for (int r = 0; ranges[r][1]; r++) {
        uint32_t lo = ranges[r][0], n = ranges[r][1] - lo;
        fwrite(&lo, 4, 1, f);
        fwrite(&n, 4, 1, f);
        fwrite(GPTR(lo), 1, n, f);
    }
    fclose(f);
}

/* SH3_COVER=frame (trace build): logs each function the first time it runs at or after that frame, with
 * the guest stack, to find what code an in-game event runs. SH3_COVER=-frame logs every function that runs
 * from that frame on, once, whether or not it ran before: what the game is doing in a given state. */
int rt_frame;
static int cover_from = -1, cover_all;
static uint8_t *cover;

void recomp_trace_enter(const char *name, uint32_t va) {
    (void)name;
    if (cover && va - g_xbox_code_lo < g_xbox_code_hi - g_xbox_code_lo && (!cover_all || rt_frame >= cover_from)) {
        uint32_t i = va - g_xbox_code_lo;
        if (!(cover[i >> 3] & (1 << (i & 7)))) {
            cover[i >> 3] |= 1 << (i & 7);
            if (rt_frame >= cover_from) { rt_log("cover frame %d: %08X", rt_frame, va); dump_guest_stack(stderr); }
        }
    }
    if (va != oracle_va) return;
    if (oracle_armed) { oracle_depth++; return; }
    if (oracle_nth--) return;
    rt_log("oracle: entering %08X, writing oracle_in.snap", va);
    snap_write("oracle_in.snap");
    oracle_calls = fopen("oracle_calls.txt", "w");
    oracle_armed = 1;
}

void recomp_trace_exit(const char *name, uint32_t va) {
    (void)name;
    if (va != oracle_va || !oracle_armed) return;
    if (oracle_depth) { oracle_depth--; return; }
    snap_write("oracle_out.snap");
    fclose(oracle_calls);
    rt_log("oracle: wrote oracle_out.snap, stopping");
    _exit(0);
}

void recomp_trace_esp(const char *name, const char *tag) { (void)name; (void)tag; }

static void oracle_record(void) {
    recomp_func_t fn = oracle_pending;
    uint32_t target = MEM32(g_esp);  /* the return address identifies the call site */
    fn();
    fprintf(oracle_calls, "%08X %08X %08X\n", target, g_eax, g_edx);
}

recomp_func_t recomp_lookup_kernel(uint32_t va) {
    uint32_t i = (va - HOSTFN_BASE) / HOSTFN_STRIDE;
    if (va < HOSTFN_BASE || i >= n_hostfn) return NULL;
    if (!hostfn[i].fn) rt_fatal("unimplemented import %s", hostfn[i].name);
    if (rt_trace) trace_and_call(i);
    if (oracle_armed) { oracle_pending = hostfn[i].fn; return oracle_record; }
    return hostfn[i].fn;
}


recomp_func_t rt_resolve(uint32_t va) {
    recomp_func_t fn = recomp_lookup_manual(va);
    if (!fn) fn = recomp_lookup(va);
    if (!fn) fn = recomp_lookup_kernel(va);
    if (!fn) rt_fatal("no code at guest address %08X", va);
    return fn;
}

uint32_t guest_call(uint32_t va, int nargs, const uint32_t *args, int stdcall) {
    recomp_func_t fn = rt_resolve(va);
    for (int i = nargs - 1; i >= 0; i--) PUSH32(g_esp, args[i]);
    PUSH32(g_esp, 0xFFFFFFF0u);  /* return address: guest code may read it, never jumps to it */
    fn();
    if (!stdcall) g_esp += 4 * nargs;
    return g_eax;
}

/* ---- non-local jumps: each guest jmp_buf is paired with a native one taken at the setjmp call
 * site (see recomp_types.h); a guest longjmp restores registers and jumps natively. ---- */
#define JMP_SLOTS 32
static __thread struct { uint32_t buf_va; jmp_buf native; } jmp_slot[JMP_SLOTS];
static __thread int jmp_used;

jmp_buf *recomp_setjmp_slot(uint32_t buf_va) {
    for (int i = 0; i < jmp_used; i++)
        if (jmp_slot[i].buf_va == buf_va) { jmp_used = i + 1; return &jmp_slot[i].native; }
    if (jmp_used == JMP_SLOTS) jmp_used--;
    jmp_slot[jmp_used].buf_va = buf_va;
    return &jmp_slot[jmp_used++].native;
}

int recomp_guest_longjmp(uint32_t buf_va, uint32_t value) {
    for (int i = jmp_used - 1; i >= 0; i--) {
        if (jmp_slot[i].buf_va != buf_va) continue;
        g_ebx = MEM32(buf_va + 4);
        g_edi = MEM32(buf_va + 8);
        g_esi = MEM32(buf_va + 12);
        g_esp = MEM32(buf_va + 16) + 4;
        g_seh_ebp = g_ebp = MEM32(buf_va);
        MEM32(g_fs_base) = MEM32(buf_va + 24);  /* SEH chain as it was at setjmp */
        jmp_used = i + 1;
        longjmp(jmp_slot[i].native, value ? (int)value : 1);
    }
    return 0;
}

/* -DRECOMP_ABI_CHECK: a call that came back with ebx/esi/edi changed or esp unpopped. */
void recomp_abi_violation_log(uint32_t va, uint32_t ebx0, uint32_t esi0, uint32_t edi0, uint32_t esp0) {
    static uint32_t seen[256];
    for (int i = 0; i < 256; i++) {
        if (seen[i] == va) return;
        if (!seen[i]) { seen[i] = va; break; }
    }
    rt_log("ABI: call to %08X changed ebx %08X->%08X esi %08X->%08X edi %08X->%08X esp %08X->%08X",
           va, ebx0, g_ebx, esi0, g_esi, edi0, g_edi, esp0, g_esp);
}

void recomp_icall_fail_log(uint32_t va) { rt_fatal("indirect call to untranslated address %08X", va); }
void recomp_icall_not_code_log(uint32_t va) { rt_fatal("indirect call to non-code address %08X", va); }

void recomp_unimpl(const char *text, uint32_t va) {
    static int n;
    if (n++ < 64) rt_log("unimplemented instruction %s at %08X", text, va);
}

/* The guest sees a Pentium III without MMX/SSE/3DNow!, so it takes its plain x87 paths. */
void recomp_cpuid(void) {
    uint32_t leaf = g_eax;
    g_eax = g_ebx = g_ecx = g_edx = 0;
    if (leaf == 0) { g_eax = 1; g_ebx = 0x756E6547; g_edx = 0x49656E69; g_ecx = 0x6C65746E; }  /* GenuineIntel */
    else if (leaf == 1) { g_eax = 0x683; g_edx = 0x1 | 0x10 | 0x100 | 0x8000; }            /* FPU TSC CX8 CMOV */
    else if (leaf == 0x80000000u) g_eax = 0x80000000u;                                       /* no extended leaves */
}

/* ---- loading sh3.exe at its own addresses ---- */
static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

#if defined(_WIN32) || defined(__APPLE__) || defined(__ANDROID__)
/* Filled by the bridges' constructors (BRIDGE_REG in rt.h): PE-COFF and Mach-O have no __start_/__stop_, and the
 * Android launcher-only library has no bridge sections at all. */
#define MAX_BRIDGES 4096
static Bridge bridges[MAX_BRIDGES];
static int n_bridges;
void rt_bridge_add(const char *name, void (*fn)(void)) {
    if (n_bridges == MAX_BRIDGES) rt_fatal("too many bridges");
    bridges[n_bridges++] = (Bridge){name, fn};
}
static recomp_func_t find_bridge(const char *name) {
    for (int i = 0; i < n_bridges; i++)
        if (!strcmp(bridges[i].name, name)) return bridges[i].fn;
    return NULL;
}
#else
extern const Bridge __start_game_bridges[], __stop_game_bridges[];
static recomp_func_t find_bridge(const char *name) {
    for (const Bridge *b = __start_game_bridges; b < __stop_game_bridges; b++)
        if (!strcmp(b->name, name)) return b->fn;
    return NULL;
}
#endif

recomp_func_t rt_bridge(const char *name) { return find_bridge(name); }

#if !defined(_WIN32) && !defined(__SWITCH__)
static int find_entry_ci(const char *dir, const char *name, char *out, size_t n);
#endif
static uint32_t load_exe(const char *path) {
    FILE *f = fopen(path, "rb");
#if !defined(_WIN32) && !defined(__SWITCH__)
    if (!f) {
        /* Linux tells letter case apart: a copy made on Windows can spell the exe SH3.EXE or Sh3.exe. */
        char dir[600], found[300], real[900];
        const char *slash = strrchr(path, '/');
        int dl = slash ? (int)(slash - path) : 0;
        snprintf(dir, sizeof dir, "%.*s", dl, path);
        if (find_entry_ci(dl ? dir : ".", slash ? slash + 1 : path, found, sizeof found)) {
            snprintf(real, sizeof real, "%s%s%s", dl ? dir : "", dl ? "/" : "", found);
            f = fopen(real, "rb");
        }
    }
#endif
    if (!f) rt_fatal("cannot open %s/%s", rt_game_dir, path);
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    uint8_t *d = malloc(n);
    fseek(f, 0, SEEK_SET);
    if (fread(d, 1, n, f) != (size_t)n) rt_fatal("cannot read %s", path);
    fclose(f);

    const uint8_t *pe = d + rd32(d + 0x3C), *opt = pe + 24;
    uint32_t base = rd32(opt + 28), entry = base + rd32(opt + 16);
    image_lo = base;
    image_hi = base + rd32(opt + 56);  /* SizeOfImage */
    host_arena_commit(base, image_hi - base);
    memcpy(GPTR(base), d, 0x1000);  /* PE headers: the CRT checks its own MZ/PE signature */
    unsigned nsec = pe[6] | pe[7] << 8;
    const uint8_t *sec = opt + (pe[20] | pe[21] << 8);
    for (unsigned i = 0; i < nsec; i++, sec += 40) {
        uint32_t vs = rd32(sec + 8), va = base + rd32(sec + 12), rs = rd32(sec + 16), ro = rd32(sec + 20);
        memcpy(GPTR(va), d + ro, rs < vs ? rs : vs);
        if (!memcmp(sec, ".text", 6)) { g_xbox_code_lo = va; g_xbox_code_hi = va + vs; }
    }
    free(d);

    /* Point every IAT slot at its bridge. */
    unsigned missing = 0;
    for (uint32_t desc = base + MEM32(base + MEM32(base + 0x3C) + 24 + 104); MEM32(desc + 12); desc += 20) {
        const char *dll = GSTR(base + MEM32(desc + 12));
        uint32_t ilt = base + (MEM32(desc) ? MEM32(desc) : MEM32(desc + 16)), iat = base + MEM32(desc + 16);
        for (; MEM32(ilt); ilt += 4, iat += 4) {
            uint32_t e = MEM32(ilt);
            char name[128];
            if (e & 0x80000000u) snprintf(name, sizeof name, "%.*s#%u", (int)strcspn(dll, "."), dll, e & 0xFFFF);
            else snprintf(name, sizeof name, "%s", GSTR(base + e + 2));
            recomp_func_t fn = find_bridge(name);
            if (!fn) { missing++; if (rt_trace) rt_log("no bridge for %s!%s", dll, name); }
            MEM32(iat) = rt_host_fn(strdup(name), fn);
        }
    }
    rt_log("loaded %s: entry %08X, %u imports without a bridge", path, entry, missing);
    return entry;
}

extern void xbe_entry_point(void);
void game_init(void);  /* src/game/sh3.c */
void launcher_run(void);  /* src/d3d8/launcher.c */

/* sh3.ini in the game folder: resolution=WxH (default 1280x720), cores=1 to keep the guest threads on one
 * core, trace=1 to log every bridged call, log=1 to write sh3.log on the Switch. */
uint32_t rt_res_w = 1280, rt_res_h = 720;
static void read_ini(void) {
    FILE *ini = fopen(rt_ini_path(), "r");
    char line[128], word[32];
    unsigned a, b, cores = 3;
    float f;
    while (ini && fgets(line, sizeof line, ini)) {
        if (sscanf(line, " resolution = %ux%u", &a, &b) == 2 && a >= 320 && b >= 240 && a <= 7680 && b <= 4320)
            rt_res_w = a, rt_res_h = b;
        if (sscanf(line, " cores = %u", &a) == 1) cores = a;
        if (sscanf(line, " trace = %u", &a) == 1) rt_trace = a;
        if (sscanf(line, " hd = %u", &a) == 1) rt_hd_textures = a != 0;
        if (sscanf(line, " aniso = %u", &a) == 1) rt_aniso = a > 16 ? 16 : a < 1 ? 1 : a;
        if (sscanf(line, " widescreen = %u", &a) == 1) rt_ws = a != 0;
        if (sscanf(line, " fullscreen = %u", &a) == 1) rt_fullscreen = a != 0;
        if (sscanf(line, " vsync = %u", &a) == 1) rt_vsync = a != 0;
        if (sscanf(line, " filter = %u", &a) == 1) rt_filter = a > 2 ? 2 : a;
        if (sscanf(line, " camera = %31s", word) == 1) {
            if (!strcmp(word, "ots") || !strcmp(word, "shoulder") || !strcmp(word, "1")) rt_camera = 1;
            else if (!strcmp(word, "first") || !strcmp(word, "fp") || !strcmp(word, "2")) rt_camera = 2;
            else if (!strcmp(word, "off") || !strcmp(word, "0")) rt_camera = 0;
        }
        if (sscanf(line, " cam_forward = %f", &f) == 1) rt_cam_forward = f, rt_cam_custom = 1;
        if (sscanf(line, " cam_right = %f", &f) == 1) rt_cam_right = f, rt_cam_custom = 1;
        if (sscanf(line, " cam_up = %f", &f) == 1) rt_cam_up = f, rt_cam_custom = 1;
        if (sscanf(line, " log = %u", &a) == 1) log_on = a;
        if (sscanf(line, " nexus_key = %127[^\r\n]", rt_nexus_key) == 1) {
            size_t k = strlen(rt_nexus_key);
            while (k && (rt_nexus_key[k - 1] == ' ' || rt_nexus_key[k - 1] == '\t')) rt_nexus_key[--k] = 0;
        }
    }
    if (ini) fclose(ini);
    host_use_single_core(cores >= 3 ? -1 : 0);
}

/* ---- Recomp Achievements (third_party/recomp_achievements) ---------------------------------------------
 * Events only: the game is a recompiled PC executable, not a console, so there is no console memory for rules.
 * rl_ach_event names are mapped to achievements by the list RecompLauncher hosts. Outside RecompLauncher the
 * library does nothing. */
#ifndef __SWITCH__
/* Save files in savedata/ under the game folder. The 2003 game keeps its saves there. */
static int count_saves(void) {
#ifdef _WIN32
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA("savedata/*", &fd);
    int n = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.') n++;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return n;
#else
    DIR *d = opendir("savedata");
    struct dirent *e;
    int n = 0;
    if (!d) return 0;
    while ((e = readdir(d))) {
        char p[600];
        stat_t st;
        if (e->d_name[0] == '.') continue;
        snprintf(p, sizeof p, "savedata/%s", e->d_name);
        if (stat(p, &st) == 0 && !S_ISDIR(st.st_mode)) n++;
    }
    closedir(d);
    return n;
#endif
}

/* Called once per presented frame (src/d3d8/d3d8.c): checks the memory rules (none here) and keeps the link to
 * RecompLauncher alive, and fires first_save the first time a save file appears after the game started. */
void rt_ach_frame(void) {
    static int saves_at_start = -1, save_fired;
    rl_ach_frame();
    if (saves_at_start < 0) saves_at_start = count_saves();  /* saves already there do not unlock anything */
    if (!save_fired && rt_frame % 120 == 0 && count_saves() > saves_at_start) {
        save_fired = 1;
        rt_log("achievements: first_save");
        rl_ach_event("first_save");
    }
}
#endif

/* The value of key on a line of the 2003 game's savedata/disp.ini, after "key=" and the spaces around it:
 * 1 and the value in [*start, *start + *len), or 0 when the line is not that key. */
static int disp_value(const char *line, const char *key, const char **start, size_t *len) {
    size_t k = strlen(key);
    while (*line == ' ' || *line == '\t') line++;
    if (strncmp(line, key, k)) return 0;
    line += k;
    while (*line == ' ' || *line == '\t') line++;
    if (*line++ != '=') return 0;
    while (*line == ' ' || *line == '\t') line++;
    const char *v = line;
    while (*line && *line != ' ' && *line != '\t' && *line != '\r' && *line != '\n' && *line != ';') line++;
    if (line == v) return 0;
    *start = v;
    *len = (size_t)(line - v);
    return 1;
}

/* The mode savedata/disp.ini names: the 2003 game's own display settings (mode=fullscreen or mode=window, and
 * size=WxH). The game reads the file when it starts and empties it, so rt_game_setup reads the size first. The
 * wrappers know the game's own mode at start from it (src/game/sh3.c, force_mode): a device reset that asks for
 * it - a copied disp.ini, the fallback after a crash - is not a pick in the game's display Options, so it is not
 * written to resolution= in sh3.ini. */
static uint32_t disp_mode_w, disp_mode_h;
int rt_disp_mode_size(uint32_t *w, uint32_t *h) {
    if (!disp_mode_w || !disp_mode_h) return 0;
    *w = disp_mode_w, *h = disp_mode_h;
    return 1;
}
static void disp_read_size(void) {
    char path[1200], line[256], val[64];
    FILE *f;
    disp_mode_w = disp_mode_h = 0;
    if (!rt_game_dir[0]) return;
    snprintf(path, sizeof path, "%s/savedata/disp.ini", rt_game_dir);
    if (!(f = fopen(path, "r"))) return;
    while (fgets(line, sizeof line, f)) {
        const char *v;
        size_t vl;
        int a, b;
        if (!disp_value(line, "size", &v, &vl) || vl >= sizeof val) continue;
        memcpy(val, v, vl);
        val[vl] = 0;
        if (sscanf(val, "%dx%d", &a, &b) == 2 && a >= 320 && b >= 240 && a <= 7680 && b <= 4320)
            disp_mode_w = (uint32_t)a, disp_mode_h = (uint32_t)b;
    }
    fclose(f);
    if (disp_mode_w)
        rt_log("game setup: savedata/disp.ini names %ux%u, the game's own mode: a reset to it at startup is not saved",
               disp_mode_w, disp_mode_h);
}

/* Once the launcher is done (src/d3d8/launcher.c): its settings, the exe and the game's own setup. */
void rt_game_setup(void) {
    read_ini();
    disp_read_size();  /* before the game starts and empties savedata/disp.ini */
    /* The port's settings as the game gets them: the file they came from and the values read back. The device the
     * game asks for is forced to resolution= by the wrappers (src/game/sh3.c, logged there), so a game that runs at
     * 640x480 is told apart in this log: resolution here is 640x480, or "CreateDevice" shows the wrapper was not
     * called (the APK has no wrapped game code). */
    rt_log("game setup: sh3.ini %s: resolution=%ux%u widescreen=%d filter=%d camera=%d aniso=%d hd=%d vsync=%d",
           rt_ini_path(), rt_res_w, rt_res_h, rt_ws, rt_filter, rt_camera, rt_aniso, rt_hd_textures, rt_vsync);
    rt_set_vsync(rt_vsync);
    load_exe("sh3.exe");
    game_init();
    if (cover_from >= 0) cover = calloc((g_xbox_code_hi - g_xbox_code_lo) / 8 + 1, 1);
}

/* The game runs on a thread of its own: lifted code recurses as deep as the guest and the main
 * thread's stack is not ours to size on every platform. */
static void game_thread(void *unused) {
    (void)unused;
    rt_thread_init_main(1u << 20);
    launcher_run();
    xbe_entry_point();
    rt_log("entry point returned");
    exit(0);
}

/* ---- the game folder ------------------------------------------------------------------------------
 * Where sh3.exe and data/ live. Without an argument the launcher finds it: the folder on the command line,
 * SH3_DIR, the one it saved beside its own executable, the executable's folder itself, the working directory,
 * and then a folder picker. A folder is the game's when it holds sh3.exe and data/. */
#define GAME_CONFIG "sh3-pc.ini"    /* the port's own settings, beside the port's executable: game=<folder> */
#define GAME_EXE_BYTES 3338240L     /* the build the recompiled code was generated from (docs/BUILD-WINDOWS.md) */

static int is_folder(const char *p) {
    stat_t st;
    return p && *p && stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

#if !defined(__SWITCH__)
/* Linux file systems tell letter case apart, and Wine's Z: drive keeps them that way: a copy made on Windows can
 * spell the game SH3.EXE, and its folder DATA or Data. The exact name wins; otherwise the folder is listed (the
 * CRT's listing on Windows, which Wine also answers without case) and the first entry whose letters match is used.
 * 1 and the real name in out when found. */
static int find_entry_ci(const char *dir, const char *name, char *out, size_t n) {
    char p[700];
    stat_t st;
    snprintf(p, sizeof p, "%s/%s", dir, name);
    if (stat(p, &st) == 0) {
        snprintf(out, n, "%s", name);
        return 1;
    }
    DIR *d = opendir(*dir ? dir : ".");
    struct dirent *e;
    int found = 0;
    while (d && (e = readdir(d)))
        if (!strcasecmp(e->d_name, name)) {
            snprintf(out, n, "%s", e->d_name);
            found = 1;
            break;
        }
    if (d) closedir(d);
    return found;
}
#endif

/* The copy's own executable in dir, in the spelling the folder has: its path in out, 1 when it is a file. */
static int game_exe_path(const char *dir, char *out, size_t n) {
#if !defined(__SWITCH__)
    char name[300];
    if (!find_entry_ci(dir, "sh3.exe", name, sizeof name)) return 0;
    snprintf(out, n, "%s/%s", dir, name);
#else
    snprintf(out, n, "%s/sh3.exe", dir);
#endif
    stat_t st;
    return stat(out, &st) == 0 && !S_ISDIR(st.st_mode);
}

static long exe_bytes(const char *dir) {
    char p[700];
    stat_t st;
    if (!game_exe_path(dir, p, sizeof p)) return -1;
    return stat(p, &st) == 0 && !S_ISDIR(st.st_mode) ? (long)st.st_size : -1;
}

/* What a folder holds: 1 when it has sh3.exe, 2 when it has a data/ folder, 3 for the game. The check and the
 * sentence that says why a folder was refused both ask this, so the sentence cannot say something the check does
 * not mean. */
static int folder_parts(const char *dir) {
    char name[300], exe[700], p[700];
    stat_t st;
    int parts = 0;
    if (!is_folder(dir)) return 0;
    if (game_exe_path(dir, exe, sizeof exe)) parts |= 1;
#if !defined(__SWITCH__)
    if (find_entry_ci(dir, "data", name, sizeof name)) {
        snprintf(p, sizeof p, "%s/%s", dir, name);
        if (stat(p, &st) == 0 && S_ISDIR(st.st_mode)) parts |= 2;
    }
#else
    snprintf(p, sizeof p, "%s/data", dir);
    if (stat(p, &st) == 0 && S_ISDIR(st.st_mode)) parts |= 2;
#endif
    return parts;
}

/* 1 when dir holds sh3.exe and a data/ folder: the game. */
static int game_folder(const char *dir) { return folder_parts(dir) == 3; }

#if !defined(_WIN32) && !defined(__SWITCH__)
/* The game folder at dir or below it, up to depth folders down: the wrapper folder an archive was unpacked into,
 * or the folder above the install. Hidden folders, savedata and mods are skipped; a link to a folder is followed
 * (stat, not lstat, and the depth stops a loop), because games are often linked in from another drive. 1 and the
 * folder in out when one holds sh3.exe and data/. */
static int find_game_below(const char *dir, int depth, char *out, size_t n) {
    if (game_folder(dir)) {
        snprintf(out, n, "%s", dir);
        return 1;
    }
    if (depth <= 0) return 0;
    DIR *d = opendir(dir);
    if (!d) return 0;
    struct dirent *e;
    int found = 0;
    while (!found && (e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        if (!strcasecmp(e->d_name, "savedata") || !strcasecmp(e->d_name, "mods")) continue;
        char sub[900];
        snprintf(sub, sizeof sub, "%s/%s", dir, e->d_name);
        stat_t st;
        if (stat(sub, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
        found = find_game_below(sub, depth - 1, out, n);
    }
    closedir(d);
    return found;
}
#endif

#ifdef __ANDROID__
/* Where the game goes on Android: Android/data/org.phoenixd123.sh3pc/files/game, or a copy up to four folders
 * below it (the wrapper folder a download was unpacked into). Made when missing, so a file manager can open it.
 * 1 and the folder in out when it holds sh3.exe and data/. */
static int android_game_dir(char *out, size_t n) {
    const char *ext = SDL_AndroidGetExternalStoragePath();
    char root[900];
    if (!ext || !*ext || snprintf(root, sizeof root, "%s/game", ext) >= (int)sizeof root) return 0;
    if (!is_folder(root)) mkdir(root, 0755);
    return find_game_below(root, 4, out, n);
}
#endif

/* The folder the port's own executable is in. On the Switch it is where the NRO and the game go. */
static int port_dir(char *out, size_t n) {
#ifdef _WIN32
    if (!GetModuleFileNameA(NULL, out, (DWORD)n) || !*out) return 0;
    char *slash = strrchr(out, '\\');
#elif defined(__APPLE__)
    uint32_t sz = (uint32_t)n;
    if (_NSGetExecutablePath(out, &sz) || !*out) return 0;
    char real[4096];  /* the raw path can carry .. and links; the real one names the .app bundle */
    if (realpath(out, real)) snprintf(out, n, "%s", real);
    char *slash = strrchr(out, '/');
#elif !defined(__SWITCH__)
    ssize_t k = readlink("/proc/self/exe", out, n - 1);
    if (k <= 0 || (size_t)k >= n - 1) return 0;
    out[k] = 0;
    char *slash = strrchr(out, '/');
#else
    snprintf(out, n, "sdmc:/switch/sh3-pc");  /* no argv on the console: the NRO's folder is the game folder */
    return 1;
#endif
    if (!slash) return 0;
    *slash = 0;
    return 1;
}

/* The folder the launcher keeps its own files in: beside its own executable as on Windows and Linux, except on
 * macOS, where sh3-pc.app is moved around as one file and is no place for settings: there it is
 * ~/Library/Application Support/sh3-pc, made when missing. On Linux a Flatpak's executable lives in /app/bin,
 * which is read only inside the sandbox, so there the folder is $XDG_DATA_HOME/sh3-pc (usually
 * ~/.local/share/sh3-pc). SH3_HOME names the folder instead. */
int rt_config_dir(char *out, size_t n) {
#if defined(__ANDROID__)
    /* Android has no writable folder beside the executable: the port's own files (sh3.ini, sh3-pc.ini,
     * sh3-pc.log, port-credits, screenshots) go in the app's external storage folder,
     * Android/data/org.phoenixd123.sh3pc/files/recompdata. */
    const char *ext = SDL_AndroidGetExternalStoragePath();
    if (!ext || !*ext) return 0;
    if (snprintf(out, n, "%s/recompdata", ext) >= (int)n) return 0;
    if (!is_folder(out)) mkdir(out, 0755);
    return 1;
#elif defined(__APPLE__)
    const char *home = getenv("SH3_HOME");
    if (home && *home) {
        if (snprintf(out, n, "%s", home) >= (int)n) return 0;
        if (!is_folder(out)) mkdir(out, 0755);
        return 1;
    }
    home = getenv("HOME");
    if (!home || !*home) return 0;
    /* ~/Library and ~/Library/Application Support are already there on a Mac; made here for a HOME that has
     * neither (the tests' temporary home, a fresh account's first run). */
    char dir[1024];
    if (snprintf(dir, sizeof dir, "%s/Library", home) >= (int)sizeof dir) return 0;
    if (!is_folder(dir)) mkdir(dir, 0755);
    if (snprintf(dir, sizeof dir, "%s/Library/Application Support", home) >= (int)sizeof dir) return 0;
    if (!is_folder(dir)) mkdir(dir, 0755);
    if (snprintf(out, n, "%s/sh3-pc", dir) >= (int)n) return 0;
    if (!is_folder(out)) mkdir(out, 0755);
    return 1;
#else
    const char *home = getenv("SH3_HOME");
    if (home && *home) {
        if (snprintf(out, n, "%s", home) >= (int)n) return 0;
        if (!is_folder(out)) mkdir(out, 0755);
        return 1;
    }
    const char *fp = getenv("FLATPAK_ID");
    if (fp && *fp) {
        /* Flatpak: the runtime's own folders are read only, and the AppImage's AppRun is not there to run a
         * writable copy: the launcher's files go in the user's data folder, which the sandbox can write. */
        const char *xdg = getenv("XDG_DATA_HOME"), *h = getenv("HOME");
        char dir[1024], step[1024];
        if (xdg && *xdg) {
            if (snprintf(dir, sizeof dir, "%s/sh3-pc", xdg) >= (int)sizeof dir) return 0;
        } else if (h && *h) {
            snprintf(step, sizeof step, "%s/.local", h);
            if (!is_folder(step)) mkdir(step, 0755);
            snprintf(step, sizeof step, "%s/.local/share", h);
            if (!is_folder(step)) mkdir(step, 0755);
            if (snprintf(dir, sizeof dir, "%s/.local/share/sh3-pc", h) >= (int)sizeof dir) return 0;
        } else {
            return 0;
        }
        if (!is_folder(dir)) mkdir(dir, 0755);
        if (snprintf(out, n, "%s", dir) >= (int)n) return 0;
        return is_folder(out);
    }
    return port_dir(out, n);
#endif
}

static int config_path(char *out, size_t n) {
    const char *data = getenv("RECOMPLAUNCHER_DATA");  /* RecompLauncher: all this launcher writes goes in its data folder */
    char dir[512];
    if (data && *data) {
        if (strlen(data) + sizeof GAME_CONFIG + 2 >= n) return 0;
        snprintf(out, n, "%s/%s", data, GAME_CONFIG);
        return 1;
    }
    if (!rt_config_dir(dir, sizeof dir) || strlen(dir) + sizeof GAME_CONFIG + 2 >= n) return 0;
    snprintf(out, n, "%s/%s", dir, GAME_CONFIG);
    return 1;
}

/* The folder the launcher keeps its own files in: RecompLauncher's data folder when it runs us, else beside the
 * launcher's executable (macOS: ~/Library/Application Support/sh3-pc). */
static int launcher_data_dir(char *out, size_t n) {
    const char *data = getenv("RECOMPLAUNCHER_DATA");
    if (data && *data && strlen(data) < n) {
        snprintf(out, n, "%s", data);
        return 1;
    }
    return rt_config_dir(out, n);
}

/* The folder the launcher last used ("game=" on its own line, leading spaces and # comments allowed). */
static int saved_game(char *out, size_t n) {
    char cfg[600], line[600];
    if (!config_path(cfg, sizeof cfg)) return 0;
    FILE *f = fopen(cfg, "r");
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        char *p = line, *e;
        while (*p == ' ' || *p == '\t') p++;
        if (strncmp(p, "game", 4)) continue;
        p += 4;
        while (*p == ' ' || *p == '\t') p++;
        if (*p++ != '=') continue;
        while (*p == ' ' || *p == '\t') p++;
        e = p + strlen(p);
        while (e > p && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t')) *--e = 0;
        if (*p) {
            snprintf(out, n, "%s", p);
            fclose(f);
            return 1;
        }
    }
    fclose(f);
    return 0;
}

static void save_game(const char *dir) {
    char cfg[600], old[600];
    if (!config_path(cfg, sizeof cfg)) return;
    if (saved_game(old, sizeof old) && !strcmp(old, dir)) return;  /* already how it was */
    FILE *f = fopen(cfg, "w");
    if (!f) { rt_log("cannot write %s", cfg); return; }
    fprintf(f, "# written by the launcher: the folder holding sh3.exe and data/\ngame=%s\n", dir);
    fclose(f);
    rt_log("launcher: the game folder is %s (saved in %s)", dir, cfg);
}

#ifndef __SWITCH__
/* ---- the path a player gives --------------------------------------------------------------------------
 * The launcher is handed a path: the game's folder, the game's own sh3.exe, or the thing a player is most likely
 * to have - a disc. A disc is read far enough to say which release it is, because Silent Hill 3 for the
 * PlayStation 2 is a PlayStation 2 disc: MIPS code and the console's own data formats, which this recompilation of
 * the 2003 PC build cannot run. */

#define PATH_SEP(c) ((c) == '/' || (c) == 92)  /* a separator: slash, or backslash by its code */

static int is_file(const char *p) {
    stat_t st;
    return p && *p && stat(p, &st) == 0 && !S_ISDIR(st.st_mode);
}

/* The name at the end of a path. */
static const char *file_name(const char *p) {
    const char *s = p + strlen(p);
    while (s > p && !PATH_SEP(s[-1])) s--;
    return s;
}

static uint32_t le32(const unsigned char *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* A PlayStation 2 program: little-endian MIPS (e_machine at 18), which is what the console's ELFs are. */
static int mips_elf(const char *path) {
    unsigned char h[20];
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t n = fread(h, 1, sizeof h, f);
    fclose(f);
    return n == sizeof h && h[0] == 0x7F && h[1] == 'E' && h[2] == 'L' && h[3] == 'F' && h[18] == 8 && h[19] == 0;
}

/* ---- discs: ISO 9660 in 2048-byte sectors (.iso) or in the 2352-byte sectors of a .bin rip ---- */

typedef struct { FILE *f; long stride, data; } Disc;

static int disc_open(Disc *d, const char *path) {
    static const struct { long stride, data; } ways[] = {{2048, 0}, {2352, 16}, {2352, 24}};  /* .iso, Mode 1, Mode 2 */
    unsigned char v[8];
    d->f = fopen(path, "rb");
    if (!d->f) return 0;
    for (int i = 0; i < 3; i++) {
        d->stride = ways[i].stride;
        d->data = ways[i].data;
        if (!fseek(d->f, 16 * d->stride + d->data, SEEK_SET) && fread(v, 1, 8, d->f) == 8 && v[0] == 1 &&
            !memcmp(v + 1, "CD001", 5))
            return 1;  /* the primary volume descriptor, at sector 16 as the standard says */
    }
    fclose(d->f);
    d->f = NULL;
    return 0;
}

static int disc_read(Disc *d, uint32_t lba, void *buf, uint32_t len) {
    if (fseek(d->f, (long)lba * d->stride + d->data, SEEK_SET)) return 0;
    return fread(buf, 1, len, d->f) == len;
}

/* An ISO 9660 name without its ";1" version suffix. */
static int iso_name_is(const unsigned char *rec, const char *want) {
    int n = rec[32], w = (int)strlen(want);
    const char *s = (const char *)rec + 33;
    if (n >= 2 && s[n - 2] == ';') n -= 2;
    if (n != w) return 0;
    for (int i = 0; i < n; i++)
        if (tolower((unsigned char)s[i]) != tolower((unsigned char)want[i])) return 0;
    return 1;
}

/* A file in the disc's root directory: its first sector and its length. */
static int disc_file(Disc *d, const char *name, uint32_t *lba, uint32_t *len) {
    unsigned char pvd[2048], sec[2048];
    uint32_t dir_lba, dir_len;
    if (!disc_read(d, 16, pvd, sizeof pvd)) return 0;
    dir_lba = le32(pvd + 156 + 2);   /* the root directory record inside the volume descriptor */
    dir_len = le32(pvd + 156 + 10);
    for (uint32_t done = 0; done < dir_len && done < (1u << 20); done += 2048) {
        uint32_t n = dir_len - done < 2048 ? dir_len - done : 2048;
        if (!disc_read(d, dir_lba + done / 2048, sec, n)) return 0;
        for (uint32_t i = 0; i + 33 < n && sec[i];) {
            if (sec[i + 32] && iso_name_is(sec + i, name)) {
                *lba = le32(sec + i + 2);
                *len = le32(sec + i + 10);
                return 1;
            }
            i += sec[i];
        }
    }
    return 0;
}

/* The program the disc starts, from SYSTEM.CNF's "BOOT2 = cdrom0:\SLUS_206.22;1". */
static int disc_boot(Disc *d, char *out, size_t n) {
    unsigned char b[600];
    uint32_t lba, len;
    char *v, *e;
    if (!disc_file(d, "SYSTEM.CNF", &lba, &len)) return 0;
    if (len > sizeof b - 1) len = sizeof b - 1;
    if (!disc_read(d, lba, b, len)) return 0;
    b[len] = 0;
    if (!(v = strstr((char *)b, "BOOT")) || !(v = strchr(v, '='))) return 0;
    v++;
    while (*v == ' ' || *v == '\t') v++;
    if ((e = strchr(v, ':')) != NULL) v = e + 1;  /* drop "cdrom0:" */
    while (*v == '\\' || *v == '/') v++;
    for (e = v; *e && *e != ';' && *e != ' ' && *e != '\t' && *e != '\r' && *e != '\n'; e++) {}
    *e = 0;
    if (!*v) return 0;
    snprintf(out, n, "%s", v);
    return 1;
}

/* The image a .cue describes: its FILE line, made relative to the .cue itself. */
static int cue_image(const char *cue, char *out, size_t n) {
    char line[512];
    int ok = 0;
    FILE *f = fopen(cue, "r");
    while (f && !ok && fgets(line, sizeof line, f)) {
        char *p = line, *e;
        while (*p == ' ' || *p == '\t') p++;
        if (strncasecmp(p, "FILE", 4)) continue;
        p += 4;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '"') {
            if (!(e = strrchr(++p, '"'))) continue;
        } else if (!(e = strrchr(p, ' '))) continue;  /* FILE name BINARY */
        *e = 0;
        if (*p == '/' || *p == '\\' || (p[0] && p[1] == ':'))
            snprintf(out, n, "%s", p);  /* a cue with an absolute path is used as it is */
        else
            snprintf(out, n, "%.*s%s", (int)(file_name(cue) - cue), cue, p);
        ok = is_file(out);
    }
    if (f) fclose(f);
    return ok;
}

/* What to do instead, at the end of every refusal that has an answer. */
static const char *const ask_for_pc =
    "\n\nGive the port the game's sh3.exe, the folder that holds it, or a Silent Hill 3 disc.";

int rt_last_ps2;                 /* rt_game_path: the path was a PlayStation 2 disc or program */
int rt_last_pc;                  /* rt_game_path: the path was the PC installation disc */
char rt_ps2_path[700];           /* and where it is (the .bin for a .cue) */

/* The folder a path means, when it is the game: NULL, and `dir` holds the folder. Otherwise a sentence saying what
 * the path was instead - this is where the launcher's wording lives, for the command line, the picker and the
 * Options screen alike. The sentence sits in a buffer this function owns: it holds until the next call. */
#ifdef _WIN32
static int find_install(const char *root, int depth, char *out, size_t n);  /* defined with the .zip import below */
#endif

const char *rt_game_path(const char *given, char *dir, size_t n) {
    static char why[1200];
    char parent[700], image[700], boot[300];
    uint32_t lba, len;
    Disc d;
    rt_last_ps2 = 0;
    rt_last_pc = 0;
    rt_ps2_path[0] = 0;
    if (is_folder(given)) {
        if (game_folder(given)) {
            snprintf(dir, n, "%s", given);
            return NULL;
        }
#if !defined(_WIN32) && !defined(__SWITCH__)
        /* The folder picked can be the one the archive was unpacked into, with the install in a folder of its own:
         * the game folder inside it is the one meant. */
        if (find_game_below(given, 4, dir, n)) {
            rt_log("launcher: the game folder is %s (inside %s)", dir, given);
            return NULL;
        }
#elif defined(_WIN32)
        /* The same on Windows and under Wine: the folder above the install. */
        if (find_install(given, 0, dir, n)) {
            rt_log("launcher: the game folder is %s (inside %s)", dir, given);
            return NULL;
        }
#endif
        /* Which half of the install is missing, so the refusal says what to look for - and which folder the
         * dialog returned, if it was not the one the player had in mind. */
        int parts = folder_parts(given);
        const char *miss = parts == 1   ? "It has sh3.exe, but no data/ folder.\n\n"
                           : parts == 2 ? "It has a data/ folder, but no sh3.exe.\n\n"
                           : parts == 0 ? "It has neither sh3.exe nor a data/ folder.\n\n"
                                        : "";
        rt_log("launcher: not a game folder: %s (sh3.exe: %s, data/: %s)", given, parts & 1 ? "found" : "missing",
               parts & 2 ? "found" : "missing");
        snprintf(why, sizeof why, "That folder is not a Silent Hill 3 install:\n\n%s\n\n%s"
                                  "Pick the folder that directly holds sh3.exe and data/, or the folder above it.",
                 given, miss);
        return why;
    }
    if (!is_file(given)) {
        snprintf(why, sizeof why, "There is nothing at\n\n%s", given);
        return why;
    }
    /* The game's own executable, or a file from inside the install: the folder it is in is the game. */
    {
        const char *base = file_name(given);
        size_t k = (size_t)(base - given);
        if (k && k < sizeof parent) {
            memcpy(parent, given, k);
            parent[k] = 0;
            while (k > 1 && PATH_SEP(parent[k - 1]) && !(k == 3 && parent[1] == ':')) parent[--k] = 0;
            if (game_folder(parent)) {
                snprintf(dir, n, "%s", parent);
                return NULL;
            }
        }
    }
    if (mips_elf(given)) {
        rt_last_ps2 = 1;
        snprintf(rt_ps2_path, sizeof rt_ps2_path, "%s", given);
        snprintf(why, sizeof why, "That is a PlayStation 2 program (%s): MIPS code with the console's own data "
                                  "formats.\n\nThis port recompiles the 2003 PC release, so it cannot run it. Install "
                                  "the PC discs and give it the installed sh3.exe.", file_name(given));
        return why;
    }
    snprintf(image, sizeof image, "%s", given);
    {
        const char *dot = strrchr(given, '.');
        if (dot && !strcasecmp(dot + 1, "cue") && !cue_image(given, image, sizeof image)) {
            snprintf(why, sizeof why,
                     "The cue sheet\n\n%s\n\nnames a disc image that is not there. Keep the .bin and the .cue in "
                     "the same folder, with the .cue's FILE line matching the .bin's name; or give the port the .bin "
                     "itself.", given);
            return why;
        }
    }
    if (disc_open(&d, image)) {
        int ps2 = disc_boot(&d, boot, sizeof boot);
        int pc = !ps2 && (disc_file(&d, "SH3.EXE", &lba, &len) || disc_file(&d, "SETUP.EXE", &lba, &len));
        fclose(d.f);
        if (ps2) {
            rt_last_ps2 = 1;
            snprintf(rt_ps2_path, sizeof rt_ps2_path, "%s", image);
            snprintf(why, sizeof why, "That is Silent Hill 3 for the PlayStation 2: the disc starts %s, which is MIPS "
                                      "code with the console's own data formats.\n\nThis port recompiles the 2003 PC "
                                      "release, so it cannot run it. Install the PC discs and give it the installed "
                                      "sh3.exe, or the folder that holds it.", boot);
            return why;
        }
        if (pc) {
            rt_last_pc = 1;
            snprintf(why, sizeof why, "That is a Silent Hill 3 installation disc, not an installed copy.\n\n"
                                      "Install it (keep the Movies option: that is the FMVs), then give the port the "
                                      "folder that holds sh3.exe and data/.");
            return why;
        }
        snprintf(why, sizeof why, "That disc is not Silent Hill 3 (%s)%s", file_name(image), ask_for_pc);
        return why;
    }
    snprintf(why, sizeof why, "That file is not part of Silent Hill 3 (%s)%s", file_name(given), ask_for_pc);
    return why;
}

/* Says something in the log, and on screen when there is a screen for it. */
void rt_say(const char *text) {
    rt_log("%s", text);
#ifdef _WIN32
    win_message("Silent Hill 3", text);
#elif !defined(__SWITCH__) && !defined(__ANDROID__)
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Silent Hill 3", text, NULL);
#endif  /* Android has no native message box: the log line above is the record */
}

#ifdef _WIN32
/* PCSX2, the PlayStation 2 emulator: the usual install folders, then PATH. */
static int find_pcsx2(char *out, size_t n) {
    static const char *const exes[] = {"pcsx2-qt.exe", "pcsx2.exe"};
    static const char *const envs[] = {"LOCALAPPDATA", "ProgramFiles", "ProgramFiles(x86)"};
    static const char *const subs[] = {"\\Programs\\PCSX2\\", "\\PCSX2\\", "\\PCSX2\\"};
    char path[700];
    for (size_t e = 0; e < sizeof envs / sizeof *envs; e++) {
        const char *root = getenv(envs[e]);
        if (!root || !*root) continue;
        for (size_t x = 0; x < sizeof exes / sizeof *exes; x++) {
            snprintf(path, sizeof path, "%s%s%s", root, subs[e], exes[x]);
            if (is_file(path)) { snprintf(out, n, "%s", path); return 1; }
        }
    }
    for (size_t x = 0; x < sizeof exes / sizeof *exes; x++)
        if (SearchPathA(NULL, exes[x], NULL, (DWORD)n, out, NULL)) return 1;
    return 0;
}

static int launch_process(const char *exe, const char *arg) {
    char cmd[1500];
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    snprintf(cmd, sizeof cmd, "\"%s\" \"%s\"", exe, arg);
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return 0;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 1;
}
#endif

/* A PlayStation 2 disc or program cannot be run by this port, but PCSX2 can run it. Offer that instead of only
 * refusing, and answer on screen either way so the caller does not put up a second box. */
int rt_ps2_offer(const char *disc) {
#ifdef _WIN32
    char exe[700], text[1400];
    if (find_pcsx2(exe, sizeof exe)) {
        snprintf(text, sizeof text,
                 "That is Silent Hill 3 for the PlayStation 2 (%s).\n\n"
                 "sh3-pc recompiles the 2003 PC release, so it cannot run PS2 code. Open it in PCSX2 instead?",
                 file_name(disc));
        if (!win_confirm("Silent Hill 3", text)) return 1;
        if (launch_process(exe, disc)) {
            rt_log("launcher: opened %s in PCSX2 (%s)", disc, exe);
            return 2;
        }
        win_message("Silent Hill 3", "PCSX2 was found but could not be started.");
        return 1;
    }
    snprintf(text, sizeof text,
             "That is Silent Hill 3 for the PlayStation 2 (%s).\n\n"
             "This port recompiles the 2003 PC release, so it cannot run PS2 discs or programs. PCSX2 can: open "
             "pcsx2.net to download it?", file_name(disc));
    if (win_confirm("Silent Hill 3", text)) rt_open_url("https://pcsx2.net/");
    return 1;
#else
    (void)disc;
    return 0;
#endif
}

/* ---- starting the copy's own executable ------------------------------------------------------------
 * The release is the launcher-only build: the recompiled game code belongs to a build made from the player's
 * own sh3.exe, and no release can contain it. The imported Full-Rip has that sh3.exe in its folder, so the
 * honest fallback is to ask, then start it there. Nothing is copied or replaced. */
#if !defined(_WIN32) && !defined(__SWITCH__)
/* A program on PATH, found the way the shell would. */
static int in_path(const char *name, char *out, size_t n) {
    const char *path = getenv("PATH");
    char cand[1024];
    if (strchr(name, '/')) {  /* a full path, as the shell takes it */
        if (access(name, X_OK) != 0) return 0;
        snprintf(out, n, "%s", name);
        return 1;
    }
    if (!path) return 0;
    while (*path) {
        const char *end = strchr(path, ':');
        size_t len = end ? (size_t)(end - path) : strlen(path);
        if (len && len + strlen(name) + 2 < sizeof cand) {
            snprintf(cand, sizeof cand, "%.*s/%s", (int)len, path, name);
            if (access(cand, X_OK) == 0) {
                snprintf(out, n, "%s", cand);
                return 1;
            }
        }
        if (!end) break;
        path = end + 1;
    }
    return 0;
}

/* The game's process group while the launcher waits for it. SIGINT, SIGTERM and SIGHUP (Ctrl+C in the terminal the
 * AppImage or sh3 was started from, a closed terminal, `kill <launcher>`) go on to the whole group, so the game
 * and the Wine processes it started end too. Without it a hung Wine game outlives the launcher and stays on
 * screen. */
static volatile sig_atomic_t wait_game;
static volatile sig_atomic_t wait_stopped;
static int wait_by_key;  /* the stop key ended the game: what play_through logs after the run */

static void wait_stop_signal(int sig) {
    (void)sig;
    wait_stopped = 1;
    if (wait_game > 0) kill(-(pid_t)wait_game, SIGTERM);
}

#ifdef __linux__
/* ---- the stop key on X11: Options > Stop key, Ctrl+Alt+End by default -------------------------------------
 * The 2003 game under Wine can hang at its warning screen and leave no way to close it; the launcher stays up
 * for as long as the game runs, and while it waits it holds the stop key grabbed on the X display (XGrabKey).
 * A grabbed key goes to the grabbing program whatever window has the focus, so the combination reaches the
 * launcher even while the hung game's window is the one in front. Wine's windows are X11 windows (also on a
 * Wayland desktop, through XWayland), so the grab is expected to work while a Wine window has the focus; with no X display
 * at all - or a Wine that talks to Wayland directly - there is nothing to grab and the log says so. libX11 is
 * opened with dlopen and is not a link dependency: a desktop without it starts the game without the key, and
 * --stop from a terminal still works. */
typedef struct RtXDpy RtXDpy;
typedef struct {  /* the fields of XErrorEvent read here */
    int type;
    int pad;
    RtXDpy *display;
    unsigned long resourceid, serial;
    unsigned char error_code, request_code, minor_code;
} RtXError;
typedef int (*RtXErrFn)(RtXDpy *, RtXError *);

static RtXDpy *x_dpy;
static RtXErrFn x_prev_err;
static int x_err_ours, x_error, x_stop_kc;
static unsigned x_stop_mask;
static char x_stop_label[64];

static RtXDpy *(*x_open_display)(const char *);
static int (*x_close_display)(RtXDpy *);
static unsigned long (*x_string_to_keysym)(const char *);
static unsigned char (*x_keysym_to_keycode)(RtXDpy *, unsigned long);
static int (*x_grab_key)(RtXDpy *, int, unsigned, unsigned long, int, int, int);
static void (*x_ungrab_key)(RtXDpy *, int, unsigned, unsigned long);
static int (*x_next_event)(RtXDpy *, void *);
static int (*x_pending)(RtXDpy *);
static int (*x_sync)(RtXDpy *, int);
static unsigned long (*x_default_root)(RtXDpy *);
static int (*x_connection_number)(RtXDpy *);
static RtXErrFn (*x_set_error_handler)(RtXErrFn);

static int x_error_handler(RtXDpy *d, RtXError *ev) {
    (void)d;
    if (ev) x_error = ev->error_code;
    return 0;  /* not fatal: a key another program already holds must not end the launcher */
}

static int x_load(void) {
    void *h = dlopen("libX11.so.6", RTLD_NOW | RTLD_LOCAL);
    if (!h) h = dlopen("libX11.so", RTLD_NOW | RTLD_LOCAL);
    if (!h) return 0;
    *(void **)(&x_open_display) = dlsym(h, "XOpenDisplay");
    *(void **)(&x_close_display) = dlsym(h, "XCloseDisplay");
    *(void **)(&x_string_to_keysym) = dlsym(h, "XStringToKeysym");
    *(void **)(&x_keysym_to_keycode) = dlsym(h, "XKeysymToKeycode");
    *(void **)(&x_grab_key) = dlsym(h, "XGrabKey");
    *(void **)(&x_ungrab_key) = dlsym(h, "XUngrabKey");
    *(void **)(&x_next_event) = dlsym(h, "XNextEvent");
    *(void **)(&x_pending) = dlsym(h, "XPending");
    *(void **)(&x_sync) = dlsym(h, "XSync");
    *(void **)(&x_default_root) = dlsym(h, "XDefaultRootWindow");
    *(void **)(&x_connection_number) = dlsym(h, "XConnectionNumber");
    *(void **)(&x_set_error_handler) = dlsym(h, "XSetErrorHandler");
    return x_open_display && x_close_display && x_string_to_keysym && x_keysym_to_keycode && x_grab_key &&
           x_ungrab_key && x_next_event && x_pending && x_sync && x_default_root && x_connection_number &&
           x_set_error_handler;
}

static void stop_key_release(void) {
    if (x_dpy) {
        x_close_display(x_dpy);  /* the grab goes with the connection */
        x_dpy = NULL;
    }
    if (x_err_ours) {
        x_set_error_handler(x_prev_err);  /* SDL's own handler was there before: put it back */
        x_err_ours = 0;
    }
}

/* Grabs the key combination sh3.ini names (stop_key=); 1 when the stop key is held, and the log says what
 * happened either way. */
static int stop_key_grab(void) {
    char spec[48], xn[8];
    unsigned mods = 0;
    int key = 0, kc, r;
    if (!rt_ini_get("stop_key", spec, sizeof spec) || !spec[0]) snprintf(spec, sizeof spec, "%s", RT_STOP_DEFAULT);
    r = rt_stop_key_parse(spec, &mods, &key);
    if (r < 0) {
        rt_log("launcher: stop_key=%s in sh3.ini is not understood: using %s", spec, RT_STOP_DEFAULT);
        r = rt_stop_key_parse(RT_STOP_DEFAULT, &mods, &key);
    }
    if (r == 0) {
        rt_log("launcher: stop key off (stop_key=off in sh3.ini): the game runs without it");
        return 0;
    }
    rt_stop_key_name(mods, key, x_stop_label, sizeof x_stop_label);
    if (!x_load()) {
        rt_log("launcher: stop key %s: libX11 is not here, so the game runs without it", x_stop_label);
        return 0;
    }
    x_dpy = x_open_display(NULL);
    if (!x_dpy) {
        rt_log("launcher: stop key %s: no X display, so the game runs without it", x_stop_label);
        return 0;
    }
    rt_stop_key_xname(key, xn, sizeof xn);
    kc = (int)x_keysym_to_keycode(x_dpy, x_string_to_keysym(xn));
    if (!kc) {
        rt_log("launcher: stop key %s is not on this keyboard, so the game runs without it", x_stop_label);
        stop_key_release();
        return 0;
    }
    unsigned m = 0;
    if (mods & RT_STOP_CTRL) m |= 4;    /* ControlMask */
    if (mods & RT_STOP_ALT) m |= 8;     /* Mod1Mask: Alt on the usual layouts */
    if (mods & RT_STOP_SHIFT) m |= 1;   /* ShiftMask */
    if (mods & RT_STOP_SUPER) m |= 64;  /* Mod4Mask: Super */
    static const unsigned locks[4] = {0, 2, 16, 18};  /* neither, CapsLock, NumLock, both */
    unsigned long root = x_default_root(x_dpy);
    x_error = 0;
    x_prev_err = x_set_error_handler(x_error_handler);
    x_err_ours = 1;
    for (int i = 0; i < 4; i++) x_grab_key(x_dpy, kc, m | locks[i], root, 0, 1, 1);
    x_sync(x_dpy, 0);
    if (x_error) {
        /* BadAccess: another program (the desktop's own shortcut, usually) already holds the combination. */
        for (int i = 0; i < 4; i++) x_ungrab_key(x_dpy, kc, m | locks[i], root);
        x_sync(x_dpy, 0);
        stop_key_release();
        rt_log("launcher: stop key %s belongs to another program, so the game runs without it", x_stop_label);
        return 0;
    }
    x_stop_kc = kc;
    x_stop_mask = m;
    rt_log("launcher: stop key %s ends the game if it stops answering", x_stop_label);
    return 1;
}

/* Waits up to ms milliseconds for the stop key; 1 when it was pressed. The other X events on the connection
 * (the key's release, keyboard map notices) are read and dropped. */
static int stop_key_poll(int ms) {
    if (!x_dpy) return 0;
    if (!x_pending(x_dpy)) {
        struct pollfd pfd;
        pfd.fd = x_connection_number(x_dpy);
        pfd.events = POLLIN;
        pfd.revents = 0;
        if (poll(&pfd, 1, ms) <= 0) return 0;
    }
    union {
        long pad[24];  /* XEvent: 24 longs on 64-bit Xlib */
        struct {
            int type, pad0;
            unsigned long serial;
            int send_event, pad1;
            RtXDpy *display;
            unsigned long window, root, subwindow, time;
            int x, y, x_root, y_root;
            unsigned state, keycode;
            int same_screen;
        } key;
    } ev;
    while (x_pending(x_dpy)) {
        x_next_event(x_dpy, &ev);
        if (ev.key.type == 2 && (int)ev.key.keycode == x_stop_kc &&
            (ev.key.state & ~(unsigned)(2 | 16)) == x_stop_mask) {
            stop_key_release();
            return 1;
        }
    }
    return 0;
}
#endif /* __linux__ */

/* A program and its arguments, run from cwd, waited for: its exit code, or -1 when it could not start. Each child
 * gets a process group of its own. game=1 is the copy's own sh3.exe: its group is recorded in game.pid, the
 * launcher's signals end it, and a stop signal gets the group SIGTERM, then SIGKILL after two seconds, since a
 * hung game does not answer the first. `--stop` (stop_game below) ends the same group from another terminal. The
 * handlers go in before fork(), so Ctrl+C or a closed terminal in that gap still ends the child. On Linux the stop
 * key is grabbed for the run (stop_key_grab above) and a press ends the game the same way. */
static int run_wait(char *const argv[], const char *cwd, int game) {
    struct sigaction sa, old_int, old_term, old_hup;
    char pidfile[1200] = "", dir[700];
    int have_pidfile = 0, have_sig = 0, key_watch = 0;
    if (game) {
        wait_stopped = 0;
        wait_by_key = 0;
        memset(&sa, 0, sizeof sa);
        sa.sa_handler = wait_stop_signal;
        sigemptyset(&sa.sa_mask);
        sigaction(SIGINT, &sa, &old_int);
        sigaction(SIGTERM, &sa, &old_term);
        sigaction(SIGHUP, &sa, &old_hup);
        have_sig = 1;
    }
    pid_t p = fork();
    if (p < 0) {
        if (have_sig) {
            sigaction(SIGINT, &old_int, NULL);
            sigaction(SIGTERM, &old_term, NULL);
            sigaction(SIGHUP, &old_hup, NULL);
        }
        return -1;
    }
    if (p == 0) {
        setpgid(0, 0);
        if (cwd && *cwd && chdir(cwd)) _exit(127);
        execvp(argv[0], argv);
        _exit(127);
    }
    setpgid(p, p);  /* the child does this too: whichever runs first */
    if (game) {
        wait_game = p;
        if (launcher_data_dir(dir, sizeof dir)) {
            snprintf(pidfile, sizeof pidfile, "%s/game.pid", dir);
            FILE *f = fopen(pidfile, "w");
            if (f) {
                fprintf(f, "%ld\n", (long)p);
                have_pidfile = fclose(f) == 0;
            }
        }
        rt_log("launcher: game process id %ld; to stop a hung game run this launcher with --stop (or kill -9 -%ld)",
               (long)p, (long)p);
#ifdef __linux__
        key_watch = stop_key_grab();  /* after the fork, with the signal handlers already in place */
#endif
    }
    int st = 0, stop = 0;
    for (;;) {
        /* A game run polls: waitpid does not block while the stop key is held or a stop signal has come, and
         * the wait between polls is where the stop key is listened for. Without either, or without a game,
         * waitpid blocks until the child ends or a signal interrupts it. */
        pid_t r = waitpid(p, &st, (game && (key_watch || wait_stopped || stop)) ? WNOHANG : 0);
        if (r == p) break;
        if (r < 0) {
            if (errno == EINTR) continue;
            st = 0;
            break;
        }
        if (wait_stopped) stop = 1;
#ifdef __linux__
        if (!stop && key_watch && stop_key_poll(100)) {
            stop = 1;
            wait_by_key = 1;
            rt_log("launcher: stop key %s pressed: ending the game", x_stop_label);
        }
#endif
        if (stop) {
            /* A stop signal (one in the gap after fork() was not sent on by the handler yet) or the stop key:
             * SIGTERM, two seconds for the group to go, then SIGKILL, reaping the child here. */
            kill(-p, SIGTERM);
            for (int i = 0; i < 20 && waitpid(p, &st, WNOHANG) == 0; i++) usleep(100000);
            if (waitpid(p, &st, WNOHANG) == 0) {
                kill(-p, SIGKILL);
                while (waitpid(p, &st, 0) < 0 && errno == EINTR) {}
            }
            break;
        }
    }
#ifdef __linux__
    if (key_watch) stop_key_release();  /* nothing left to listen for: the grab goes back */
#endif
    if (have_sig) {
        if (wait_stopped || wait_by_key) kill(-p, SIGKILL);  /* stragglers a stopped Wine game left in its group */
        wait_game = 0;
        sigaction(SIGINT, &old_int, NULL);
        sigaction(SIGTERM, &old_term, NULL);
        sigaction(SIGHUP, &old_hup, NULL);
    }
    if (have_pidfile) remove(pidfile);
    return WIFEXITED(st) ? WEXITSTATUS(st) : 1;
}

/* 1 while any process is in the group; EPERM counts as alive. */
static int group_alive(long pid) {
    if (pid <= 1) return 0;
    return kill(-(pid_t)pid, 0) == 0 || errno != ESRCH;
}

/* `--stop`: ends the game a launcher started and left running, from another terminal (AppImage --stop). Reads the
 * process group from game.pid in the launcher's settings folder, sends SIGTERM, waits two seconds, then
 * SIGKILL. 0 when the game is stopped or there was none, 1 when it did not stop. */
static int stop_game(void) {
    char dir[700], pidfile[1200];
    long pid = 0;
    if (!launcher_data_dir(dir, sizeof dir)) {
        printf("Silent Hill 3: no settings folder, so there is no game to stop.\n");
        return 0;
    }
    snprintf(pidfile, sizeof pidfile, "%s/game.pid", dir);
    FILE *f = fopen(pidfile, "r");
    if (f) {
        if (fscanf(f, "%ld", &pid) != 1) pid = 0;
        fclose(f);
    }
    /* The game child leads its own process group (run_wait): a number without a group of its own is a stale
     * file, and signalling it could hit an unrelated process. */
    if (pid <= 1 || getpgid((pid_t)pid) != (pid_t)pid || !group_alive(pid)) {
        printf("Silent Hill 3: no game from this launcher is running.\n");
        remove(pidfile);
        return 0;
    }
    printf("Silent Hill 3: stopping the game (process %ld)...\n", pid);
    fflush(stdout);
    kill(-(pid_t)pid, SIGTERM);
    for (int i = 0; i < 20 && group_alive(pid); i++) usleep(100000);
    if (group_alive(pid)) {
        kill(-(pid_t)pid, SIGKILL);
        usleep(100000);
    }
    remove(pidfile);
    if (group_alive(pid)) {
        printf("Silent Hill 3: the game (process %ld) did not stop.\n", pid);
        return 1;
    }
    printf("Silent Hill 3: the game is stopped.\n");
    return 0;
}

/* The picker runs on the system's own libraries: LD_LIBRARY_PATH (set by AppRun to the AppImage's usr/lib, for
 * SDL2 and its helpers) and LD_PRELOAD are left out of its environment. A picker is the desktop's GTK or Qt
 * program, built against that system's libraries, which on a rolling distribution are newer than the ones bundled
 * here for the port; loading the bundled ones into it makes the dialog fail or misbehave. The environment is built
 * before fork(), so the child only makes async-signal-safe calls. */
extern char **environ;
static char **picker_env(void) {
    static char *env[512];
    static int ready;
    if (!ready) {
        size_t i = 0;
        for (char **e = environ; *e && i + 1 < sizeof env / sizeof *env; e++) {
            if (!strncmp(*e, "LD_LIBRARY_PATH=", 16) || !strncmp(*e, "LD_PRELOAD=", 11)) continue;
            env[i++] = *e;
        }
        env[i] = NULL;
        ready = 1;
    }
    return env;
}

/* %XX escapes decoded from src into dst, n bytes at most with the terminator; 1 when all of src fit. dst can be
 * inside src: a decoded byte never needs more room than the escape it comes from. */
static int pct_decode(char *dst, size_t n, const char *src) {
    char *o = dst;
    while (*src && o < dst + n - 1) {
        if (*src == '%' && isxdigit((unsigned char)src[1]) && isxdigit((unsigned char)src[2])) {
            int hi = tolower((unsigned char)src[1]), lo = tolower((unsigned char)src[2]);
            *o++ = (char)((hi <= '9' ? hi - '0' : hi - 'a' + 10) << 4 | (lo <= '9' ? lo - '0' : lo - 'a' + 10));
            src += 3;
        } else
            *o++ = *src++;
    }
    *o = 0;
    return !*src;
}

/* One line of a picker's output made into a path: surrounding blanks and quotes are dropped, and a file:// URI is
 * turned into the local path it names, with %20 and the like decoded. A plain path is kept as it is first, so a
 * folder whose own name holds a % is still found; only when that path is not there is the percent-encoding tried. */
static void picker_line(char *s, size_t n) {
    size_t l = strlen(s);
    while (l && (s[l - 1] == '\n' || s[l - 1] == '\r' || s[l - 1] == ' ' || s[l - 1] == '\t')) s[--l] = 0;
    char *p = s;
    while (*p == ' ' || *p == '\t') p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    l = strlen(s);
    if (l >= 2 && ((s[0] == '"' && s[l - 1] == '"') || (s[0] == '\'' && s[l - 1] == '\''))) {
        memmove(s, s + 1, l - 1);
        s[l - 2] = 0;
    }
    l = strlen(s);
    while (l > 1 && s[l - 1] == '/') s[--l] = 0;  /* a trailing slash: POSIX path of ... in AppleScript prints one */
    if (!strncasecmp(s, "file://", 7)) {
        char *q = s + 7;
        while (*q && *q != '/') q++;  /* file://host/path: the path starts at the first slash */
        pct_decode(s, n, q);
        return;
    }
    if (strchr(s, '%') && !is_folder(s)) {
        char dec[760];
        if (n <= sizeof dec && pct_decode(dec, sizeof dec, s) && is_folder(dec)) snprintf(s, n, "%s", dec);
    }
}

/* A picker program (zenity, kdialog, yad, qarma or matedialog): it prints the chosen folder on stdout. Every line
 * is read, so a warning printed before the path does not hide it: the first line that names an existing folder
 * wins, and when none does, the first line it printed is passed on for the refusal message to name. Zero when the
 * dialog was cancelled or closed, and out is empty. */
static int run_chooser(char *const argv[], char *out, size_t n) {
    int fd[2];
    pid_t p;
    int got = 0;
    out[0] = 0;
    if (pipe(fd)) return 0;
    char **env = picker_env();
    p = fork();
    if (p < 0) { close(fd[0]); close(fd[1]); return 0; }
    if (p == 0) {
        close(fd[0]);
        dup2(fd[1], 1);
        close(fd[1]);
        execve(argv[0], argv, env);
        _exit(127);
    }
    close(fd[1]);
    FILE *f = fdopen(fd[0], "r");
    if (f) {
        char line[760], first[700] = "";
        while (fgets(line, sizeof line, f)) {
            picker_line(line, sizeof line);
            if (!line[0]) continue;
            if (!first[0]) snprintf(first, sizeof first, "%s", line);
            if (is_folder(line)) {
                snprintf(out, n, "%s", line);
                got = 1;
                break;
            }
        }
        if (!got && first[0]) {
            snprintf(out, n, "%s", first);
            got = 1;
        }
        fclose(f);
    } else
        close(fd[0]);
    int st = 0;
    while (waitpid(p, &st, 0) < 0 && errno == EINTR) {}
    return got;
}

/* The folder dialogs of the system: on Linux a desktop may have zenity (GNOME, Xfce, Cinnamon and most others),
 * kdialog (KDE), yad, and qarma and matedialog, which take zenity's options; macOS has osascript, which runs the
 * system's own folder dialog. */
#ifdef __APPLE__
static const char *const picker_tools[] = {"osascript"};
#else
static const char *const picker_tools[] = {"zenity", "kdialog", "yad", "qarma", "matedialog"};
#endif

static int have_picker(void) {
    char exe[1024];
    for (size_t i = 0; i < sizeof picker_tools / sizeof *picker_tools; i++)
        if (in_path(picker_tools[i], exe, sizeof exe)) return 1;
    return 0;
}

/* A picker is a program that prints the chosen folder on stdout: the desktop's dialog on Linux, or osascript
 * (AppleScript, which runs the system's folder dialog) on macOS. None installed: no dialog, and the caller looks in
 * the usual places or says how to give the folder. */
#ifdef __APPLE__
/* choose folder: osascript prints the folder as a POSIX path (with a trailing slash), nothing when cancelled. The
 * folder the dialog opens at is passed as an argument, so a path with quotes or backslashes needs no escaping. */
#define APPLE_CHOOSE_SCRIPT                                                                                         \
    "on run argv\n"                                                                                                 \
    "  set p to \"Where is Silent Hill 3? Pick the folder that holds sh3.exe and data/\"\n"                         \
    "  if (count of argv) > 0 then\n"                                                                               \
    "    set f to choose folder with prompt p default location (POSIX file (item 1 of argv))\n"                    \
    "  else\n"                                                                                                      \
    "    set f to choose folder with prompt p\n"                                                                    \
    "  end if\n"                                                                                                    \
    "  return POSIX path of f\n"                                                                                    \
    "end run"
#endif
int rt_pick_game_folder(const char *start, char *out, size_t n) {
    static const char *const title = "Where is Silent Hill 3? Pick the folder that holds sh3.exe and data/";
    const char *at = start && *start ? start : getenv("HOME");
    char exe[1024], pick[760];
    if (!out || n < 2) return 0;
    out[0] = 0;
#ifdef __APPLE__
    (void)title;
    (void)pick;
#endif
    for (size_t i = 0; i < sizeof picker_tools / sizeof *picker_tools; i++) {
        const char *tool = picker_tools[i];
        if (!in_path(tool, exe, sizeof exe)) continue;
        char *argv[10];
        int a = 0;
        argv[a++] = exe;
#ifdef __APPLE__
        argv[a++] = (char *)"-e";
        argv[a++] = (char *)APPLE_CHOOSE_SCRIPT;
        if (at && *at && is_folder(at)) argv[a++] = (char *)at;  /* default location: an existing folder only */
#else
        if (!strcmp(tool, "yad")) {
            argv[a++] = (char *)"--file";
            argv[a++] = (char *)"--directory";
            argv[a++] = (char *)"--title=Where is Silent Hill 3? Pick the folder that holds sh3.exe and data/";
            if (at && *at) argv[a++] = (char *)at;
        } else if (!strcmp(tool, "kdialog")) {
            argv[a++] = (char *)"--title";
            argv[a++] = (char *)title;
            argv[a++] = (char *)"--getexistingdirectory";
            argv[a++] = (char *)(at && *at ? at : ".");
        } else {  /* zenity, qarma and matedialog */
            argv[a++] = (char *)"--file-selection";
            argv[a++] = (char *)"--directory";
            argv[a++] = (char *)"--title=Where is Silent Hill 3? Pick the folder that holds sh3.exe and data/";
            if (at && *at) {
                snprintf(pick, sizeof pick, "--filename=%s/", at);
                argv[a++] = pick;
            }
        }
#endif
        argv[a] = NULL;
        if (run_chooser(argv, out, n)) {
            rt_log("launcher: picked %s (with %s)", out, tool);
            return 1;
        }
        out[0] = 0;
    }
#ifdef __APPLE__
    rt_log("launcher: no folder dialog: osascript is missing");
#else
    rt_log("launcher: no folder dialog: zenity, kdialog, yad, qarma and matedialog are all missing");
#endif
    return 0;
}

#ifndef __ANDROID__
/* Where the game may be without a dialog. Beside the AppImage (AppRun passes its folder in SH3_APPIMAGE_DIR),
 * where it was started from (SH3_LAUNCH_DIR) and on macOS beside sh3-pc.app, up to four folders down. wide adds
 * the usual download and game folders and the folder the 2003 installer makes under Wine, Steam's Proton (and
 * Lutris's own Wine prefixes; on macOS CrossOver's and Whisky's bottles). Only a folder that holds sh3.exe and
 * data/ counts: 1 and the folder in out when found. */
static int auto_game_dir(char *out, size_t n, int wide) {
    char p[900];
    const char *appdir = getenv("SH3_APPIMAGE_DIR"), *launch = getenv("SH3_LAUNCH_DIR"), *home = getenv("HOME");
    if (appdir && *appdir && find_game_below(appdir, 4, out, n)) return 1;
    if (launch && *launch && find_game_below(launch, 4, out, n)) return 1;
#ifdef __APPLE__
    /* Beside the .app: a game folder unpacked next to sh3-pc.app is found as the AppImage's is beside it. port_dir
     * is .../sh3-pc.app/Contents/MacOS, so the folder that holds the .app is three levels up. */
    if (port_dir(p, sizeof p)) {
        char *s = strstr(p, ".app/Contents/MacOS");
        if (s && !s[19]) {
            *s = 0;
            if ((s = strrchr(p, '/')) != NULL) {
                *s = 0;
                if (find_game_below(p, 4, out, n)) return 1;
            }
        }
    }
#endif
    if (!wide || !home || !*home) return 0;
    static const char *const under_home[] = {"Downloads", "Desktop", "Documents", "Games"};
    for (size_t i = 0; i < sizeof under_home / sizeof *under_home; i++) {
        if (snprintf(p, sizeof p, "%s/%s", home, under_home[i]) < (int)sizeof p && find_game_below(p, 4, out, n))
            return 1;
    }
    static const char *const wine[] = {
        "%s/.wine/drive_c/Program Files (x86)/KONAMI/SILENT HILL 3",
        "%s/.wine/drive_c/Program Files/KONAMI/SILENT HILL 3",
        "%s/.wine/drive_c/KONAMI/SILENT HILL 3",
    };
    for (size_t i = 0; i < sizeof wine / sizeof *wine; i++) {
        if (snprintf(p, sizeof p, wine[i], home) < (int)sizeof p && find_game_below(p, 2, out, n)) return 1;
    }
    static const char *const prefixes[] = {
#ifdef __APPLE__
        /* CrossOver bottles and Whisky bottles; Wine's own ~/.wine is in wine[] above. */
        "%s/Library/Application Support/CrossOver/Bottles/*/drive_c/Program Files (x86)/KONAMI/SILENT HILL 3",
        "%s/Library/Application Support/CrossOver/Bottles/*/drive_c/Program Files/KONAMI/SILENT HILL 3",
        "%s/Library/Application Support/CrossOver/Bottles/*/drive_c/KONAMI/SILENT HILL 3",
        "%s/Library/Containers/com.isaacmarovitz.Whisky/Data/Library/Application Support/com.isaacmarovitz.Whisky/Bottles/*/drive_c/Program Files (x86)/KONAMI/SILENT HILL 3",
        "%s/Library/Containers/com.isaacmarovitz.Whisky/Data/Library/Application Support/com.isaacmarovitz.Whisky/Bottles/*/drive_c/Program Files/KONAMI/SILENT HILL 3",
#else
        "%s/.local/share/Steam/steamapps/compatdata/*/pfx/drive_c/Program Files (x86)/KONAMI/SILENT HILL 3",
        "%s/.local/share/Steam/steamapps/compatdata/*/pfx/drive_c/Program Files/KONAMI/SILENT HILL 3",
        "%s/.steam/steam/steamapps/compatdata/*/pfx/drive_c/Program Files (x86)/KONAMI/SILENT HILL 3",
        "%s/.steam/steam/steamapps/compatdata/*/pfx/drive_c/Program Files/KONAMI/SILENT HILL 3",
        "%s/Games/*/drive_c/Program Files (x86)/KONAMI/SILENT HILL 3",
        "%s/Games/*/drive_c/Program Files/KONAMI/SILENT HILL 3",
#endif
    };
    for (size_t i = 0; i < sizeof prefixes / sizeof *prefixes; i++) {
        glob_t g;
        snprintf(p, sizeof p, prefixes[i], home);
        if (glob(p, 0, NULL, &g) == 0) {
            for (size_t k = 0; k < g.gl_pathc; k++)
                if (find_game_below(g.gl_pathv[k], 2, out, n)) {
                    globfree(&g);
                    return 1;
                }
            globfree(&g);
        }
    }
    return 0;
}
#endif  /* !__ANDROID__: Android has no desktop game folders to search, and glob only from API 28 */

#if !defined(__APPLE__) && !defined(__ANDROID__)
/* The player's Steam Proton: the Proton in the Steam library, or one added under compatibilitytools.d. Packages
 * put Proton in the system's compatibilitytools.d too: CachyOS's proton-cachyos-native and proton-cachyos-slr
 * install into /usr/share/steam/compatibilitytools.d. The launcher runs "proton run" itself, outside Steam
 * and its Linux Runtime, so among system packages the host-native build is preferred: the -slr one is built
 * for Steam's runtime. */
static int find_proton(char *out, size_t n) {
    static const char *const home_pats[] = {
        "/.steam/steam/steamapps/common/Proton*/proton",
        "/.local/share/Steam/steamapps/common/Proton*/proton",
        "/.steam/root/compatibilitytools.d/*/proton",
        "/.local/share/Steam/compatibilitytools.d/*/proton",
        "/.var/app/com.valvesoftware.Steam/.local/share/Steam/steamapps/common/Proton*/proton",
        "/.var/app/com.valvesoftware.Steam/.local/share/Steam/compatibilitytools.d/*/proton",
    };
    static const char *const sys_pats[] = {
        "/usr/share/steam/compatibilitytools.d/*/proton",
        "/usr/local/share/steam/compatibilitytools.d/*/proton",
        "/usr/share/steam/steamapps/common/Proton*/proton",
    };
    const char *home = getenv("HOME");
    for (int s = 0; s < 2; s++) {
        const char *const *pats = s ? sys_pats : home_pats;
        size_t count = s ? sizeof sys_pats / sizeof *sys_pats : sizeof home_pats / sizeof *home_pats;
        if (!s && (!home || !*home)) continue;
        for (size_t i = 0; i < count; i++) {
            char pat[1024];
            glob_t g;
            if (s) snprintf(pat, sizeof pat, "%s", pats[i]);
            else snprintf(pat, sizeof pat, "%s%s", home, pats[i]);
            if (glob(pat, 0, NULL, &g) == 0 && g.gl_pathc) {
                size_t pick = 0;
                int best = -1;
                for (size_t k = 0; k < g.gl_pathc; k++) {
                    /* Proton Experimental is the usual default when several are in Steam; among the system
                     * packages, CachyOS's host-native build. */
                    int score = strstr(g.gl_pathv[k], "Experimental") ? 2
                              : s && strstr(g.gl_pathv[k], "proton-cachyos-native") ? 1 : 0;
                    if (score > best) best = score, pick = k;
                }
                snprintf(out, n, "%s", g.gl_pathv[pick]);
                globfree(&g);
                return 1;
            }
            globfree(&g);
        }
    }
    return 0;
}
#endif /* !__APPLE__ */

#ifdef __APPLE__
/* Wine on macOS: on PATH, or in the application bundles the WineHQ casks install (Wine Stable, Wine Devel, Wine
 * Staging), in /Applications or in the user's own ~/Applications. */
static int apple_wine(char *out, size_t n) {
    if (in_path("wine", out, n) || in_path("wine64", out, n) || in_path("wine-stable", out, n)) return 1;
    static const char *const apps[] = {"Wine Stable.app", "Wine Devel.app", "Wine Staging.app"};
    const char *home = getenv("HOME");
    for (int where = 0; where < 2; where++) {
        char root[900], p[1200];
        if (where == 0) snprintf(root, sizeof root, "/Applications");
        else if (home && *home) snprintf(root, sizeof root, "%s/Applications", home);
        else continue;
        for (size_t a = 0; a < sizeof apps / sizeof *apps; a++)
            for (int w = 0; w < 2; w++) {
                snprintf(p, sizeof p, "%s/%s/Contents/Resources/wine/bin/%s", root, apps[a], w ? "wine64" : "wine");
                if (is_file(p) && access(p, X_OK) == 0) {
                    snprintf(out, n, "%s", p);
                    return 1;
                }
            }
    }
    return 0;
}
#endif

/* The registry entries the 2003 sh3.exe reads to find its folder, written with the runner's own reg.exe. */
static void write_wine_registry(const char *runner, int proton, const char *dir) {
    static const char *const keys[] = {"HKLM\\SOFTWARE\\WOW6432Node\\KONAMI\\SILENT HILL 3",
                                       "HKLM\\SOFTWARE\\KONAMI\\SILENT HILL 3"};
    static const char *const names[] = {"movie", "sound", "data", "installdir", "save"};
    char root[700], save[700];
    snprintf(root, sizeof root, "%s\\", dir);
    snprintf(save, sizeof save, "%s\\savedata\\", dir);
    for (int k = 0; k < 2; k++)
        for (int v = 0; v < 5; v++) {
            const char *val = v == 4 ? save : root;
            char *argv[16];
            int a = 0;
            argv[a++] = (char *)runner;
            if (proton) argv[a++] = "run";
            argv[a++] = "reg";
            argv[a++] = "add";
            argv[a++] = (char *)keys[k];
            argv[a++] = "/v";
            argv[a++] = (char *)names[v];
            argv[a++] = "/t";
            argv[a++] = "REG_SZ";
            argv[a++] = "/d";
            argv[a++] = (char *)val;
            argv[a++] = "/f";
            argv[a] = NULL;
            (void)run_wait(argv, NULL, 0);
        }
}
#endif

static int same_path(const char *a, const char *b) {
    char x[700], y[700];
    size_t i;
    snprintf(x, sizeof x, "%s", a);
    snprintf(y, sizeof y, "%s", b);
    for (i = 0; x[i]; i++) if (x[i] == '/') x[i] = '\\';
    for (i = 0; y[i]; i++) if (y[i] == '/') y[i] = '\\';
    return !strcasecmp(x, y);
}

#ifdef _WIN32
/* ---- the copy's own sh3.exe and Windows' idea of where it is -------------------------------------------
 * The 2003 game asks the registry where it was installed and refuses to start without an answer ("The game is
 * not installed properly"). A Full-Rip is a copied install, so those entries do not exist and the game's own
 * sh3.exe stops on that box. HKCU is what Steam006's fix reads; HKLM\SOFTWARE\WOW6432Node is what the unpatched
 * game reads, and writing it needs the permission prompt. */
static const char *const sh3_reg_sub = "SOFTWARE\\WOW6432Node\\KONAMI\\SILENT HILL 3";
static const char *const sh3_reg_sub32 = "SOFTWARE\\KONAMI\\SILENT HILL 3";

static void reg_write(HKEY root, const char *sub, const char *name, const char *val) {
    HKEY k;
    DWORD disp;
    if (RegCreateKeyExA(root, sub, 0, NULL, 0, KEY_SET_VALUE, NULL, &k, &disp) != ERROR_SUCCESS) return;
    RegSetValueExA(k, name, 0, REG_SZ, (const BYTE *)val, (DWORD)strlen(val) + 1);
    RegCloseKey(k);
}

/* movie, sound, data, save and installdir, as the installer wrote them: the folder with a trailing backslash,
 * and savedata\ under it. HKCU is harmless when the copy's exe ignores it. */
static void write_user_registry(const char *dir) {
    char root[700], save[700];
    snprintf(root, sizeof root, "%s\\", dir);
    snprintf(save, sizeof save, "%s\\savedata\\", dir);
    reg_write(HKEY_CURRENT_USER, "Software\\KONAMI\\SILENT HILL 3", "movie", root);
    reg_write(HKEY_CURRENT_USER, "Software\\KONAMI\\SILENT HILL 3", "sound", root);
    reg_write(HKEY_CURRENT_USER, "Software\\KONAMI\\SILENT HILL 3", "data", root);
    reg_write(HKEY_CURRENT_USER, "Software\\KONAMI\\SILENT HILL 3", "save", save);
    reg_write(HKEY_CURRENT_USER, "Software\\KONAMI\\SILENT HILL 3", "installdir", root);
}

static int reg_read(HKEY root, const char *sub, const char *name, char *out, DWORD n) {
    HKEY k;
    DWORD type, sz = n;
    out[0] = 0;
    if (RegOpenKeyExA(root, sub, 0, KEY_QUERY_VALUE, &k) != ERROR_SUCCESS) return 0;
    int ok = RegQueryValueExA(k, name, NULL, &type, (BYTE *)out, &sz) == ERROR_SUCCESS && type == REG_SZ;
    RegCloseKey(k);
    return ok;
}

/* Does the entry name this folder? Trailing backslashes and case do not count. */
static int same_install_dir(const char *a, const char *b) {
    char x[700], y[700];
    snprintf(x, sizeof x, "%s", a);
    snprintf(y, sizeof y, "%s", b);
    for (size_t i = 0; x[i]; i++) if (x[i] == '/') x[i] = '\\';
    for (size_t i = 0; y[i]; i++) if (y[i] == '/') y[i] = '\\';
    for (size_t i = strlen(x); i && (x[i - 1] == '\\' || x[i - 1] == '/');) x[--i] = 0;
    for (size_t i = strlen(y); i && (y[i - 1] == '\\' || y[i - 1] == '/');) y[--i] = 0;
    return !strcasecmp(x, y);
}

/* Wine and Proton: ntdll exports wine_get_version, and HKLM is the prefix's own registry, not the system's. */
static int on_wine(void) {
    static int known = -1;
    if (known < 0) {
        HMODULE n = GetModuleHandleA("ntdll.dll");
        known = n && GetProcAddress(n, "wine_get_version") ? 1 : 0;
    }
    return known;
}

static int registry_ready(const char *dir) {
    char v[700];
    /* Testing: stands in for the machine entry, which takes an administrator prompt to write (tests/play_e2e.sh). */
    if (getenv("SH3_REGISTRY_READY")) return 1;
    if (reg_read(HKEY_LOCAL_MACHINE, sh3_reg_sub, "installdir", v, sizeof v) && same_install_dir(v, dir)) return 1;
    if (reg_read(HKEY_LOCAL_MACHINE, sh3_reg_sub32, "installdir", v, sizeof v) && same_install_dir(v, dir)) return 1;
    return 0;  /* HKCU is only what a patched exe reads: it does not satisfy the unpatched game */
}

/* A .reg for both HKLM views, imported by regedit with the permission prompt (one prompt for every value). */
static int write_machine_registry(const char *dir, char *err, size_t en) {
    char tmp[700], file[800], root[700], save[700], esc_root[1400], esc_save[1400];
    DWORD n;
    /* Testing: stands in for regedit, which would show the permission prompt (tests/play_e2e.sh). */
    if (getenv("SH3_REGISTRY_STUB")) {
        rt_log("launcher: SH3_REGISTRY_STUB: the registry entry for %s was not really written", dir);
        return 1;
    }
    n = GetTempPathA(sizeof tmp, tmp);
    if (!n || n >= sizeof tmp) {
        snprintf(err, en, "Windows did not name a temporary folder, so the registry entry was not written.");
        return 0;
    }
    snprintf(file, sizeof file, "%ssh3-registry.reg", tmp);
    snprintf(root, sizeof root, "%s\\", dir);
    snprintf(save, sizeof save, "%s\\savedata\\", dir);
    /* a .reg string doubles every backslash */
    snprintf(esc_root, sizeof esc_root, "%s", root);
    snprintf(esc_save, sizeof esc_save, "%s", save);
    for (int k = 0; k < 2; k++) {
        char *s = k ? esc_save : esc_root;
        char out[1400];
        size_t o = 0;
        for (size_t i = 0; s[i] && o + 3 < sizeof out; i++) {
            if (s[i] == '\\') out[o++] = '\\';
            out[o++] = s[i];
        }
        out[o] = 0;
        if (k) snprintf(esc_save, sizeof esc_save, "%s", out);
        else snprintf(esc_root, sizeof esc_root, "%s", out);
    }
    FILE *f = fopen(file, "wb");
    if (!f) {
        snprintf(err, en, "The registry file could not be written to\n\n%s", tmp);
        return 0;
    }
    fprintf(f, "Windows Registry Editor Version 5.00\r\n\r\n");
    const char *const subs[2] = {"HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node\\KONAMI\\SILENT HILL 3",
                                 "HKEY_LOCAL_MACHINE\\SOFTWARE\\KONAMI\\SILENT HILL 3"};
    for (int s = 0; s < 2; s++) {
        fprintf(f, "[%s]\r\n@=\"\"\r\n", subs[s]);
        fprintf(f, "\"movie\"=\"%s\"\r\n\"sound\"=\"%s\"\r\n\"data\"=\"%s\"\r\n", esc_root, esc_root, esc_root);
        fprintf(f, "\"save\"=\"%s\"\r\n\"installdir\"=\"%s\"\r\n\r\n", esc_save, esc_root);
    }
    fclose(f);

    char params[900];
    snprintf(params, sizeof params, "/s \"%s\"", file);
    SHELLEXECUTEINFOA si;
    memset(&si, 0, sizeof si);
    si.cbSize = sizeof si;
    si.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
    si.lpVerb = "runas";
    si.lpFile = "regedit.exe";
    si.lpParameters = params;
    si.nShow = SW_HIDE;
    if (!ShellExecuteExA(&si)) {
        DWORD e = GetLastError();
        DeleteFileA(file);
        if (e == ERROR_CANCELLED)
            snprintf(err, en, "The permission prompt was declined, so Windows still has no Silent Hill 3 entry.\n\n"
                              "The game's own sh3.exe will say it is not installed properly; run the launcher as "
                              "administrator, or import a .reg that names\n\n%s", dir);
        else
            snprintf(err, en, "The registry entry could not be written (error %lu).", (unsigned long)e);
        return 0;
    }
    if (si.hProcess) {
        WaitForSingleObject(si.hProcess, 15000);
        CloseHandle(si.hProcess);
    }
    DeleteFileA(file);
    if (!registry_ready(dir)) {
        snprintf(err, en, "Windows still does not name this folder after the registry import:\n\n%s", dir);
        return 0;
    }
    return 1;
}
#endif /* _WIN32: the registry, regedit and ShellExecute */

#ifndef __SWITCH__
/* RecompLauncher keeps this launcher up to date and passes the copy's folder in: skip the question that asks
 * whether to start the copy's own sh3.exe, since RecompLauncher already is that request. (The registry question
 * in rt_run_original is still asked: the 2003 game does not start without the entry.) */
static int under_launcher(void) {
    const char *e = getenv("RECOMPLAUNCHER");
    return e && *e && strcmp(e, "0");
}

/* RecompLauncher keeps a game's saves in its data folder ({data}/savedata, given as RECOMPLAUNCHER_DATA) and
 * backs them up from there, never from the player's own copy. The 2003 sh3.exe keeps its saves in savedata/
 * under its own folder, so the launcher copies files between the two around a game run: a file goes over when
 * the other side has none, or an older one, so neither side's newer file is lost. Before Play, saves that
 * RecompLauncher restored or synced in go to the game folder; when the game ends, its saves go to {data}. */
static int copy_newer(const char *src, const char *dst) {
    stat_t s, d;
    if (stat(src, &s) != 0 || S_ISDIR(s.st_mode)) return 0;
    if (stat(dst, &d) == 0 && !S_ISDIR(d.st_mode) && d.st_size == s.st_size && d.st_mtime >= s.st_mtime) return 0;
    FILE *in = fopen(src, "rb");
    if (!in) return 0;
    FILE *out = fopen(dst, "wb");
    if (!out) { fclose(in); return 0; }
    char buf[8192];
    size_t n;
    int ok = 1;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0)
        if (fwrite(buf, 1, n, out) != n) { ok = 0; break; }
    fclose(in);
    if (fclose(out) != 0) ok = 0;
    return ok;
}

static void saves_sync(int to_game) {
    const char *data = getenv("RECOMPLAUNCHER_DATA");
    if (!data || !*data || !rt_game_dir[0]) return;
    char from[900], to[900], src[1300], dst[1300];
    if (to_game) {
        snprintf(from, sizeof from, "%s/savedata", data);
        snprintf(to, sizeof to, "%s/savedata", rt_game_dir);
    } else {
        snprintf(from, sizeof from, "%s/savedata", rt_game_dir);
        snprintf(to, sizeof to, "%s/savedata", data);
    }
    if (!is_folder(from)) return;
    if (!is_folder(to)) mkdir(to, 0755);
    int n = 0;
#ifdef _WIN32
    WIN32_FIND_DATAA fd;
    snprintf(src, sizeof src, "%s/*", from);
    HANDLE h = FindFirstFileA(src, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.') continue;
        snprintf(src, sizeof src, "%s/%s", from, fd.cFileName);
        snprintf(dst, sizeof dst, "%s/%s", to, fd.cFileName);
        n += copy_newer(src, dst);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(from);
    struct dirent *e;
    if (!d) return;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        snprintf(src, sizeof src, "%s/%s", from, e->d_name);
        snprintf(dst, sizeof dst, "%s/%s", to, e->d_name);
        n += copy_newer(src, dst);
    }
    closedir(d);
#endif
    if (n) rt_log("launcher: saves: %d file(s) copied %s", n, to_game ? "to the game folder" : "to RecompLauncher's data folder");
}

/* The 2003 sh3.exe empties savedata/disp.ini when it starts and writes it again only on a clean exit. Found empty
 * at start - after a crash, a forced stop, a power cut - it says "A crash occurred the last time the game was
 * played. Using safe graphics options." and falls back to safe graphics. The launcher keeps the last non-empty
 * file in its settings folder, one per game folder: an empty disp.ini gets those settings back before and after
 * the game runs, so a stopped game no longer resets what the player chose. An empty file with nothing kept is
 * removed: a missing disp.ini is a fresh install to the game (its defaults, no crash message). A deleted disp.ini
 * is the player resetting the settings: the kept copy goes too. */
/* Where the copy of the 2003 game's disp.ini is kept: the launcher's settings folder, one file per game folder. */
static int disp_keep_path(char *keep, size_t n) {
    char dir[700];
    if (!rt_game_dir[0] || !launcher_data_dir(dir, sizeof dir)) return 0;
    uint32_t h = 2166136261u;
    for (const unsigned char *p = (const unsigned char *)rt_game_dir; *p; p++) h = (h ^ *p) * 16777619u;
    snprintf(keep, n, "%s/disp-%08x.ini.keep", dir, (unsigned)h);
    return 1;
}

static void disp_keep(void) {
    char path[1200], keep[1200], buf[4096];
    stat_t st;
    if (!disp_keep_path(keep, sizeof keep)) return;
    snprintf(path, sizeof path, "%s/savedata/disp.ini", rt_game_dir);
    if (stat(path, &st) != 0) {  /* no file: a first run, or the player deleted it to reset the settings */
        remove(keep);
        return;
    }
    if (!S_ISDIR(st.st_mode) && st.st_size > 0) {
        copy_newer(path, keep);  /* a clean exit: these are the settings to keep */
        return;
    }
    FILE *f = fopen(keep, "rb");
    size_t n = 0;
    if (f) {
        n = fread(buf, 1, sizeof buf, f);
        fclose(f);
    }
    if (!n) {
        /* empty and nothing kept - the first Play after an older version, or a stop before any clean exit: the
         * game reads a missing disp.ini as a fresh install, its defaults, without the crash message */
        if (remove(path) == 0)
            rt_log("launcher: savedata/disp.ini was empty and no settings were kept: removed it, so the game starts with its defaults");
        return;
    }
    f = fopen(path, "wb");
    if (!f) {
        rt_log("launcher: savedata/disp.ini was empty and could not be restored");
        return;
    }
    size_t w = fwrite(buf, 1, n, f);
    int bad = fclose(f) != 0;
    if (w != n || bad)
        rt_log("launcher: savedata/disp.ini was empty and could not be restored");
    else
        rt_log("launcher: savedata/disp.ini was empty (the game did not exit cleanly): restored the last display settings");
}

#ifdef _WIN32
/* Is WxH a fullscreen mode this PC lists, at 32 bits a pixel (what the 2003 game asks Windows for)? Testing:
 * SH3_DISPLAY_MODES="1920x1080 1280x720" stands in for the list, the first entry being the desktop's own mode, so
 * the tests do not depend on the display they run on (tests/play_e2e.sh). */
static int display_listed(int w, int h) {
    const char *hook = getenv("SH3_DISPLAY_MODES");
    if (hook && *hook) {
        int a, b;
        for (const char *p = hook; *p;) {
            if (sscanf(p, "%dx%d", &a, &b) == 2 && a == w && b == h) return 1;
            while (*p && *p != ' ' && *p != ',') p++;
            while (*p == ' ' || *p == ',') p++;
        }
        return 0;
    }
    DEVMODEA dm;
    memset(&dm, 0, sizeof dm);
    dm.dmSize = sizeof dm;
    for (DWORD i = 0; EnumDisplaySettingsA(NULL, i, &dm); i++)
        if (dm.dmBitsPerPel == 32 && dm.dmPelsWidth == (DWORD)w && dm.dmPelsHeight == (DWORD)h) return 1;
    return 0;
}

/* The mode the desktop is in now: the one fullscreen mode certain to be there. */
static int desktop_mode(int *w, int *h) {
    const char *hook = getenv("SH3_DISPLAY_MODES");
    int a, b;
    if (hook && sscanf(hook, "%dx%d", &a, &b) == 2) {
        *w = a;
        *h = b;
        return 1;
    }
    DEVMODEA dm;
    memset(&dm, 0, sizeof dm);
    dm.dmSize = sizeof dm;
    if (!EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &dm)) return 0;
    *w = (int)dm.dmPelsWidth;
    *h = (int)dm.dmPelsHeight;
    return 1;
}

/* The 2003 game starts in the display mode savedata/disp.ini names: mode=fullscreen or mode=window and size=WxH
 * (the mode it switches to; resolution= is only the size it draws at). A fullscreen size Windows does not list
 * for this PC cannot be set, and the game is known to sit at a small black window and never get further when it
 * is told one (ThirteenAG/WidescreenFixesPack #1114). Before Play a fullscreen size that is not on the list is
 * changed to the desktop's own mode, and the log says so. Window mode and a listed size are left alone: editing
 * size= by hand is the documented workaround for that hang, so this only acts when the saved value cannot work. */
static void disp_check_modes(void) {
    char path[1200], buf[4096];
    if (!rt_game_dir[0]) return;
    snprintf(path, sizeof path, "%s/savedata/disp.ini", rt_game_dir);
    FILE *f = fopen(path, "rb");
    if (!f) return;
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    int more = n == sizeof buf - 1 && fgetc(f) != EOF;  /* bigger than any real disp.ini: left alone, not cut short */
    fclose(f);
    if (!n || more) return;
    buf[n] = 0;
    int fullscreen = 0, sw = 0, sh = 0;
    long size_at = -1;
    size_t size_len = 0;
    for (const char *line = buf; *line;) {
        const char *eol = strchr(line, '\n');
        const char *v;
        size_t vl;
        if (disp_value(line, "mode", &v, &vl) && vl == 10 && !strncasecmp(v, "fullscreen", 10))
            fullscreen = 1;
        else if (disp_value(line, "size", &v, &vl) && vl < 64) {
            char val[64];
            memcpy(val, v, vl);
            val[vl] = 0;
            if (sscanf(val, "%dx%d", &sw, &sh) == 2 && sw > 0 && sh > 0) {
                size_at = (long)(v - buf);
                size_len = vl;
            }
        }
        if (!eol) break;
        line = eol + 1;
    }
    if (!fullscreen || size_at < 0) return;
    if (display_listed(sw, sh)) {
        rt_log("launcher: savedata/disp.ini: fullscreen %dx%d", sw, sh);
        return;
    }
    int dw, dh;
    if (!desktop_mode(&dw, &dh)) {
        rt_log("launcher: savedata/disp.ini asks for fullscreen %dx%d, which this PC does not offer, and its own display mode could not be read", sw, sh);
        return;
    }
    char out[4400], val[32];
    int vl = snprintf(val, sizeof val, "%dx%d", dw, dh);
    if ((size_t)size_at + size_len > n || n - size_len + (size_t)vl + 1 > sizeof out) return;
    memcpy(out, buf, (size_t)size_at);
    memcpy(out + size_at, val, (size_t)vl);
    memcpy(out + size_at + vl, buf + size_at + size_len, n - (size_t)size_at - size_len);
    size_t on = n - size_len + (size_t)vl;
    f = fopen(path, "wb");
    int ok = f && fwrite(out, 1, on, f) == on;
    if (f && fclose(f) != 0) ok = 0;
    if (!ok) {
        rt_log("launcher: savedata/disp.ini asks for fullscreen %dx%d, which this PC does not offer, and the file could not be changed to %dx%d", sw, sh, dw, dh);
        return;
    }
    /* The kept copy is replaced here itself. disp_keep() compares size and mtime, and a size changed to one of the
     * same length within the same second looks unchanged to it: a crash would then put the old size back. */
    char keep[1200];
    if (disp_keep_path(keep, sizeof keep)) {
        FILE *k = fopen(keep, "wb");
        int nk = k && fwrite(out, 1, on, k) == on;
        if (k && fclose(k) != 0) nk = 0;
        if (!nk) remove(keep);
    }
    rt_log("launcher: savedata/disp.ini asks for fullscreen %dx%d, which this PC does not offer: changed it to %dx%d (the desktop's mode)", sw, sh, dw, dh);
}
#endif /* _WIN32: savedata/disp.ini's fullscreen size against the display */

#ifndef _WIN32
#ifdef __linux__
/* ---- Options > Skip intro: the opening movie, data/movie/op.000 ------------------------------------------
 * The 2003 sh3.exe plays its movies through Windows' DirectShow, and under Wine that is where the game hangs:
 * it stays on its warning screen just before the opening movie (players reported the same hang on Windows with
 * a broken codec pack). The known way past it is the game's own handling of an empty movie file: a zero-byte
 * data/movie/op.000 is skipped, which is what the community's intro-skip files do (PCGamingWiki, "Silent Hill 3
 * intro skip"). With Skip intro on (the default on Linux), the launcher keeps the player's op.000 in its
 * settings folder while Play runs and leaves an empty file in its place; the original is put back after Play,
 * and before the next Play if the launcher was killed or the power went. Only op.000 is touched. skip_intro=0
 * in sh3.ini (Options > Skip intro: Off) leaves the movie alone. */
static int copy_bytes(const char *src, const char *dst) {
    FILE *in = fopen(src, "rb");
    if (!in) return 0;
    FILE *out = fopen(dst, "wb");
    if (!out) { fclose(in); return 0; }
    char buf[8192];
    size_t n;
    int ok = 1;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0)
        if (fwrite(buf, 1, n, out) != n) { ok = 0; break; }
    fclose(in);
    if (fclose(out) != 0) ok = 0;
    return ok;
}

/* data/movie/op.000 under the game folder, whatever case the folders and the file are spelled in on disk (a
 * copy made on Windows can say DATA, or OP.000); 1 and the path in out when there is one. */
static int movie_op_path(char *out, size_t n) {
    char d[300], m[300], f[300], dir[700];
    if (!rt_game_dir[0]) return 0;
    if (!find_entry_ci(rt_game_dir, "data", d, sizeof d)) return 0;
    snprintf(dir, sizeof dir, "%s/%s", rt_game_dir, d);
    if (!find_entry_ci(dir, "movie", m, sizeof m)) return 0;
    snprintf(dir, sizeof dir, "%s/%s/%s", rt_game_dir, d, m);
    if (!find_entry_ci(dir, "op.000", f, sizeof f)) return 0;
    snprintf(out, n, "%s/%s/%s/%s", rt_game_dir, d, m, f);
    return 1;
}

/* Where the player's op.000 is kept while it is emptied: the launcher's settings folder, one file per game
 * folder (as disp.ini's kept copy is). */
static int movie_keep_path(char *keep, size_t n) {
    char dir[700];
    if (!rt_game_dir[0] || !launcher_data_dir(dir, sizeof dir)) return 0;
    uint32_t h = 2166136261u;
    for (const unsigned char *p = (const unsigned char *)rt_game_dir; *p; p++) h = (h ^ *p) * 16777619u;
    snprintf(keep, n, "%s/movie-%08x.000.keep", dir, (unsigned)h);
    return 1;
}

/* Skip intro: on unless sh3.ini turns it off (skip_intro=0, off, false or no). */
static int skip_intro_on(void) {
    char v[16];
    if (!rt_ini_get("skip_intro", v, sizeof v)) return 1;
    return strcmp(v, "0") != 0 && strcasecmp(v, "off") != 0 && strcasecmp(v, "false") != 0 && strcasecmp(v, "no") != 0;
}

/* Before Play: keep the player's op.000 and empty the game's file when Skip intro is on; when it is off, put
 * back an original a killed earlier Play left in the keep file. After Play: put the original back. */
static void movie_skip(int before) {
    char path[1200], keep[1200];
    stat_t st, kst;
    const char *shown = "";
    int keep_ok = movie_keep_path(keep, sizeof keep), have, kept;
    have = movie_op_path(path, sizeof path) && stat(path, &st) == 0 && !S_ISDIR(st.st_mode);
    if (have) shown = path + strlen(rt_game_dir) + 1;
    kept = keep_ok && stat(keep, &kst) == 0 && !S_ISDIR(kst.st_mode);
    if (before) {
        if (!have) {  /* no opening movie in this game folder: nothing to skip and nothing kept */
            if (kept) remove(keep);
            return;
        }
        if (kept && st.st_size > 0 && st.st_size != kst.st_size) {
            /* A restore cut short (killed launcher, power cut) left the file different from the kept original:
             * the keep file is the original and must not be copied over with the cut file. Put it back first. */
            if (!copy_bytes(keep, path)) {
                rt_log("launcher: skip intro: %s could not be put back; the original is in %s", shown, keep);
                return;
            }
            remove(keep);
            kept = 0;
            rt_log("launcher: skip intro: put the original %s back", shown);
            if (stat(path, &st) != 0) return;
        }
        if (!skip_intro_on()) {
            if (kept && st.st_size == 0) {  /* a killed Play left the movie empty: put the original back */
                if (copy_bytes(keep, path)) {
                    remove(keep);
                    rt_log("launcher: skip intro is off: put the original %s back", shown);
                } else
                    rt_log("launcher: skip intro is off: %s could not be put back (the original is in %s)", shown, keep);
            } else if (kept)
                remove(keep);
            return;
        }
        if (st.st_size > 0) {
            if (!keep_ok || !copy_bytes(path, keep)) {
                rt_log("launcher: skip intro: %s could not be kept, so the movie was not skipped", shown);
                return;
            }
            FILE *f = fopen(path, "wb");
            if (!f || fclose(f) != 0) {
                remove(keep);
                rt_log("launcher: skip intro: %s could not be emptied, so the movie was not skipped", shown);
                return;
            }
            rt_log("launcher: skip intro: %s is empty for this run; the original is kept and put back after Play", shown);
        }
        /* Already empty: a killed earlier Play left it so, and the kept original goes back after this run; or
         * the player made the game's own intro skip, and there is nothing kept to put back. */
        return;
    }
    if (!kept) return;
    if (have && st.st_size == 0) {
        if (copy_bytes(keep, path)) {
            remove(keep);
            rt_log("launcher: skip intro: put the original %s back", shown);
        } else
            rt_log("launcher: skip intro: %s could not be put back; the original is in %s", shown, keep);
    } else
        remove(keep);  /* the file is not the empty one this run made: the kept copy is not needed */
}

/* runner= in sh3.ini (Options > Runner) says which program goes first: "proton" is Steam's Proton, anything else
 * Wine. SH3_RUNNER in the environment decides for one run: "proton", or anything else (for example "wine") for
 * Wine first even when the file says proton. */
static int proton_first_wanted(void) {
    const char *env = getenv("SH3_RUNNER");
    char v[16];
    if (env && *env) return !strcasecmp(env, "proton");
    return rt_ini_get("runner", v, sizeof v) && !strcasecmp(v, "proton");
}

/* Performance defaults for the Wine run of the copy's own sh3.exe, set only where the player has not set the
 * variable themselves: WINEDEBUG=-all turns Wine's debug channels off (less checking and logging, which Wine's
 * performance notes suggest), and mesa_glthread=true (Mesa) and __GL_THREADED_OPTIMIZATIONS=1 (NVIDIA's
 * driver) move the GL calls to a driver thread. Proton runs keep their own WINEDEBUG, and Proton's DXVK
 * ignores both GL variables. Returns the variables it set, so game_perf_env_undo puts the environment back. */
static unsigned game_perf_env(int proton) {
    static const char *const vars[][2] = {
        {"WINEDEBUG", "-all"},
        {"mesa_glthread", "true"},
        {"__GL_THREADED_OPTIMIZATIONS", "1"},
    };
    unsigned set = 0;
    char line[160] = "";
    for (int i = 0; i < (int)(sizeof vars / sizeof *vars); i++) {
        if (i == 0 && proton) continue;  /* Proton sets its own WINEDEBUG */
        if (getenv(vars[i][0])) continue;
        setenv(vars[i][0], vars[i][1], 0);
        set |= 1u << i;
        snprintf(line + strlen(line), sizeof line - strlen(line), " %s=%s", vars[i][0], vars[i][1]);
    }
    if (line[0]) rt_log("launcher: Linux performance defaults for this run:%s", line);
    return set;
}
static void game_perf_env_undo(unsigned set) {
    static const char *const names[] = {"WINEDEBUG", "mesa_glthread", "__GL_THREADED_OPTIMIZATIONS"};
    for (int i = 0; i < (int)(sizeof names / sizeof *names); i++)
        if (set & (1u << i)) unsetenv(names[i]);
}
#endif /* __linux__ */

/* Starts the copy's own sh3.exe with runner from here and waits for it, with the game's display settings kept
 * around the run: 1, Play is done then. argv is the runner's command line: {wine, exe} or {proton, run, exe}.
 * On Linux the stop key is grabbed while the wait runs (run_wait), Options > Skip intro empties the opening
 * movie for the run, and the log says how long the game ran and how it ended. */
static double now_mono(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static int play_through(const char *runner, char **argv, const char *exe, int proton) {
    if (proton) rt_log("launcher: starting the copy's own %s with Proton (%s)", exe, runner);
    else rt_log("launcher: starting the copy's own %s with %s", exe, runner);
    rt_window_hide();
    saves_sync(1);
    disp_keep();
#ifdef __linux__
    movie_skip(1);
    unsigned perf_env = game_perf_env(proton);
#endif
    double t0 = now_mono();
    int code = run_wait(argv, rt_game_dir, 1);
#ifdef __linux__
    game_perf_env_undo(perf_env);
#endif
    double secs = now_mono() - t0;
    if (!(secs > 0)) secs = 0;
#ifdef __linux__
    movie_skip(0);
#endif
    /* How long the 2003 game ran and how it ended: in a report of a hang at its warning screen this says how
     * many seconds it sat there before the stop key, a signal or --stop ended it. */
    if (wait_by_key)
        rt_log("launcher: the copy's own sh3.exe ran %.1f s, then the stop key ended it", secs);
    else if (wait_stopped)
        rt_log("launcher: the copy's own sh3.exe ran %.1f s, then a signal ended it", secs);
    else
        rt_log("launcher: the copy's own sh3.exe ran %.1f s and ended (exit status %d)", secs, code);
    disp_keep();
    saves_sync(0);
    return 1;
}
#endif /* !_WIN32 */
#endif

int rt_run_original(void) {
#ifdef _WIN32
    char exe[700], self[700], text[1200], why[1200];
    stat_t a, b;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ULONGLONG t0;
    if (!rt_game_dir[0]) {
        rt_say("There is no game folder yet.\n\nIn Options, use Import a .zip download for the Full-Rip archive, "
               "or Game folder for a folder that already holds sh3.exe and data/.");
        return 0;
    }
    snprintf(exe, sizeof exe, "%s/sh3.exe", rt_game_dir);
    if (!is_file(exe) || stat(exe, &a) != 0) {
        snprintf(why, sizeof why, "There is no sh3.exe in\n\n%s", rt_game_dir);
        rt_say(why);
        return 0;
    }
    if (!GetModuleFileNameA(NULL, self, sizeof self)) self[0] = 0;
    if (same_path(self, exe)) {
        rt_say("That sh3.exe is this launcher. Keep the launcher in its own folder: the game's own sh3.exe is what "
               "it needs beside data/.");
        return 0;
    }
    if (stat(self, &b) == 0 && a.st_size == b.st_size) {
        rt_say("The sh3.exe in the game folder is a copy of this launcher, not the game's own executable. Put the "
               "launcher in its own folder and leave the game's sh3.exe where it is.");
        return 0;
    }
    write_user_registry(rt_game_dir);
    if (on_wine()) {
        /* Steam Deck: the prefix is the whole installation, so both views go in directly. */
        char root[700], save[700], out[700];
        snprintf(root, sizeof root, "%s\\", rt_game_dir);
        snprintf(save, sizeof save, "%s\\savedata\\", rt_game_dir);
        for (int s = 0; s < 2; s++) {
            const char *sub = s ? sh3_reg_sub32 : sh3_reg_sub;
            reg_write(HKEY_LOCAL_MACHINE, sub, "movie", root);
            reg_write(HKEY_LOCAL_MACHINE, sub, "sound", root);
            reg_write(HKEY_LOCAL_MACHINE, sub, "data", root);
            reg_write(HKEY_LOCAL_MACHINE, sub, "save", save);
            reg_write(HKEY_LOCAL_MACHINE, sub, "installdir", root);
        }
        (void)out;
        rt_log("launcher: Proton prefix: wrote the install entry for %s", rt_game_dir);
    } else if (!registry_ready(rt_game_dir)) {
        /* Asked under RecompLauncher too: the copy's own sh3.exe is the same game there, and without the entry it
         * stops on "The game is not installed properly" before it draws anything. */
        rt_log("launcher: Windows has no Silent Hill 3 registry entry for this folder");
        snprintf(text, sizeof text,
                 "Windows has no Silent Hill 3 entry for this folder, or it points somewhere else. The game's own "
                 "sh3.exe refuses to start without it (\"The game is not installed properly\").\n\n"
                 "Write the entry for\n%s\nnow? Windows will ask for permission.", rt_game_dir);
        if (win_confirm("Silent Hill 3", text)) {
            char err[700] = "";
            if (write_machine_registry(rt_game_dir, err, sizeof err)) {
                if (!getenv("SH3_REGISTRY_STUB"))  /* the stub stands in for regedit: nothing was written */
                    rt_log("launcher: wrote the Silent Hill 3 registry entry for this folder");
            } else {
                rt_say(err);
                rt_log("launcher: the registry entry was not written");
            }
        } else
            rt_log("launcher: the registry entry stays missing: the question was answered no");
    }
    if (!under_launcher()) {  /* RecompLauncher asked for the game to start: go straight to it */
        snprintf(text, sizeof text,
                 "This launcher has no recompiled game code, so it cannot start the port.\n\n"
                 "Start the game's own sh3.exe in\n%s instead?\n\n"
                 "If it stops answering (its Options screen tests every display mode Windows reports), press "
                 "Ctrl+Alt+End: this window stays open to end it.", rt_game_dir);
        if (!win_confirm("Silent Hill 3", text)) return 0;
    }
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    snprintf(text, sizeof text, "\"%s\"", exe);
    saves_sync(1);
    disp_keep();         /* an empty file left by a crash or a stop gets the kept settings back */
    disp_check_modes();  /* a fullscreen size this PC does not offer is changed to the desktop's mode, and kept */
    t0 = GetTickCount64();
    if (!CreateProcessA(exe, text, NULL, NULL, FALSE, 0, NULL, rt_game_dir, &si, &pi)) {
        snprintf(why, sizeof why,
                 "The game's sh3.exe could not be started (error %lu).\n\nIt may need the compatibility mode the "
                 "download's notes describe, or the PC Fix.", (unsigned long)GetLastError());
        rt_say(why);
        return 0;
    }
    CloseHandle(pi.hThread);
    rt_log("launcher: started the copy's own %s", exe);
    /* Hidden: a window that is not pumping messages while the game runs would be marked as not responding. */
    rt_window_hide();
    int killed = rt_watch_child(pi.hProcess);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    double secs = (double)(GetTickCount64() - t0) / 1000.0;
    if (killed)
        rt_log("launcher: the copy's own sh3.exe did not end by itself: the watchdog ended it after %.1f s", secs);
    else
        rt_log("launcher: the copy's own sh3.exe ended by itself after %.1f s (exit code %lu)", secs, (unsigned long)code);
    CloseHandle(pi.hProcess);
    disp_keep();
    saves_sync(0);
    return 1;
#elif defined(__APPLE__)
    /* macOS: the copy's own sh3.exe is a Windows program, so it runs through Wine when one is installed. None:
     * say so on screen and start nothing. (Steam's Proton is Linux only.) */
    char exe[700], runner[700], text[1400];
    if (!rt_game_dir[0]) {
        rt_say("There is no game folder yet.\n\nIn Options, pick Game folder for the folder that holds sh3.exe and "
               "data/. Or start the port with that folder as its argument, or set SH3_DIR.");
        return 0;
    }
    if (!game_exe_path(rt_game_dir, exe, sizeof exe)) {
        snprintf(text, sizeof text, "There is no sh3.exe in\n\n%s", rt_game_dir);
        rt_say(text);
        return 0;
    }
    if (apple_wine(runner, sizeof runner)) {
        write_wine_registry(runner, 0, rt_game_dir);
        char *argv[] = {runner, exe, NULL};
        return play_through(runner, argv, exe, 0);
    }
    rt_say("Silent Hill 3 needs Wine to start the copy's own sh3.exe on macOS.\n\n"
           "Install Wine (for example: brew install --cask wine-stable), then press Play again.");
    return 0;
#elif defined(__ANDROID__)
    /* Android: this build is the launcher only. It has no recompiled game code, and Android cannot run the
     * copy's own sh3.exe (no Wine). The launcher says so on its menu. */
    rt_log("launcher: Play: this Android build is the launcher only; it has no recompiled game code and cannot "
           "start sh3.exe");
    return 0;
#elif !defined(__SWITCH__)
    /* Linux: the copy's own sh3.exe is a Windows program, so it runs through Wine when one is installed, or
     * through Steam's Proton when it is not. Neither: say so on screen and start nothing. */
    char exe[700], runner[700], text[1400], prefix[800], root[700] = "";
    if (!rt_game_dir[0]) {
        rt_say("There is no game folder yet.\n\nIn Options, pick Game folder for the folder that holds sh3.exe and "
               "data/. Or start the port with that folder as its argument, or set SH3_DIR.");
        return 0;
    }
    if (!game_exe_path(rt_game_dir, exe, sizeof exe)) {
        snprintf(text, sizeof text, "There is no sh3.exe in\n\n%s", rt_game_dir);
        rt_say(text);
        return 0;
    }
    /* Inside a Flatpak sandbox the host's Wine and Proton are out of reach: the runtime has neither, and the Steam
     * folder in the mounted $HOME belongs to the host. Say so instead of failing inside a host program. */
    {
        const char *fp = getenv("FLATPAK_ID");
        if (fp && *fp) {
            rt_say("Play inside the Flatpak needs Wine or Proton, and the sandbox does not have the host's.\n\n"
                   "Use the AppImage or the tarball for Play on Linux, or build the port from your own copy.");
            rt_log("launcher: Play: this Flatpak sandbox cannot start the host's Wine or Proton; use the AppImage or "
                   "the tarball for Play");
            return 0;
        }
    }
    /* Options > Runner's runner=proton in sh3.ini, or SH3_RUNNER=proton in the environment starts Proton even
     * when Wine is on PATH: the 2003 game under Wine is known to crash or hang at its intro movie, and another
     * runner is the first thing to try. Anything else keeps Wine first, with Proton as the fallback. */
    int proton_first = proton_first_wanted();
    for (int pass = 0; pass < 2; pass++) {
        if (pass == proton_first) {  /* Wine on pass 0 normally, Proton when SH3_RUNNER=proton */
            /* The last one is CachyOS's wine-cachyos-opt package, which installs Wine away from PATH. */
            if (in_path("wine", runner, sizeof runner) || in_path("wine64", runner, sizeof runner) ||
                in_path("wine-stable", runner, sizeof runner) ||
                in_path("/opt/wine-cachyos/bin/wine", runner, sizeof runner)) {
                write_wine_registry(runner, 0, rt_game_dir);
                char *argv[] = {runner, exe, NULL};
                return play_through(runner, argv, exe, 0);
            }
        } else if (find_proton(runner, sizeof runner)) {
            const char *data = getenv("RECOMPLAUNCHER_DATA");
            const char *home = getenv("HOME");
            const char *cut = strstr(runner, "/steamapps/");
            if (!cut) cut = strstr(runner, "/compatibilitytools.d/");
            size_t rl = cut ? (size_t)(cut - runner) : strlen(runner);
            if (rl < sizeof root) {
                memcpy(root, runner, rl);
                root[rl] = 0;
            }
            if (data && *data) snprintf(prefix, sizeof prefix, "%s/proton", data);
            else if (home && *home) snprintf(prefix, sizeof prefix, "%s/.local/share/sh3-pc/proton", home);
            else prefix[0] = 0;
            if (prefix[0]) {
                mkdir(prefix, 0755);
                setenv("STEAM_COMPAT_DATA_PATH", prefix, 1);
            }
            if (root[0]) setenv("STEAM_COMPAT_CLIENT_INSTALL_PATH", root, 1);
            write_wine_registry(runner, 1, rt_game_dir);
            char *argv[] = {runner, "run", exe, NULL};
            return play_through(runner, argv, exe, 1);
        }
    }
    rt_say("Silent Hill 3 needs Wine or Steam's Proton to start the copy's own sh3.exe on Linux.\n\n"
           "Install Wine (for example: sudo apt install wine), or add the port to Steam and pick Proton for it. "
           "Then press Play again.");
    return 0;
#else
    return 0;
#endif
}

/* Silent Hill 3 Modernized: Lorean The Gamer's rebuild of the game on the Hallway Engine, the engine behind his
 * P.T. PC port - path traced lighting, textures at up to four times the detail, up to 4K with DLSS, an over the
 * shoulder and a first person camera and reworked combat, each switchable back to the original. It is a program
 * of its own, not a set of files that goes beside sh3.exe, so nothing is staged: the row starts the build the
 * player has put in mods/sh3-modernized/, and says where it goes when there is none. (It had no public build when
 * this launcher was made; the folder is what makes the row work the day there is one.) */
#define MODERNIZED_DIR "mods/sh3-modernized"
#define MODERNIZED_NAME 300

int rt_modernized_exe(char *out, size_t n) {
#ifdef _WIN32
    if (!rt_game_dir[0]) return 0;
    char dir[700], pattern[720], best[MODERNIZED_NAME] = "";
    snprintf(dir, sizeof dir, "%s/%s", rt_game_dir, MODERNIZED_DIR);
    snprintf(pattern, sizeof pattern, "%s/*.exe", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.') continue;
        /* The first by name, so a folder holding two builds always starts the same one. */
        if (!best[0] || strcasecmp(fd.cFileName, best) < 0) snprintf(best, sizeof best, "%s", fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    if (!best[0]) return 0;
    snprintf(out, n, "%s/%s", dir, best);
    return 1;
#else
    (void)out;
    (void)n;
    return 0;
#endif
}

int rt_run_modernized(void) {
#ifdef _WIN32
    char exe[700], dir[700], work[700], text[1600];
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    if (!rt_game_dir[0]) {
        rt_say("There is no game folder yet.\n\nIn Options, use Import a .zip download for the Full-Rip archive, "
               "or Game folder for a folder that already holds sh3.exe and data/.");
        return 0;
    }
    snprintf(dir, sizeof dir, "%s/%s", rt_game_dir, MODERNIZED_DIR);
    if (!rt_modernized_exe(exe, sizeof exe)) {
        /* Made, so that the answer to "where does it go" is a folder the player can open. */
        char mods[700];
        snprintf(mods, sizeof mods, "%s/mods", rt_game_dir);
        (void)_mkdir(mods);
        (void)_mkdir(dir);
        snprintf(text, sizeof text,
                 "There is no Silent Hill 3 Modernized build in\n\n%s\n\n"
                 "It is Lorean The Gamer's rebuild of Silent Hill 3 on the Hallway Engine, the engine behind his "
                 "P.T. PC port: path traced lighting, textures at up to four times the detail, up to 4K with "
                 "DLSS, an over the shoulder and a first person camera, and reworked combat - each of them "
                 "switchable back to the original. It is a program of its own, not files this launcher copies "
                 "beside sh3.exe, and it had no public build when this launcher was released.\n\n"
                 "Unpack its build into that folder and press this row again: the .exe in there is started, from "
                 "there.", dir);
        rt_say(text);
        rt_log("launcher: Silent Hill 3 Modernized is not in %s", dir);
        return 0;
    }
    /* Its own folder is the working folder: that is where its files are. */
    snprintf(work, sizeof work, "%s", exe);
    char *slash = strrchr(work, '/');
    if (slash) *slash = 0;
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    snprintf(text, sizeof text, "\"%s\"", exe);
    if (!CreateProcessA(exe, text, NULL, NULL, FALSE, 0, NULL, work, &si, &pi)) {
        snprintf(text, sizeof text, "Silent Hill 3 Modernized could not be started (error %lu).\n\n%s",
                 (unsigned long)GetLastError(), exe);
        rt_say(text);
        return 0;
    }
    CloseHandle(pi.hThread);
    rt_log("launcher: started Silent Hill 3 Modernized: %s", exe);
    /* Hidden, as for the copy's own game: a window that is not pumping messages would be marked unstoppable. */
    rt_window_hide();
    rt_watch_child(pi.hProcess);
    CloseHandle(pi.hProcess);
    return 1;
#else
    return 0;
#endif
}

/* Whether PCSX2 is installed, so the launcher's note does not promise it when it is not. */
int rt_pcsx2_found(void) {
#ifdef _WIN32
    char exe[700];
    return find_pcsx2(exe, sizeof exe);
#else
    return 0;
#endif
}
#endif /* !__SWITCH__ */


/* dir made absolute, so the log, the saves and the shader cache name the same folder however the port was
 * started; dir itself when that fails. */
static const char *absolute_dir(const char *dir, char *out, size_t n) {
#ifdef _WIN32
    return _fullpath(out, dir, n) ? out : dir;
#elif !defined(__SWITCH__)
    /* realpath given a buffer of its own writes up to PATH_MAX bytes into it: out is smaller than that, and the
     * Ubuntu-built AppImage, fortified, aborted here at startup ("*** buffer overflow detected ***"). NULL lets
     * realpath allocate, and the result is copied into out. */
    char *real = realpath(dir, NULL);
    if (!real) return dir;
    snprintf(out, n, "%s", real);
    free(real);
    return out;
#else
    (void)out;
    (void)n;
    return dir;
#endif
}

/* A .zip dropped on the port, or given as its argument: a mod to install, not a game path. */
static int zip_arg(const char *p) {
    size_t n = strlen(p);
    return n > 4 && !strcasecmp(p + n - 4, ".zip") && is_file(p);
}

/* The launcher's "Game location" rows: checks the folder, moves the port into it and remembers it. The launcher runs
 * before anything of the game is loaded, so that is the whole of the change; it reloads sh3.ini, mods/ and the
 * menu sounds itself. */
int rt_set_game_dir(const char *dir) {
    char full[700];
    const char *root = absolute_dir(dir, full, sizeof full);
    if (!game_folder(root) || chdir(root)) return 0;
    snprintf(rt_game_dir, sizeof rt_game_dir, "%s", root);
    save_game(rt_game_dir);
    return 1;
}

#ifdef __ANDROID__
/* The launcher's Game folder row on Android: rescans Android/data/.../files/game for sh3.exe and data/. */
int rt_android_scan(char *out, size_t n) { return android_game_dir(out, n); }
#endif

#ifdef _WIN32
/* Testing: SH3_PICK answers both pickers without a dialog, so a scripted run (SH3_KEYS) can walk Options. */
static int test_pick(char *out, size_t n) {
    const char *answer = getenv("SH3_PICK");
    if (!answer || !*answer) return 0;
    snprintf(out, n, "%s", answer);
    return 1;
}

int rt_pick_game_folder(const char *start, char *out, size_t n) {
    if (test_pick(out, n)) return 1;
    return win_pick_path("Where is Silent Hill 3? Pick the folder that holds sh3.exe and data/", start, out, n);
}

#define GAME_FILTER "Silent Hill 3 or its disc\0sh3.exe;*.iso;*.bin;*.cue;*.img\0All files\0*.*\0"
#define MOD_FILTER "Mod archive\0*.zip\0All files\0*.*\0"
#define GAME_ARCHIVE_FILTER "The downloaded game archive\0*.zip\0All files\0*.*\0"
#define CHECK_FILTER "A Silent Hill 3 copy or disc\0sh3.exe;*.zip;*.cue;*.bin;*.iso;*.img\0All files\0*.*\0"

int rt_pick_game_disc(const char *start, char *out, size_t n) {
    if (test_pick(out, n)) return 1;
    return win_pick_file("Where is Silent Hill 3? Pick sh3.exe or the disc", start, GAME_FILTER, out, n);
}

/* Check this copy: one dialog for sh3.exe, a disc image or a download, so the answer names the thing that was
 * picked. A folder can be dropped on the window instead (it is what the Game folder row is for). */
int rt_pick_copy(char *out, size_t n) {
    if (test_pick(out, n)) return 1;
    return win_pick_file("Check this copy: pick sh3.exe, a disc image, or the .zip", rt_game_dir[0] ? rt_game_dir : NULL,
                         CHECK_FILTER, out, n);
}

/* ---- importing a download ---------------------------------------------------------------------------
 * The Full-Rip is a zip of a pre-installed copy: sh3.exe and data/ inside, no installer and no registry.
 * Unpacking it beside itself and finding that folder is all "installing" it takes here. Windows ships
 * tar.exe (bsdtar), which reads zip and handles a 2.6 GB archive without loading it into memory; it runs in
 * its own console so the file list is visible while the launcher waits. */
static int find_tar(char *out, size_t n) {
    const char *root = getenv("SystemRoot");
    char p[700];
    if (root && *root) {
        snprintf(p, sizeof p, "%s\\System32\\tar.exe", root);
        if (is_file(p)) { snprintf(out, n, "%s", p); return 1; }
    }
    return SearchPathA(NULL, "tar.exe", NULL, (DWORD)n, out, NULL) != 0;
}

/* The install inside `root`, at most four folders down: a folder holding sh3.exe and data/. */
static int find_install(const char *root, int depth, char *out, size_t n) {
    if (game_folder(root)) { snprintf(out, n, "%s", root); return 1; }
    if (depth >= 4) return 0;
    char pat[800];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    int found = 0;
    snprintf(pat, sizeof pat, "%s/*", root);
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        char sub[900];
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
        if (!strcasecmp(fd.cFileName, "savedata") || !strcasecmp(fd.cFileName, "mods")) continue;
        snprintf(sub, sizeof sub, "%s/%s", root, fd.cFileName);
        if (find_install(sub, depth + 1, out, n)) { found = 1; break; }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return found;
}

/* Proton and the Steam Deck have no tar.exe, so the same zip is read here: miniz walks the archive's index
 * and streams each entry to disk. The names are the archive's, with / turned into Windows' separator. */
static void make_parents(const char *path) {
    char tmp[1000];
    snprintf(tmp, sizeof tmp, "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p != '\\' && *p != '/') continue;
        char c = *p;
        *p = 0;
        if (*tmp && !is_folder(tmp)) mkdir(tmp, 0755);
        *p = c;
    }
}

static int unzip_zip(const char *zip, const char *dest, char *err, size_t errn) {
    mz_zip_archive z;
    memset(&z, 0, sizeof z);
    if (!mz_zip_reader_init_file(&z, zip, 0)) {
        snprintf(err, errn, "%s could not be read as a zip. If the download was interrupted, download it again.",
                 file_name(zip));
        return 0;
    }
    int n = (int)mz_zip_reader_get_num_files(&z), bad = 0;
    for (int i = 0; i < n && !bad; i++) {
        mz_zip_archive_file_stat st;
        char name[900], out[1200];
        if (!mz_zip_reader_file_stat(&z, i, &st)) continue;
        snprintf(name, sizeof name, "%s", st.m_filename);
        for (char *q = name; *q; q++) if (*q == '/') *q = '\\';
        char *q = name;
        while (*q == '\\' || *q == '/') q++;
        memmove(name, q, strlen(q) + 1);
        if (!name[0] || strstr(name, "..")) continue;  /* never outside the folder it is unpacking into */
        snprintf(out, sizeof out, "%s\\%s", dest, name);
        make_parents(out);
        if (st.m_is_directory || name[strlen(name) - 1] == '\\') {
            if (!is_folder(out)) mkdir(out, 0755);
            continue;
        }
        if (!mz_zip_reader_extract_to_file(&z, i, out, 0)) {
            snprintf(err, errn, "Unpacking stopped at\n\n%s\n\nThe archive may be incomplete.", name);
            bad = 1;
        }
    }
    mz_zip_reader_end(&z);
    return !bad;
}

static int unpack_zip(const char *zip, const char *dest, char *err, size_t errn) {
    char tar[700], cmd[2400];
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    DWORD code = 0;
    if (getenv("SH3_NO_TAR") || !find_tar(tar, sizeof tar)) {  /* Proton, or a Windows without tar */
        rt_log("launcher: unpacking %s with the built-in reader", file_name(zip));
        return unzip_zip(zip, dest, err, errn);
    }
    snprintf(cmd, sizeof cmd, "\"%s\" -xvf \"%s\" -C \"%s\"", tar, zip, dest);
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL, NULL, &si, &pi)) {
        snprintf(err, errn, "The archive could not be unpacked: %s", file_name(zip));
        return 0;
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (code) {
        snprintf(err, errn, "%s could not be unpacked (tar stopped with %lu).", file_name(zip), (unsigned long)code);
        return 0;
    }
    return 1;
}

int rt_import_archive(const char *archive, char *out, size_t n, char *err, size_t errn) {
    const char *base = file_name(archive), *dot = strrchr(base, '.');
    char dest[700], stem[256];
    size_t dirlen = (size_t)(base - archive);
    if (!is_file(archive)) {
        snprintf(err, errn, "There is nothing at\n\n%s", archive);
        return 0;
    }
    if (!dot || strcasecmp(dot, ".zip")) {
        snprintf(err, errn, "That is not a .zip. The Full-Rip downloads as a zip; a .rar or .7z has to be "
                            "extracted with 7-Zip first, and then the folder that holds sh3.exe and data/ picked "
                            "in Options > Game folder.");
        return 0;
    }
    snprintf(stem, sizeof stem, "%.*s", (int)(dot - base), base);
    if (!stem[0]) snprintf(stem, sizeof stem, "silent-hill-3");
    if (dirlen + strlen(stem) + 2 >= sizeof dest) {
        snprintf(err, errn, "That path is too long to unpack beside the archive.");
        return 0;
    }
    snprintf(dest, sizeof dest, "%.*s%s", (int)dirlen, archive, stem);
    if (find_install(dest, 0, out, n)) return 1;  /* already unpacked: the folder is the game */
    if (mkdir(dest, 0755) && !is_folder(dest)) {
        snprintf(err, errn, "The archive cannot be unpacked beside itself. Extract it with 7-Zip, then pick the "
                            "folder that holds sh3.exe and data/.");
        return 0;
    }
    if (!unpack_zip(archive, dest, err, errn)) return 0;
    if (!find_install(dest, 0, out, n)) {
        snprintf(err, errn, "%s was unpacked into %s, but there is no sh3.exe with data/ in it. The Full-Rip has "
                            "them; a disc image does not.", file_name(archive), dest);
        return 0;
    }
    rt_log("launcher: unpacked %s into %s", archive, dest);
    return 1;
}

int rt_pick_game_archive(char *out, size_t n) {
    if (test_pick(out, n)) return 1;
    return win_pick_file("Where is the downloaded game archive?", NULL, GAME_ARCHIVE_FILTER, out, n);
}

int rt_pick_mod_zip(char *out, size_t n) {
    return win_pick_file("Install a mod: pick its .zip", rt_game_dir, MOD_FILTER, out, n);
}
#endif

/* A zip can be a mod or the whole downloaded game. The Full-Rip has sh3.exe and data/ in it; a mod does not.
 * This reads only the tail of the archive (its central directory), so a 2.6 GB download costs nothing. */
static int zip_has_game(const char *path) {
    FILE *f = fopen(path, "rb");
    long n, win, i;
    unsigned char *buf;
    int exe = 0, data = 0;
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    win = n < (4L << 20) ? n : (4L << 20);
    buf = malloc((size_t)win);
    if (!buf || win <= 0 || fseek(f, n - win, SEEK_SET) || fread(buf, 1, (size_t)win, f) != (size_t)win) {
        free(buf);
        fclose(f);
        return 0;
    }
    fclose(f);
    for (i = 0; i + 7 <= win; i++) {
        if (!exe && !strncasecmp((const char *)buf + i, "sh3.exe", 7)) exe = 1;
        if (!data && ((i + 6 <= win && !strncasecmp((const char *)buf + i, "/data/", 6)) ||
                      (i + 5 <= win && !strncasecmp((const char *)buf + i, "data/", 5)))) data = 1;
        if (exe && data) break;
    }
    free(buf);
    return exe && data;
}

int main(int argc, char **argv) {
    char dir[700] = "";
#ifndef __SWITCH__
    rl_ach_set_info("sh3-pc", PORT_VERSION);  /* Recomp Achievements: events list, no console memory */
    rl_ach_init("", NULL, NULL);
#endif
#ifdef __SWITCH__
    snprintf(dir, sizeof dir, "sdmc:/switch/sh3-pc");
    (void)argc; (void)argv;
    if (__nxlink_host.s_addr) {  /* launched by nxlink: stdout/stderr and the log go back to the PC */
        socketInitializeDefault();
        if (nxlinkStdio() >= 0) log_on = 1;
        else socketExit();
    }
#else
#ifdef __ANDROID__
    /* Android has no writable current folder: the port's own files go in the app's external storage folder
     * (rt_config_dir), which becomes the working folder for the files written by relative name. */
    {
        char cfg[900];
        if (rt_config_dir(cfg, sizeof cfg) && chdir(cfg) == 0) rt_log("launcher: working folder %s", cfg);
    }
#endif
#if !defined(_WIN32)
    for (int i = 1; i < argc; i++)  /* --stop: end a game this launcher left running (AppImage and tarball) */
        if (!strcmp(argv[i], "--stop")) return stop_game();
#endif
    /* An argument (or SH3_DIR) that is not the game is an error, not a reason to ask: it is what a shortcut, a
     * dropped file or a script passes, and quietly using another folder would hide the mistake. A path can be the
     * game's folder, the game's own sh3.exe, or a disc, which is read far enough to be named. */
    const char *given = NULL;
    for (int i = 1; i < argc; i++) {  /* --game <folder>: a launcher passes the copy in without moving files */
        if (!strcmp(argv[i], "--game") && i + 1 < argc) given = argv[++i];
        else if (!strncmp(argv[i], "--game=", 7)) given = argv[i] + 7;
        else if (!given && argv[i][0]) given = argv[i];
    }
    if (!given || !*given) given = getenv("SH3_DIR");
    /* A mod archive dropped on the port: install it into the game the port already knows and start that game, which
     * is what dropping it is for. It never becomes the game path. */
    if (given && zip_arg(given) && !zip_has_game(given)) {
        char zpath[700], target[700], name[128], err[600] = "";
        const char *zip = absolute_dir(given, zpath, sizeof zpath);
        given = NULL;  /* a mod archive is never the game path */
        if (!saved_game(target, sizeof target) || !game_folder(target)) {
            rt_say("That is a mod archive, and there is no game folder to install it into.\n\nStart the game once, "
                   "then drop the archive on the port again.");
            return 1;
        }
        if (chdir(target) || !mods_install(zip, name, sizeof name, err, sizeof err)) {
            rt_say(err[0] ? err : "That archive could not be installed.");
            return 1;
        }
        rt_log("launcher: installed the mod \"%s\"; starting the game", name);
    }
    if (given) {
        const char *why;
#ifdef _WIN32
        const char *suffix = strrchr(file_name(given), '.');
        if (suffix && !strcasecmp(suffix, ".zip")) {
            char unpacked[700], err[700];
            if (rt_import_archive(given, unpacked, sizeof unpacked, err, sizeof err)) {
                rt_log("launcher: %s is the game", unpacked);
                given = unpacked;
            } else {
                rt_say(err);
                return 1;
            }
        }
#endif
        why = rt_game_path(given, dir, sizeof dir);
        if (why) {
            if (!rt_last_ps2 || !rt_ps2_offer(rt_ps2_path)) rt_say(why);
            return 1;
        }
    } else {
        char here[700] = "", start[700] = "";
        if (saved_game(dir, sizeof dir) && !game_folder(dir)) dir[0] = 0;
        if (!dir[0] && port_dir(here, sizeof here) && game_folder(here)) snprintf(dir, sizeof dir, "%s", here);
        if (!dir[0] && game_folder(".")) snprintf(dir, sizeof dir, ".");
#ifdef __ANDROID__
        /* The full Android build: the game folder is Android/data/org.phoenixd123.sh3pc/files/game. */
        if (!dir[0] && android_game_dir(dir, sizeof dir)) rt_log("launcher: found the game folder at %s", dir);
#endif
        if (!dir[0]) {  /* where the picker opens: the folder it used last, if it is still there, else the AppImage's */
            if (!saved_game(start, sizeof start) || !is_folder(start)) start[0] = 0;
#if !defined(_WIN32) && !defined(__SWITCH__)
            const char *at = getenv("SH3_APPIMAGE_DIR");
            if (!at || !*at) at = getenv("SH3_LAUNCH_DIR");
            if (!start[0] && at && *at && is_folder(at)) snprintf(start, sizeof start, "%s", at);
#endif
        }
#ifdef _WIN32
#ifndef PORT_LAUNCHER_ONLY
        /* First launch: the shell's picker, until it names something that is the game or is closed. */
        while (!dir[0]) {
            char picked[700];
            const char *why;
            if (!rt_pick_game_folder(start, picked, sizeof picked)) break;
            if (!(why = rt_game_path(picked, dir, sizeof dir))) break;
            if (!rt_last_ps2 || !rt_ps2_offer(rt_ps2_path)) rt_say(why);
            dir[0] = 0;
        }
#endif /* PORT_LAUNCHER_ONLY */
#elif !defined(__SWITCH__) && !defined(__ANDROID__)
        /* Linux, unless RecompLauncher started us (it gives the folder with --game): a copy unpacked beside the
         * AppImage or where it was started from is found without a dialog. Otherwise the desktop's folder picker
         * asks. With no picker installed, the usual places are searched once; still nothing, and the launcher
         * opens with no game so Options > Game folder can say how to give the folder instead. */
        if (!under_launcher() && !dir[0]) {
            if (auto_game_dir(dir, sizeof dir, 0)) rt_log("launcher: found the game folder at %s", dir);
            else {
                while (!dir[0]) {
                    char picked[700];
                    const char *why;
                    if (!rt_pick_game_folder(start, picked, sizeof picked)) break;
                    if (!(why = rt_game_path(picked, dir, sizeof dir))) break;
                    rt_say(why);
                    if (is_folder(picked)) snprintf(start, sizeof start, "%s", picked);  /* opens where this one was */
                    dir[0] = 0;
                }
                if (!dir[0] && !have_picker() && auto_game_dir(dir, sizeof dir, 1))
                    rt_log("launcher: found the game folder at %s", dir);
            }
        }
#endif
    }
#endif
    if (!dir[0]) {
#ifdef PORT_LAUNCHER_ONLY
        /* The launcher is this program's face: open it with no game, so Options can import the download, pick the
         * folder or read a disc, instead of a console that only says sh3.exe is missing. */
        rt_log("no game folder yet: opening the launcher");
        rt_game_dir[0] = 0;  /* "." is only a default; the launcher must know it has no game */
        launcher_run();
        return 0;
#elif defined(__ANDROID__)
        /* A full Android build with no game folder yet keeps going: the launcher runs on the game thread below,
         * after the runtime is set up, says where the game goes, and Options > Game folder picks the folder up.
         * Its Play then starts the game from the folder the launcher found. */
        rt_log("no game folder yet: the launcher opens first (put the game in Android/data/org.phoenixd123.sh3pc/files/game)");
        rt_game_dir[0] = 0;
#else
        rt_log("no game folder: pass the Silent Hill 3 folder as the first argument, set SH3_DIR, or put the "
               "port's executable in the game folder (sh3.exe and data/ beside it)");
        return 1;
#endif
    }
    if (dir[0]) {
        char full[700];
        const char *root = absolute_dir(dir, full, sizeof full);
        snprintf(rt_game_dir, sizeof rt_game_dir, "%s", root);
        if (chdir(rt_game_dir)) rt_fatal("cannot enter %s", rt_game_dir);
#ifndef __SWITCH__
        save_game(rt_game_dir);
#endif
        long bytes = exe_bytes(rt_game_dir);
        if (bytes != GAME_EXE_BYTES)
            rt_log("warning: sh3.exe is %ld bytes; this build's recompiled code is the %ld-byte copy, so a different "
                   "executable will crash (see README, \"Where the game files come from\")", bytes, (long)GAME_EXE_BYTES);
        mods_init();  /* mods/ under the game folder, before anything loads an asset */
    } else {
        rt_game_dir[0] = 0;  /* Android full build: the launcher picks the folder before the game starts */
    }
    rt_trace = getenv("SH3_TRACE") != NULL;
    if (getenv("SH3_COVER")) cover_from = abs(atoi(getenv("SH3_COVER"))), cover_all = atoi(getenv("SH3_COVER")) < 0;
    if (getenv("SH3_ORACLE")) sscanf(getenv("SH3_ORACLE"), "%x,%u", &oracle_va, &oracle_nth);

    host_crash_handlers(on_crash);
    arena_init();
    recomp_dispatch_init();
#ifdef __APPLE__
    /* SDL's macOS video backend (Cocoa) has to run on the main thread: a window made on another thread ends the
     * process. The game thread is this thread on macOS. */
    host_thread_adopt();
    game_thread(NULL);
    return 0;
#else
    host_thread_start(game_thread, NULL, 16u << 20);
    for (;;) sleep(1000);
#endif
}

#ifndef __SWITCH__  /* the launcher rows and the pickers are Windows-only */
/* What a path is, for the Options "Check this copy" row: rt_game_path does the following (it owns the folder,
 * sh3.exe and disc cases and their wording), and the two other kinds a player can drop are told apart here. */
int rt_check_copy(const char *path, char *dir, size_t n, char *msg, size_t mn) {
    const char *why = rt_game_path(path, dir, n);
    const char *base = file_name(path), *dot = strrchr(base, '.');
    if (!why) {
        snprintf(msg, mn,
                 "That is an installed copy of Silent Hill 3 for PC: sh3.exe and data/ are in\n\n%s\n\n"
                 "Use it as the game folder now?", dir);
        return RT_COPY_GAME;
    }
    if (rt_last_ps2) {
        snprintf(msg, mn, "%s", why);
        return RT_COPY_PS2;
    }
    if (rt_last_pc) {
        snprintf(msg, mn, "%s", why);
        return RT_COPY_PC_DISC;
    }
    if (dot && !strcasecmp(dot + 1, "zip")) {
        if (zip_has_game(path)) {
            snprintf(msg, mn,
                     "That is the Full-Rip download: sh3.exe and data/ are inside\n\n%s\n\n"
                     "Import it now? It unpacks beside the zip.", path);
            return RT_COPY_DOWNLOAD;
        }
        snprintf(msg, mn, "That .zip has no sh3.exe and data/: it is a mod archive, not the game.\n\n"
                          "Options > Install a mod installs it.");
        return RT_COPY_MOD;
    }
    snprintf(msg, mn, "%s", why);
    return RT_COPY_OTHER;
}

void rt_open_url(const char *url) {
#ifdef _WIN32
    ShellExecuteA(NULL, "open", url, NULL, NULL, SW_SHOWNORMAL);
#elif defined(__APPLE__)
    pid_t p = fork();  /* `open <url>`: the default browser, as a double-click would */
    if (p == 0) {
        execl("/usr/bin/open", "open", url, (char *)NULL);
        _exit(127);
    }
    if (p > 0) {
        int st;
        while (waitpid(p, &st, 0) < 0 && errno == EINTR) {}
    }
#else
    (void)url;
#endif
}
#endif /* !__SWITCH__ */


#if defined(_WIN32) && defined(PORT_GUI)
#include <windows.h>  /* WINAPI and the entry point's types */
/* The release is linked as a Windows program (-mwindows), so there is no console behind the launcher. mingw's
 * entry point calls this; it hands the command line to the same main the console builds use. */
int __stdcall WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    (void)inst;
    (void)prev;
    (void)cmd;
    (void)show;
    return main(__argc, __argv);
}
#endif
