/* Raylib backend test - a window that cannot open.
 *
 * Linux only. It opens one window, then points the process at displays that
 * do not exist. The first window has to work because raylib 5.5 crashes in
 * InitWindow when the first one fails, before ccompose can check it.
 *
 * Invariant: CC_Init exits instead of returning without a window.
 * */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "ccompose.h"

#define SKIPPED 77

static void exited(void) { _exit(EXIT_SUCCESS); }

int main(void) {
  if (getenv("DISPLAY") == NULL && getenv("WAYLAND_DISPLAY") == NULL) {
    puts("no display, skipped");
    return SKIPPED;
  }
  SetTraceLogLevel(LOG_WARNING);
  CC_SetWindowFlags(FLAG_WINDOW_HIDDEN);
  CC_Init();
  CC_Shutdown();

  setenv("DISPLAY", ":9999", 1);
  setenv("WAYLAND_DISPLAY", "ccompose-no-such-display", 1);
  atexit(exited);
  CC_Init();
  fputs("CC_Init returned without a window\n", stderr);
  _exit(EXIT_FAILURE);
}
