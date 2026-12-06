/* Headless test - Toggle and Segmented.
 *
 * Invariants:
 *   1. A press over the Toggle track flips the state and returns true on
 *      that frame only, and the knob moves to the other side.
 *   2. A press over segment 1 sets selected to 1 and returns true on that
 *      frame only, and only that segment draws selectedColor.
 *   3. Custom colours from the options reach the render commands.
 * */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>

#include "ccompose.h"

static const CC_Color ON = {10, 200, 30, 255};
static const CC_Color OFF = {200, 20, 40, 255};
static const CC_Color KNOB = {250, 240, 5, 255};
static const CC_Color TRACK = {30, 30, 90, 255};
static const CC_Color SEL = {120, 0, 220, 255};

static const char *const LABELS[] = {"One", "Two", "Three"};

static bool saw_error = false;

static void err_handler(CC_ErrorData err) {
  saw_error = true;
  fprintf(stderr, "clay error: %.*s\n", (int)err.errorText.length,
          err.errorText.chars);
}

static bool on = false;
static int selected = 0;
static bool toggle_ret = false;
static bool seg_ret = false;

static CC_RenderCommandArray frame(CC_Vector2 pointer, bool down) {
  Clay_SetPointerState(pointer, down);
  CC_Begin();
  Column("Root", .layout = {.sizing = {Grow(), Grow()}}) {
    toggle_ret =
        Toggle("Sw", &on, .onColor = ON, .offColor = OFF, .knobColor = KNOB);
    seg_ret = Segmented("Seg", LABELS, 3, &selected, .color = TRACK,
                        .selectedColor = SEL);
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

/* The one rectangle drawn in KNOB, the knob has no id of its own. */
static CC_RenderCommand *knob_of(CC_RenderCommandArray cmds) {
  CC_RenderCommand *found = NULL;
  for (int32_t i = 0; i < cmds.length; ++i) {
    CC_RenderCommand *c = CC_RenderCommandArray_Get(&cmds, i);
    if (c && c->commandType == CLAY_RENDER_COMMAND_TYPE_RECTANGLE &&
        same(c->renderData.rectangle.backgroundColor, KNOB)) {
      assert(found == NULL && "more than one knob");
      found = c;
    }
  }
  assert(found && "no knob rectangle");
  return found;
}

static CC_Vector2 center(CC_BoundingBox bb) {
  return (CC_Vector2){bb.x + bb.width / 2.0f, bb.y + bb.height / 2.0f};
}

int main(void) {
  CC_SetViewport(400.0f, 300.0f);
  CC_SetErrorHandler(err_handler);
  CC_Init();

  CC_Vector2 away = {390, 290};
  CC_RenderCommandArray cmds = frame(away, false);

  /* Toggle starts off, in OFF with the knob on the left. */
  CC_RenderCommand *sw = rect_of(cmds, "Sw");
  assert(sw && same(sw->renderData.rectangle.backgroundColor, OFF));
  CC_BoundingBox track = sw->boundingBox;
  assert(track.width == 44.0f && track.height == 24.0f);
  float knob_off_x = knob_of(cmds)->boundingBox.x;
  assert(knob_off_x == track.x + 3.0f && "knob not at the left inset");
  assert(!toggle_ret && !seg_ret);

  /* Hover without a press changes nothing. */
  CC_Vector2 over_sw = center(track);
  frame(over_sw, false);
  assert(!toggle_ret && !on && "hover alone flipped the toggle");

  /* Press flips it, returns true, the knob moves right, track is ON. */
  cmds = frame(over_sw, true);
  assert(toggle_ret && on && "press did not flip the toggle");
  sw = rect_of(cmds, "Sw");
  assert(sw && same(sw->renderData.rectangle.backgroundColor, ON));
  float knob_on_x = knob_of(cmds)->boundingBox.x;
  assert(knob_on_x > knob_off_x && "knob did not move");
  assert(knob_on_x + knob_of(cmds)->boundingBox.width ==
             track.x + track.width - 3.0f &&
         "knob not at the right inset");

  /* Holding the pointer down is not a new press. */
  frame(over_sw, true);
  assert(!toggle_ret && on && "held pointer flipped again");

  /* Release and press again flips back. */
  frame(over_sw, false);
  assert(!toggle_ret && on);
  frame(over_sw, true);
  assert(toggle_ret && !on && "second press did not flip back");
  frame(away, false);

  /* Segmented: segment 0 selected, track in TRACK. */
  cmds = frame(away, false);
  CC_RenderCommand *seg = rect_of(cmds, "Seg");
  assert(seg && same(seg->renderData.rectangle.backgroundColor, TRACK));
  CC_RenderCommand *s1 = rect_of(cmds, CC_IdI("Seg", 1));
  assert(s1 == NULL && "unselected segment drew a background");
  CC_RenderCommand *s0 = rect_of(cmds, CC_IdI("Seg", 0));
  assert(s0 && same(s0->renderData.rectangle.backgroundColor, SEL));

  /* Find segment 1 by its layout data and press it. */
  Clay_ElementData d1 = Clay_GetElementData(CC_SID(CC__Str(CC_IdI("Seg", 1))));
  assert(d1.found);
  CC_Vector2 over_s1 = center(d1.boundingBox);
  frame(over_s1, false);
  assert(!seg_ret && selected == 0 && "hover alone changed the selection");
  cmds = frame(over_s1, true);
  assert(seg_ret && selected == 1 && "press did not select segment 1");
  for (int i = 0; i < 3; ++i) {
    CC_RenderCommand *r = rect_of(cmds, CC_IdI("Seg", i));
    bool sel = r && same(r->renderData.rectangle.backgroundColor, SEL);
    assert(sel == (i == 1) && "selectedColor on the wrong segment");
  }
  assert(!toggle_ret && !on && "segment press touched the toggle");

  cmds = frame(over_s1, true);
  assert(!seg_ret && selected == 1 && "held pointer reported a new press");

  assert(!saw_error && "Clay error leaked");

  CC_Shutdown();
  printf("toggle ok\n");
  return 0;
}
