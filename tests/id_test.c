/* Headless test - CC_IdF and CC_IdI.
 *
 * Invariants:
 *   1. CC_IdF formats like printf and interns: equal results share a
 *      pointer.
 *   2. CC_IdI(label, i) is "label[i]", and ("row1", 1) differs from
 *      ("row", 11).
 *   3. A long formatted id is interned whole.
 *   4. The ids work in Button, CC_Hovered and CC_ElementDataOf.
 * */

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "ccompose.h"

static bool saw_error = false;

static void err_handler(CC_ErrorData err) {
  saw_error = true;
  fprintf(stderr, "clay error: %.*s\n", (int)err.errorText.length,
          err.errorText.chars);
}

/* Three 100x40 buttons side by side: btn[0] at x 0..100, btn[1] at
 * 100..200, btn[2] at 200..300. */
static void frame(void) {
  CC_Begin();
  Row("Root", .layout = {.sizing = {Grow(), Grow()}}) {
    for (int i = 0; i < 3; ++i) {
      Button(CC_IdI("btn", i), .layout = {.sizing = {Fixed(100), Fixed(40)}},
             .backgroundColor = Color(40, 100, 200, 255)) {}
    }
  }
  CC_End();
}

int main(void) {
  CC_SetViewport(400.0f, 300.0f);
  CC_SetErrorHandler(err_handler);
  CC_Init();

  const char *a = CC_IdF("week.day%d", 3);
  assert(strcmp(a, "week.day3") == 0 && "CC_IdF format wrong");
  assert(CC_IdF("week.day%d", 3) == a && "CC_IdF not interned");
  assert(CC_IdF("week.%s%d", "day", 3) == a && "equal ids differ");

  assert(strcmp(CC_IdI("row", 2), "row[2]") == 0 && "CC_IdI format wrong");
  assert(strcmp(CC_IdI("row1", 1), CC_IdI("row", 11)) != 0 &&
         "CC_IdI collision");

  char long_part[601];
  memset(long_part, 'x', 600);
  long_part[600] = '\0';
  assert(strlen(CC_IdF("%s", long_part)) == 600 && "long id truncated");

  frame();
  Clay_SetPointerState((CC_Vector2){150, 20}, false);
  frame();
  assert(CC_Hovered(CC_IdI("btn", 1)) && "indexed button not hovered");
  assert(!CC_Hovered(CC_IdI("btn", 0)) && "wrong button hovered");
  assert(CC_ElementDataOf(CC_IdF("btn[%d]", 2)).found &&
         "formatted id did not find indexed button");

  assert(!saw_error && "Clay error leaked");

  CC_Shutdown();
  printf("id ok\n");
  return 0;
}
