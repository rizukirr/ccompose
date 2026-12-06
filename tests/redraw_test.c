/* Headless test - CC_RequestFrames and the idle redraw decision.
 *
 * Invariants, read through the internal flag cc__redraw_wanted that
 * CC_End sets:
 *   1. The first frame after CC_Init wants a redraw, and an empty frame
 *      0.15 s later does not.
 *   2. CC_RequestFrames(0) wants the next frame only.
 *   3. A shorter request never cuts a longer one short.
 *   4. A focused text field, an indeterminate progress and an unfinished
 *      CC_Spawn task each keep it set, and stop once gone.
 * */

#include <assert.h>
#include <stdatomic.h>
#include <stdbool.h>

#include "ccompose.h"

extern bool cc__redraw_wanted;

static void wait_at_least(double seconds) {
  double start = CC_Time();
  while (CC_Time() - start < seconds) {
  }
}

static atomic_bool release;
static atomic_bool done_ran;

static void spin_work(CC_Task t, void *arg) {
  (void)t;
  (void)arg;
  while (!atomic_load(&release)) {
  }
}

static void mark_done(CC_Task t, void *arg) {
  (void)t;
  (void)arg;
  atomic_store(&done_ran, true);
}

static void empty_frame(void) {
  CC_Begin();
  CC_End();
}

int main(void) {
  CC_SetViewport(800, 600);
  CC_Init();

  empty_frame();
  assert(cc__redraw_wanted);

  wait_at_least(0.15);
  empty_frame();
  assert(!cc__redraw_wanted);

  CC_Begin();
  CC_RequestFrames(0);
  CC_End();
  assert(cc__redraw_wanted);
  empty_frame();
  assert(!cc__redraw_wanted);

  CC_Begin();
  CC_RequestFrames(0.2);
  CC_RequestFrames(0.01);
  CC_End();
  wait_at_least(0.05);
  empty_frame();
  assert(cc__redraw_wanted);
  wait_at_least(0.25);
  empty_frame();
  assert(!cc__redraw_wanted);

  CC_TextEdit edit = {0};
  CC_TextInputFocus("field");
  CC_Begin();
  TextInput("field", &edit);
  CC_End();
  assert(cc__redraw_wanted);
  CC_TextInputBlur();
  empty_frame();
  assert(!cc__redraw_wanted);

  CC_Begin();
  LinearProgress(-1.0f);
  CC_End();
  assert(cc__redraw_wanted);
  empty_frame();
  assert(!cc__redraw_wanted);

  atomic_store(&release, false);
  atomic_store(&done_ran, false);
  CC_Task task = CC_Spawn(spin_work, mark_done, NULL);
  assert(task.id != 0);
  empty_frame();
  assert(cc__redraw_wanted);
  empty_frame();
  assert(cc__redraw_wanted);
  atomic_store(&release, true);
  for (int i = 0; i < 5000 && !atomic_load(&done_ran); i++) {
    empty_frame();
    wait_at_least(0.001);
  }
  assert(atomic_load(&done_ran));
  /* The frame whose CC_Begin ran the callback still wants a redraw. */
  assert(cc__redraw_wanted);
  empty_frame();
  assert(!cc__redraw_wanted);

  CC_Shutdown();
  return 0;
}
