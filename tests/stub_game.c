/* tests/stub_game.c: stands in for the copy's own sh3.exe in tests/play_e2e.sh. It runs until it is ended, and it
 * only writes stub-survived.txt if it is still alive after six seconds - so the test can prove the kill from the
 * launcher's side alone, without looking for processes by name.
 *
 *   zig cc -target x86_64-windows-gnu tests/stub_game.c -o build/tests/play/game/sh3.exe
 */
#include <stdio.h>
#include <windows.h>

/* The 2003 sh3.exe empties savedata/disp.ini when it starts and writes it again only on a clean exit. The stub does
 * the same, and notes how many bytes the file had when it started: the tests check that the launcher keeps the
 * settings and puts them back. */
static void start_like_the_game(void) {
    FILE *f = fopen("savedata/disp.ini", "rb");
    long n = -1;
    if (f) {
        fseek(f, 0, SEEK_END);
        n = ftell(f);
        fclose(f);
    }
    f = fopen("stub-saw-disp.txt", "w");
    if (f) {
        fprintf(f, "%ld\n", n);
        fclose(f);
    }
    if (n >= 0) {
        f = fopen("savedata/disp.ini", "wb");
        if (f) fclose(f);
    }
}

static void hang_then_survive(void) {
    start_like_the_game();
    Sleep(6000);
    FILE *f = fopen("stub-survived.txt", "w");
    if (f) fclose(f);
}

/* Both entries, so the stub builds however the test links it (console or the windows subsystem). */
int main(void) {
    hang_then_survive();
    return 0;
}

int WINAPI WinMain(HINSTANCE h, HINSTANCE prev, LPSTR cmd, int show) {
    (void)h;
    (void)prev;
    (void)cmd;
    (void)show;
    hang_then_survive();
    return 0;
}
