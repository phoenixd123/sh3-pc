/* tests/pick_test.c: force_mode (src/game/sh3.c) with the real wrappers, over a fake guest memory and stub
 * bridges. A device reset to the game's own mode at startup must not change resolution=; a pick from the game's
 * display Options must. No game code: every sub_*_gen is a stub. Run: bash tests/run.sh (default mode, and the
 * "disp" mode with a copied savedata/disp.ini). */
#include "recomp_types.h"
#include <stdio.h>
#include <string.h>

/* The guest's registers and memory: 0x00000000.. in the test's own buffer. */
ptrdiff_t g_xbox_mem_offset;
RECOMP_TLS uint32_t g_eax, g_ecx, g_edx, g_esp, g_ebx, g_esi, g_edi;
RECOMP_TLS double g_fp_stack[8];
RECOMP_TLS int g_fp_top;
int g_force_return;
uint32_t g_xbox_code_lo, g_xbox_code_hi;

static uint8_t guest[0x740000];  /* holds the game's globals the wrappers touch (0x72C780..0x72C78C) */

/* The runtime the wrappers call, stubbed: rt_set_resolution follows the real one (rt_res_* follow the pick,
 * resolution= is written), rt_disp_mode_size answers with the disp.ini size when one is given. */
int rt_frame;
uint32_t rt_res_w = 1280, rt_res_h = 720;
int rt_ws = 1;
static int have_disp, sets;
static uint32_t disp_w, disp_h, set_w, set_h;

void rt_log(const char *fmt, ...) { (void)fmt; }
void host_arena_commit(uint32_t va, uint32_t len) { (void)va; (void)len; }
uint32_t guest_call(uint32_t va, int nargs, const uint32_t *args, int stdcall) {
    (void)va, (void)nargs, (void)args, (void)stdcall;
    return 0;
}
int rt_disp_mode_size(uint32_t *w, uint32_t *h) {
    if (!have_disp) return 0;
    *w = disp_w, *h = disp_h;
    return 1;
}
int rt_set_resolution(uint32_t w, uint32_t h) {
    sets++;
    set_w = w, set_h = h, rt_res_w = w, rt_res_h = h;
    return 1;
}

/* The recompiled bodies the wrappers run after force_mode. */
void sub_004193A0_gen(void) {}
void sub_00419760_gen(void) {}
void sub_00416AE0_gen(void) {}
void sub_00416B70_gen(void) {}
void sub_0043AB80_gen(void) {}
void sub_0043ABC0_gen(void) {}
void sub_00495B60_gen(void) {}

void sub_004193A0(void);  /* creates the device */
void sub_00419760(void);  /* resets it after a mode change */

static int fails, checks;
#define CHECK(cond, ...)                 \
    do {                                 \
        checks++;                        \
        if (!(cond)) {                   \
            printf("FAIL: ");            \
            printf(__VA_ARGS__);         \
            printf("\n");                \
            fails++;                     \
        }                                \
    } while (0)

static void want_mode(uint32_t w, uint32_t h) { MEM32(0x72C780) = w; MEM32(0x72C784) = h; }
static void reset_at(int frame, uint32_t w, uint32_t h) {
    rt_frame = frame;
    want_mode(w, h);
    sub_00419760();
}
/* After every wrapper call the game's wanted mode and 2D size are the port's. */
static int port_mode(void) {
    return MEM32(0x72C780) == rt_res_w && MEM32(0x72C784) == rt_res_h && MEM32(0x72C788) == rt_res_w &&
           MEM32(0x72C78C) == rt_res_h;
}

int main(int argc, char **argv) {
    g_xbox_mem_offset = (ptrdiff_t)guest;
    if (argc > 1 && !strcmp(argv[1], "disp")) {
        /* A copied savedata/disp.ini (size=800x600) the game applies after it created the device at 1280x720. */
        have_disp = 1, disp_w = 800, disp_h = 600;
        rt_frame = 0;
        want_mode(1280, 720);
        sub_004193A0();
        reset_at(20, 800, 600);
        CHECK(sets == 0 && rt_res_w == 1280 && rt_res_h == 720 && port_mode(),
              "a startup reset to the disp.ini size 800x600 changed resolution= to %ux%u", set_w, set_h);
        reset_at(25, 640, 480);
        CHECK(sets == 1 && set_w == 640 && set_h == 480 && rt_res_w == 640 && rt_res_h == 480 && port_mode(),
              "a pick of 640x480 after the disp.ini mode was not taken (sets %d)", sets);
    } else {
        /* Device creation: the game wants its own default 640x480 at frame 0. */
        rt_frame = 0;
        want_mode(640, 480);
        sub_004193A0();
        CHECK(rt_res_w == 1280 && rt_res_h == 720, "the port's resolution changed at device creation");
        CHECK(port_mode(), "the wanted mode after device creation is not the port's %ux%u", rt_res_w, rt_res_h);

        /* The game's own default comes back through a reset after the first frames: not a pick. */
        reset_at(30, 640, 480);
        CHECK(sets == 0 && rt_res_w == 1280 && rt_res_h == 720 && port_mode(),
              "a startup reset to the game's own 640x480 was saved (sets %d)", sets);

        /* A mode that is not in the screen's list is not taken either. */
        reset_at(31, 1366, 768);
        CHECK(sets == 0 && rt_res_w == 1280 && port_mode(), "1366x768, not offered, was taken (sets %d)", sets);

        /* A pick from the game's display Options is taken. */
        reset_at(32, 1024, 768);
        CHECK(sets == 1 && set_w == 1024 && set_h == 768 && rt_res_w == 1024 && rt_res_h == 768 && port_mode(),
              "a pick of 1024x768 was not taken (sets %d)", sets);

        /* After a pick the wanted mode is the player's: the game's own 640x480 is taken now, and so is 1280x960. */
        reset_at(40, 640, 480);
        CHECK(sets == 2 && set_w == 640 && set_h == 480 && rt_res_w == 640 && rt_res_h == 480 && port_mode(),
              "640x480 after an earlier pick was not taken (sets %d)", sets);
        reset_at(50, 1280, 960);
        CHECK(sets == 3 && set_w == 1280 && set_h == 960 && rt_res_w == 1280 && rt_res_h == 960 && port_mode(),
              "1280x960 after an earlier pick was not taken (sets %d)", sets);
    }
    if (fails) printf("%d of %d check(s) failed\n", fails, checks);
    else printf("pick: all %d checks passed\n", checks);
    return fails != 0;
}
