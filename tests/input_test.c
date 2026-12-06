/* Headless test - keyboard and mouse queries have no input source.
 *
 * Invariants:
 *   1. Every key and mouse query reports false or {0, 0}.
 *   2. CC_ModsDown is 0 and no shortcut fires.
 *   3. CC_KEY_* and CC_MOUSE_* keep raylib's numeric values.
 *   4. The CC_MOD_* flags are distinct single bits.
 * */

#include <assert.h>

#include "ccompose.h"

int main(void) {
  CC_SetViewport(800, 600);
  CC_Init();
  CC_Begin();

  assert(!CC_KeyDown(CC_KEY_A));
  assert(!CC_KeyPressed(CC_KEY_ESCAPE));
  assert(CC_ModsDown() == 0);
  assert(!CC_ShortcutPressed(CC_MOD_CTRL, CC_KEY_EQUAL));
  assert(!CC_ShortcutPressed(0, CC_KEY_EQUAL));
  assert(!CC_MouseDown(CC_MOUSE_LEFT));
  assert(!CC_MousePressed(CC_MOUSE_RIGHT));
  assert(CC_MouseDelta().x == 0 && CC_MouseDelta().y == 0);
  assert(CC_WheelDelta().x == 0 && CC_WheelDelta().y == 0);
  assert(!CC_MouseActive());

  assert(CC_KEY_A == 65);
  assert(CC_KEY_EQUAL == 61);
  assert(CC_KEY_ESCAPE == 256);
  assert(CC_KEY_KP_ENTER == 335);
  assert(CC_MOUSE_MIDDLE == 2);
  assert((CC_MOD_SHIFT | CC_MOD_CTRL | CC_MOD_ALT | CC_MOD_SUPER) == 15);

  CC_End();
  CC_Shutdown();
  return 0;
}
