/* Headless test - Stepper.
 *
 * Invariants:
 *   1. A press over minus lowers the value by step and a press over plus
 *      raises it, the call returns true on the press frame only, and the
 *      new value is in the text render command.
 *   2. With .min = 0, .max = 2 the value stays in 0 to 2, and a press at
 *      a bound returns false. INT_MAX plus a step does not overflow.
 *   3. Custom colours from the options reach the render commands.
 * */

#include <assert.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ccompose.h"

static const CC_Color TRACK = {30, 30, 90, 255};
static const CC_Color BTN = {10, 200, 30, 255};
static const CC_Color TEXT = {200, 20, 40, 255};
static const CC_Color BTN_TEXT = {250, 240, 5, 255};

static bool saw_error = false;

static void err_handler(CC_ErrorData err) {
  saw_error = true;
  fprintf(stderr, "clay error: %.*s\n", (int)err.errorText.length,
          err.errorText.chars);
}

static int plain = 5;
static int bounded = 1;
static int big = INT_MAX;
static bool plain_ret = false;
static bool bounded_ret = false;
static bool big_ret = false;

static CC_RenderCommandArray frame(CC_Vector2 pointer, bool down) {
  Clay_SetPointerState(pointer, down);
  CC_Begin();
  Column("Root", .layout = {.sizing = {Grow(), Grow()}}) {
    plain_ret = Stepper("Plain", &plain, .color = TRACK, .buttonColor = BTN,
                        .textColor = TEXT, .buttonTextColor = BTN_TEXT);
    bounded_ret = Stepper("Bound", &bounded, .min = 0, .max = 2);
    big_ret = Stepper("Big", &big, .step = 3);
  }
  return CC_End();
}

static bool same(CC_Color a, CC_Color b) {
  return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

/* The rectangle emitted for id, or NULL. */
static CC_RenderCommand *rect_of(CC_RenderCommandArray cmds, const char *id) {
  uint32_t want = CC_SID(CC__Str(id)).id;
  for (int32_t i = 0; i < cmds.length; ++i) {
    CC_RenderCommand *c = CC_RenderCommandArray_Get(&cmds, i);
    if (c && c->commandType == CLAY_RENDER_COMMAND_TYPE_RECTANGLE &&
        c->id == want)
      return c;
  }
  return NULL;
}

/* Number of text commands whose string is s, drawn in color. */
static int text_count(CC_RenderCommandArray cmds, const char *s,
                      CC_Color color) {
  int n = 0;
  size_t len = strlen(s);
  for (int32_t i = 0; i < cmds.length; ++i) {
    CC_RenderCommand *c = CC_RenderCommandArray_Get(&cmds, i);
    if (c == NULL || c->commandType != CLAY_RENDER_COMMAND_TYPE_TEXT)
      continue;
    Clay_StringSlice str = c->renderData.text.stringContents;
    if ((size_t)str.length == len && memcmp(str.chars, s, len) == 0 &&
        same(c->renderData.text.textColor, color))
      ++n;
  }
  return n;
}

static CC_Vector2 center_of(const char *id) {
  CC_ElementData d = CC_ElementDataOf(id);
  assert(d.found && "element not laid out");
  CC_BoundingBox bb = d.boundingBox;
  return (CC_Vector2){bb.x + bb.width / 2.0f, bb.y + bb.height / 2.0f};
}

static const CC_Vector2 AWAY = {390, 290};

/* Hover, then press over id. Returns the press frame's commands. */
static CC_RenderCommandArray press(const char *id) {
  CC_Vector2 at = center_of(id);
  frame(at, false);
  return frame(at, true);
}

int main(void) {
  CC_SetViewport(400.0f, 300.0f);
  CC_SetErrorHandler(err_handler);
  CC_Init();

  CC_RenderCommandArray cmds = frame(AWAY, false);
  frame(AWAY, false);
  assert(!plain_ret && !bounded_ret && !big_ret);

  /* Goal 3: custom colours reach the render commands. */
  CC_RenderCommand *track = rect_of(cmds, "Plain");
  assert(track && same(track->renderData.rectangle.backgroundColor, TRACK));
  CC_RenderCommand *dec = rect_of(cmds, "Plain.dec");
  assert(dec && same(dec->renderData.rectangle.backgroundColor, BTN));
  CC_RenderCommand *inc = rect_of(cmds, "Plain.inc");
  assert(inc && same(inc->renderData.rectangle.backgroundColor, BTN));
  assert(text_count(cmds, "5", TEXT) == 1 && "value text not in TEXT");
  assert(text_count(cmds, "-", BTN_TEXT) == 1 && "minus not in BTN_TEXT");
  assert(text_count(cmds, "+", BTN_TEXT) == 1 && "plus not in BTN_TEXT");
  /* Defaults: transparent track and buttons draw no rectangle, height 32. */
  assert(rect_of(cmds, "Bound") == NULL && rect_of(cmds, "Bound.inc") == NULL);
  assert(CC_ElementDataOf("Bound").boundingBox.height == 32.0f);
  assert(CC_ElementDataOf("Bound.dec").boundingBox.width == 32.0f);

  /* Goal 1: hover alone changes nothing. */
  frame(center_of("Plain.dec"), false);
  assert(!plain_ret && plain == 5 && "hover alone changed the value");

  /* Minus lowers by one step, true on the press frame only. */
  cmds = frame(center_of("Plain.dec"), true);
  assert(plain_ret && plain == 4 && "minus did not lower the value");
  assert(text_count(cmds, "4", TEXT) == 1 && "new value not drawn");
  frame(center_of("Plain.dec"), true);
  assert(!plain_ret && plain == 4 && "held pointer pressed again");
  frame(AWAY, false);
  assert(!plain_ret);

  /* Plus raises by one step. */
  cmds = press("Plain.inc");
  assert(plain_ret && plain == 5 && "plus did not raise the value");
  assert(text_count(cmds, "5", TEXT) == 1 && "new value not drawn");
  frame(center_of("Plain.inc"), true);
  assert(!plain_ret && plain == 5);
  assert(!bounded_ret && bounded == 1 && "press leaked to another stepper");

  /* Goal 2: plus three times from 1 stops at 2. */
  bool rets[3];
  for (int i = 0; i < 3; ++i) {
    press("Bound.inc");
    rets[i] = bounded_ret;
    assert(bounded >= 0 && bounded <= 2);
  }
  assert(rets[0] && !rets[1] && !rets[2] && bounded == 2);

  /* Minus three times from 2 stops at 0. */
  for (int i = 0; i < 3; ++i) {
    cmds = press("Bound.dec");
    rets[i] = bounded_ret;
    assert(bounded >= 0 && bounded <= 2);
  }
  assert(rets[0] && rets[1] && !rets[2] && bounded == 0);
  assert(text_count(cmds, "0", CC_GetGlobalFontColor()) == 1);

  /* INT_MAX plus a step stays INT_MAX and reports no change. */
  press("Big.inc");
  assert(!big_ret && big == INT_MAX && "INT_MAX overflowed");
  press("Big.dec");
  assert(big_ret && big == INT_MAX - 3);

  assert(plain == 5 && "other presses touched Plain");
  assert(!saw_error && "Clay error leaked");

  CC_Shutdown();
  printf("stepper ok\n");
  return 0;
}
