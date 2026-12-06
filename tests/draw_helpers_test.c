/* Headless test - the draw helpers exist and do nothing without a backend.
 *
 * Invariants:
 *   1. CC_FillRect, CC_FillRoundedRect, CC_FillArc and CC_StrokeLine link
 *      in a headless build.
 *   2. Calling each one inside a frame is a no-op and does not crash.
 * */

#include "ccompose.h"

int main(void) {
  CC_SetViewport(800, 600);
  CC_Init();
  CC_Begin();

  CC_BoundingBox bb = {10, 20, 200, 100};
  CC_Color c = {200, 100, 50, 255};

  CC_FillRect(bb, c);
  CC_FillRoundedRect(bb, (CC_CornerRadius){4, 8, 12, 16}, c);
  CC_FillArc((CC_Vector2){100, 100}, 20, 40, 0, 270, c);
  CC_StrokeLine((CC_Vector2){0, 0}, (CC_Vector2){50, 50}, 2, c);

  CC_End();
  CC_Shutdown();
  return 0;
}
