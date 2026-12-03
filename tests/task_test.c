/* Headless test - CC_Spawn and friends.
 *
 * Invariants:
 *   1. work runs off the frame, and done runs only inside CC_Begin, once.
 *   2. Progress set by work is readable from the frame, clamped to 0..1.
 *   3. CC_TaskRunning is true until done has run, false after.
 *   4. A cancelled task never gets done, and stops being running.
 *   5. The zero handle and NULL work are safe, and spawning past
 *      CC_TASK_MAX live tasks returns the zero handle.
 *   6. CC_Shutdown stops running work that checks CC_TaskCancelled,
 *      without calling its done.
 * */

#include <assert.h>
#include <stdio.h>
#include <time.h>

#include "ccompose.h"

static int done_count = 0;
static int done_arg_ok = 0;

static void quick_work(CC_Task t, void *arg) {
  (void)arg;
  CC_TaskSetProgress(t, 2.0f); /* clamps to 1 */
}

static void count_done(CC_Task t, void *arg) {
  (void)t;
  done_count++;
  if (arg == &done_count)
    done_arg_ok = 1;
}

/* Runs until cancelled. */
static void wait_cancel(CC_Task t, void *arg) {
  (void)arg;
  CC_TaskSetProgress(t, 0.5f);
  while (!CC_TaskCancelled(t)) {
  }
}

static void frame(void) {
  CC_Begin();
  CC_End();
}

/* Run frames until cond(t) holds, for up to 5 seconds. */
static int run_until(int (*cond)(CC_Task), CC_Task t) {
  time_t start = time(NULL);
  while (!cond(t)) {
    if (time(NULL) - start > 5)
      return 0;
    frame();
  }
  return 1;
}

static int stopped(CC_Task t) { return !CC_TaskRunning(t); }
static int progressed(CC_Task t) { return CC_TaskProgress(t) > 0.0f; }

int main(void) {
  int ok;
  CC_SetViewport(400.0f, 400.0f);
  CC_Init();

  /* 5: zero handle and NULL work */
  CC_Task zero = {0};
  assert(!CC_TaskRunning(zero));
  assert(CC_TaskProgress(zero) == 0.0f);
  assert(CC_TaskCancelled(zero));
  CC_TaskCancel(zero);
  CC_TaskSetProgress(zero, 1.0f);
  assert(CC_Spawn(NULL, count_done, NULL).id == 0);

  /* 1, 2, 3: a task that finishes */
  CC_Task t = CC_Spawn(quick_work, count_done, &done_count);
  assert(t.id != 0);
  assert(CC_TaskRunning(t));
  time_t start = time(NULL);
  int in_time = 1;
  while (in_time && CC_TaskProgress(t) < 1.0f)
    in_time = time(NULL) - start <= 5;
  assert(in_time);
  assert(CC_TaskProgress(t) == 1.0f);
  assert(done_count == 0); /* work done, but no CC_Begin yet */
  ok = run_until(stopped, t);
  assert(ok);
  assert(done_count == 1);
  assert(done_arg_ok);
  frame();
  frame();
  assert(done_count == 1);            /* exactly once */
  assert(CC_TaskProgress(t) == 0.0f); /* stale handle */

  /* 4: cancel a running task */
  CC_Task c = CC_Spawn(wait_cancel, count_done, NULL);
  ok = run_until(progressed, c);
  assert(ok);
  assert(CC_TaskProgress(c) == 0.5f);
  assert(!CC_TaskCancelled(c));
  CC_TaskCancel(c);
  ok = run_until(stopped, c);
  assert(ok);
  assert(done_count == 1);

  /* 5: the pool holds CC_TASK_MAX live tasks */
  CC_Task live[CC_TASK_MAX];
  for (int i = 0; i < CC_TASK_MAX; i++) {
    live[i] = CC_Spawn(wait_cancel, count_done, NULL);
    assert(live[i].id != 0);
  }
  assert(CC_Spawn(quick_work, NULL, NULL).id == 0);
  for (int i = 0; i < CC_TASK_MAX; i++)
    CC_TaskCancel(live[i]);
  for (int i = 0; i < CC_TASK_MAX; i++)
    ok = run_until(stopped, live[i]);
  assert(ok);
  assert(done_count == 1);

  /* 6: shutdown stops running work without calling done */
  CC_Task s = CC_Spawn(wait_cancel, count_done, NULL);
  ok = run_until(progressed, s);
  assert(ok);
  CC_Shutdown();
  assert(!CC_TaskRunning(s));
  assert(done_count == 1);

  printf("task_test: ok\n");
  return 0;
}
