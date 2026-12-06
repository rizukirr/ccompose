/* Headless test - CC_Time and CC_FrameTime.
 *
 * Invariants:
 *   1. Both return 0 before CC_Init and after CC_Shutdown.
 *   2. CC_Time never decreases between calls.
 *   3. CC_FrameTime is 0 before the second frame, then measures the
 *      time between the last two CC_Begin calls.
 * */

#include <assert.h>

#include "ccompose.h"

static void wait_at_least(double seconds) {
  double start = CC_Time();
  while (CC_Time() - start < seconds) {
  }
}

int main(void) {
  assert(CC_Time() == 0.0);
  assert(CC_FrameTime() == 0.0f);

  CC_SetViewport(800, 600);
  CC_Init();
  double a = CC_Time();
  double b = CC_Time();
  assert(a >= 0.0);
  assert(b >= a);

  CC_Begin();
  CC_End();
  assert(CC_FrameTime() == 0.0f);

  wait_at_least(0.02);
  CC_Begin();
  CC_End();
  float dt = CC_FrameTime();
  assert(dt >= 0.015f);
  assert(dt < 5.0f);
  assert(CC_Time() >= 0.02);

  CC_Shutdown();
  assert(CC_Time() == 0.0);
  assert(CC_FrameTime() == 0.0f);
  return 0;
}
