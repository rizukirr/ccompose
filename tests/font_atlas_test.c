/* Headless test - cc__font_wanted_sizes.
 *
 * Invariants:
 *   1. Each font id gets the largest fontSize drawn with it.
 *   2. A size above CC_FONT_MAX_ATLAS_SIZE is capped.
 *   3. Commands that are not text are ignored.
 *   4. Sizes round up to a multiple of 16 before the cap.
 *   5. Font ids at or past count are left alone.
 * */

#include <assert.h>

#include "../src/internal.h"

static void set_text(Clay_RenderCommand *cmd, int font, int size) {
  cmd->commandType = CLAY_RENDER_COMMAND_TYPE_TEXT;
  cmd->renderData.text.fontId = (uint16_t)font;
  cmd->renderData.text.fontSize = (uint16_t)size;
}

int main(void) {
  Clay_RenderCommand cmds[5] = {0};
  set_text(&cmds[0], 1, 20);
  set_text(&cmds[1], 1, 48);
  set_text(&cmds[2], 2, 300);
  /* A rectangle shares the render data union, so its bytes can look like a
   * large text size. */
  cmds[3].commandType = CLAY_RENDER_COMMAND_TYPE_RECTANGLE;
  cmds[3].renderData.text.fontId = 3;
  cmds[3].renderData.text.fontSize = 99;
  set_text(&cmds[4], 9, 40);

  Clay_RenderCommandArray arr = {
      .capacity = 5, .length = 5, .internalArray = cmds};
  int want[4] = {0, 0, 0, 0};
  cc__font_wanted_sizes(arr, want, 4);
  assert(want[0] == 0);
  assert(want[1] == 48);
  assert(want[2] == CC_FONT_MAX_ATLAS_SIZE);
  assert(want[3] == 0);

  Clay_RenderCommand one[1] = {0};
  set_text(&one[0], 3, 20);
  Clay_RenderCommandArray small = {
      .capacity = 1, .length = 1, .internalArray = one};
  int round[4] = {0, 0, 0, 0};
  cc__font_wanted_sizes(small, round, 4);
  assert(round[3] == 32);

  Clay_RenderCommandArray none = {0};
  int zero[4] = {0, 0, 0, 0};
  cc__font_wanted_sizes(none, zero, 4);
  assert(zero[1] == 0);
  return 0;
}
