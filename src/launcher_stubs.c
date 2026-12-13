/* The launcher-only build has no lifted code (src/recomp/gen is empty), so the ten things the runtime and the game
 * glue drag in are defined here instead. Nothing in the launcher calls them: Play starts the copy's own sh3.exe, and
 * the port itself is a build made from that copy with tools/regen.sh. build/wcheck.sh stubs the same list for
 * Windows, where CMake's launcher-only branch never ran. */
#ifdef PORT_LAUNCHER_ONLY
#include "runtime/rt.h"

void xbe_entry_point(void) { rt_fatal("this build has no game code: run tools/regen.sh for the port itself"); }
recomp_func_t recomp_lookup(uint32_t va) { (void)va; return NULL; }
recomp_func_t recomp_lookup_manual(uint32_t va) { (void)va; return NULL; }
/* src/game/sh3.c: hooks into the game's own code, which is not in this build. */
void game_init(void) {}
int recomp_dispatch_init(void) { return 0; }  /* no flat table was built: 0, the search path, with nothing in it */

/* src/game/sh3.c's replacements by address call their lifted originals; that file is not in this build. */
void sub_00416AE0_gen(void) {}
void sub_00416B70_gen(void) {}
void sub_004193A0_gen(void) {}
void sub_00419760_gen(void) {}
void sub_0043AB80_gen(void) {}
void sub_0043ABC0_gen(void) {}
void sub_00495B60_gen(void) {}
#endif
