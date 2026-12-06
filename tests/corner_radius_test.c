/* Headless test - cc__clamp_corners.
 *
 * Invariants:
 *   1. A radius over half the shorter side comes back as half of it.
 *   2. A radius already within the limit comes back unchanged.
 *   3. A negative radius becomes 0.
 *   4. A zero or negative size clamps every corner to 0.
 * */

#include <assert.h>

#include "../src/internal.h"

int main(void) {
  Clay_CornerRadius big = {999, 999, 999, 999};
  Clay_CornerRadius r = cc__clamp_corners(big, 100, 30);
  assert(r.topLeft == 15 && r.topRight == 15 && r.bottomLeft == 15 &&
         r.bottomRight == 15);
  r = cc__clamp_corners(big, 30, 100);
  assert(r.topLeft == 15 && r.bottomRight == 15);

  Clay_CornerRadius mixed = {4, 999, -3, 15};
  r = cc__clamp_corners(mixed, 100, 30);
  assert(r.topLeft == 4);
  assert(r.topRight == 15);
  assert(r.bottomLeft == 0);
  assert(r.bottomRight == 15);

  r = cc__clamp_corners(big, 0, 30);
  assert(r.topLeft == 0 && r.topRight == 0 && r.bottomLeft == 0 &&
         r.bottomRight == 0);
  r = cc__clamp_corners(big, -5, 30);
  assert(r.topLeft == 0 && r.bottomRight == 0);
  return 0;
}
