/* Headless test - CC_ wrappers for element data, bounded sizing and
 * pointer capture, so apps need no Clay_ or CLAY_ names.
 *
 * Invariants:
 *   1. CC_ElementDataOf("id") finds a declared element and reports its box.
 *   2. CC_ElementDataOf on an id that was never declared reports not found.
 *   3. GrowMinMax(min, max) grows but stops at max.
 *   4. GrowMinMax(min, max) keeps min when there is not enough room.
 *   5. FitMinMax(min, 0) is at least min wide around a smaller child.
 *   6. CC_POINTER_CAPTURE_MODE_PASSTHROUGH is Clay's passthrough mode.
 * */

#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>

#include "ccompose.h"

static bool saw_error = false;

static void err_handler(CC_ErrorData err) {
  saw_error = true;
  fprintf(stderr, "clay error: %.*s\n", (int)err.errorText.length,
          err.errorText.chars);
}

static bool close_to(float a, float b) { return fabsf(a - b) < 0.5f; }

static float width_of(const char *id) {
  CC_ElementData d = CC_ElementDataOf(id);
  assert(d.found && "element id not found");
  return d.boundingBox.width;
}

static void layout(void) {
  CC_Begin();
  Column("Root", .layout = {.sizing = {Grow(), Grow()}}) {
    Row("Wide", .layout = {.sizing = {Fixed(400), Fixed(20)}}) {
      Row("Capped", .layout = {.sizing = {GrowMinMax(0, 120), Fixed(20)}}) {}
    }
    Row("Narrow", .layout = {.sizing = {Fixed(40), Fixed(20)}}) {
      Row("Floored", .layout = {.sizing = {GrowMinMax(90, 0), Fixed(20)}}) {}
    }
    Row("Pill", .layout = {.sizing = {FitMinMax(30, 0), Fixed(30)}}) {
      Row("Dot", .layout = {.sizing = {Fixed(8), Fixed(8)}}) {}
    }
  }
  CC_End();
}

int main(void) {
  CC_SetViewport(800.0f, 600.0f);
  CC_SetErrorHandler(err_handler);
  CC_Init();

  layout();

  CC_ElementData wide = CC_ElementDataOf("Wide");
  assert(wide.found);
  assert(close_to(wide.boundingBox.width, 400.0f));
  assert(close_to(wide.boundingBox.height, 20.0f));

  assert(!CC_ElementDataOf("NeverDeclared").found);

  assert(close_to(width_of("Capped"), 120.0f));
  assert(close_to(width_of("Floored"), 90.0f));
  assert(close_to(width_of("Pill"), 30.0f));

  assert(CC_POINTER_CAPTURE_MODE_PASSTHROUGH ==
         CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH);
  assert(CC_POINTER_CAPTURE_MODE_CAPTURE == CLAY_POINTER_CAPTURE_MODE_CAPTURE);

  assert(!saw_error);
  CC_Shutdown();
  printf("wrappers_test: ok\n");
  return 0;
}
