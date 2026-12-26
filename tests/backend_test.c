/* Raylib backend test. Needs a display and uses a hidden window.
 *
 * Invariants:
 *   1. Drawing text, shutting down, starting again and drawing text is clean.
 *   2. Text with a font id that was never loaded is measured and drawn with
 *      the default font, both just past the font table and far past it.
 * */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

#include "ccompose.h"

#define SKIPPED 77

static void frame(void) {
  CC_Begin();
  Column("root", .layout = {.sizing = {Grow(), Grow()}}) {
    Text("hello", .fontSize = 20);
    Text("hello", .fontId = 16, .fontSize = 20);
    Text("hello", .fontId = 4000, .fontSize = 20);
  }
  CC_RenderCommandArray cmds = CC_End();

  float width[3];
  int texts = 0;
  for (int32_t i = 0; i < cmds.length; ++i) {
    CC_RenderCommand *c = CC_RenderCommandArray_Get(&cmds, i);
    if (c && c->commandType == CLAY_RENDER_COMMAND_TYPE_TEXT) {
      assert(texts < 3);
      width[texts++] = c->boundingBox.width;
    }
  }
  assert(texts == 3 && width[0] > 0.0f);
  assert(width[1] == width[0] && width[2] == width[0]);
}

int main(void) {
#ifdef __linux__
  if (getenv("DISPLAY") == NULL && getenv("WAYLAND_DISPLAY") == NULL) {
    puts("no display, skipped");
    return SKIPPED;
  }
#endif
  SetTraceLogLevel(LOG_WARNING);
  CC_SetWindowFlags(FLAG_WINDOW_HIDDEN);
  for (int session = 0; session < 3; ++session) {
    CC_Init();
    frame();
    frame();
    CC_Shutdown();
  }
  return 0;
}
