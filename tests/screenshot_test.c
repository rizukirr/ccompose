/* Headless test - CC_Screenshot.
 *
 * Invariant: with no window to read, CC_Screenshot returns false and
 * writes no file, before CC_Init, after a frame, and for a NULL path. */

#include <assert.h>
#include <stdio.h>

#include "ccompose.h"

static const char *shot = "ccompose_screenshot_test.png";

static int file_exists(const char *path) {
  FILE *f = fopen(path, "rb");
  if (f == NULL)
    return 0;
  fclose(f);
  return 1;
}

int main(void) {
  remove(shot);

  assert(!CC_Screenshot(shot));
  assert(!CC_Screenshot(NULL));

  CC_Init();
  CC_Begin();
  Column("root", .layout = {.sizing = {Grow(), Grow()}}) {}
  CC_End();

  assert(!CC_Screenshot(shot));
  assert(!CC_Screenshot(NULL));
  assert(!file_exists(shot));

  CC_Shutdown();
  printf("screenshot_test: ok\n");
  return 0;
}
