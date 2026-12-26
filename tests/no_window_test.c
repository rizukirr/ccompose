/* Raylib backend test - a window that cannot open.
 *
 * Linux only: it points the process at displays that do not exist.
 *
 * Invariant: CC_Init exits instead of returning without a window.
 * */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "ccompose.h"

static void exited(void) { _exit(EXIT_SUCCESS); }

int main(void) {
  setenv("DISPLAY", ":9999", 1);
  setenv("WAYLAND_DISPLAY", "ccompose-no-such-display", 1);
  atexit(exited);
  CC_Init();
  fputs("CC_Init returned without a window\n", stderr);
  _exit(EXIT_FAILURE);
}
