/* Headless test - cc__rounded_rect_fan.
 *
 * Invariants:
 *   1. The point count is centre + arcs + square corners + closing point.
 *   2. The first point is the centre, the second the top of the top-left arc.
 *   3. A zero-radius corner is the exact box corner.
 *   4. Every perimeter point lies inside the box.
 *   5. The last point closes the fan on the first perimeter point.
 * */

#include <assert.h>
#include <math.h>

#include "../src/internal.h"

static int near(float a, float b) { return fabsf(a - b) < 1e-3f; }

int main(void) {
  float xy[2 * (2 + 4 * 5)];
  /* topLeft, topRight, bottomLeft, bottomRight */
  Clay_CornerRadius r = {8, 8, 0, 0};
  int n = cc__rounded_rect_fan(10, 20, 100, 40, r, 4, xy);
  assert(n == 14);
  assert(near(xy[0], 60) && near(xy[1], 40));
  assert(near(xy[2], 18) && near(xy[3], 20));
  int found_bl = 0, found_br = 0;
  for (int i = 1; i < n; i++) {
    float px = xy[2 * i], py = xy[2 * i + 1];
    assert(px >= 10 - 1e-3f && px <= 110 + 1e-3f);
    assert(py >= 20 - 1e-3f && py <= 60 + 1e-3f);
    if (px == 10 && py == 60)
      found_bl = 1;
    if (px == 110 && py == 60)
      found_br = 1;
  }
  assert(found_bl && found_br);
  assert(xy[2 * (n - 1)] == xy[2] && xy[2 * (n - 1) + 1] == xy[3]);
  return 0;
}
