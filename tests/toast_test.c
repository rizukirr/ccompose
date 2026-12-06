/* Headless test - CC_ShowToast and Toast.
 *
 * Invariants:
 *   1. Before any CC_ShowToast, Toast() draws nothing and returns false.
 *   2. A shown toast draws its text and keeps frames coming.
 *   3. A new CC_ShowToast replaces the old message.
 *   4. Once its time runs out it draws nothing and stops asking for
 *      frames.
 *   5. CC_ShowToast(NULL, ...) hides it.
 *   6. The message is cut at 255 bytes.
 *   7. CC_Shutdown clears it.
 * */

#include <assert.h>
#include <stdbool.h>
#include <string.h>

#include "ccompose.h"

extern bool cc__redraw_wanted;

static void wait_at_least(double seconds) {
  double start = CC_Time();
  while (CC_Time() - start < seconds) {
  }
}

/* Length of the first text command equal to `want`, or of the first text
 * command at all when `want` is NULL. -1 when none matches. */
static int find_text(CC_RenderCommandArray cmds, const char *want) {
  for (int32_t i = 0; i < cmds.length; i++) {
    CC_RenderCommand *cmd = CC_RenderCommandArray_Get(&cmds, i);
    if (cmd->commandType != CLAY_RENDER_COMMAND_TYPE_TEXT)
      continue;
    Clay_StringSlice s = cmd->renderData.text.stringContents;
    if (want == NULL)
      return s.length;
    if ((size_t)s.length == strlen(want) &&
        memcmp(s.chars, want, (size_t)s.length) == 0)
      return s.length;
  }
  return -1;
}

static bool has_text(CC_RenderCommandArray cmds, const char *want) {
  return find_text(cmds, want) >= 0;
}

static bool frame(CC_RenderCommandArray *out) {
  CC_Begin();
  bool shown = Toast();
  *out = CC_End();
  return shown;
}

static void empty_frame(void) {
  CC_Begin();
  CC_End();
}

int main(void) {
  CC_SetViewport(800, 600);
  CC_Init();
  CC_RenderCommandArray cmds;
  bool shown;

  shown = frame(&cmds);
  assert(!shown);
  assert(!has_text(cmds, NULL));

  CC_ShowToast("Saved", 0.05);
  shown = frame(&cmds);
  assert(shown);
  assert(has_text(cmds, "Saved"));
  assert(cc__redraw_wanted);

  CC_ShowToast("Second", 0.05);
  shown = frame(&cmds);
  assert(shown);
  assert(has_text(cmds, "Second"));
  assert(!has_text(cmds, "Saved"));

  wait_at_least(0.06);
  shown = frame(&cmds);
  assert(!shown);
  assert(!has_text(cmds, NULL));
  wait_at_least(0.15);
  empty_frame();
  assert(!cc__redraw_wanted);

  /* The first frame uses up CC_ShowToast's one-frame request, so the
   * second frame only wants a redraw if Toast itself asks for one. */
  CC_ShowToast("Long", 1.0);
  frame(&cmds);
  frame(&cmds);
  assert(cc__redraw_wanted);
  CC_ShowToast(NULL, 0);

  CC_ShowToast("x", 0);
  shown = frame(&cmds);
  assert(shown);
  assert(has_text(cmds, "x"));
  CC_ShowToast(NULL, 0);
  shown = frame(&cmds);
  assert(!shown);
  assert(!has_text(cmds, NULL));

  char longmsg[301];
  memset(longmsg, 'a', 300);
  longmsg[300] = '\0';
  CC_ShowToast(longmsg, 1.0);
  shown = frame(&cmds);
  assert(shown);
  assert(find_text(cmds, NULL) == 255);

  /* A 2 byte character at bytes 254 and 255 would be split by the cut, so
   * it is dropped whole. */
  char utf8msg[257];
  memset(utf8msg, 'a', 254);
  utf8msg[254] = '\xC3';
  utf8msg[255] = '\xA9';
  utf8msg[256] = '\0';
  CC_ShowToast(utf8msg, 1.0);
  shown = frame(&cmds);
  assert(shown);
  assert(find_text(cmds, NULL) == 254);

  CC_ShowToast("Kept", 10);
  CC_Shutdown();
  CC_SetViewport(800, 600);
  CC_Init();
  shown = frame(&cmds);
  assert(!shown);
  assert(!has_text(cmds, NULL));

  CC_Shutdown();
  return 0;
}
