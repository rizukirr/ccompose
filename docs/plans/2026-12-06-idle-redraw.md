# idle-redraw: Implementation Plan

**Spec:** docs/specs/2026-12-06-idle-redraw-design.md
**Goal:** Redraw only when needed, idle by default, with `CC_RequestFrames` for animations, closing issue #27.
**Architecture:** `src/core.c` owns the request state and the per-frame decision, `src/clay_impl.c` reads Clay's context for transitions and momentum and toggles raylib event waiting, and the animating widgets call `CC_RequestFrames(0)`.

## Global constraints
- No new dependency. Only `CC_RequestFrames` is added to the public API.
- Do not edit `external/clay/` or `include/clay.h`.
- C11, 2-space indentation, clang-format clean.
- Commits carry no Co-Authored-By trailer and no Generated-with line.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

### Task 1: CC_RequestFrames, idle waiting and self-requesting widgets → verify: `cmake -S . -B build-headless -DCCOMPOSE_BACKEND_RAYLIB=OFF && cmake --build build-headless && ctest --test-dir build-headless --output-on-failure` exits 0 and lists `ccompose_redraw_test` as passed, `cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure` exits 0, and `clang-format --dry-run --Werror` on every edited `.c` and `.h` file exits 0

**Blocked by:** none

**Files:**
- Modify: `include/ccompose/core.h` (declare `CC_RequestFrames` after `CC_FrameTime`, and a short note in the Lifecycle comment that ccompose idles until input or a request)
- Modify: `src/internal.h` (declare `extern bool cc__redraw_wanted;`, `bool cc__clay_animating(void);`, change `void cc__task_poll(void)` to `bool cc__task_poll(void)`, change `cc__backend_end_frame` to take `bool redraw`)
- Modify: `src/core.c`
- Modify: `src/clay_impl.c`
- Modify: `src/task.c` (`cc__task_poll` returns true when any slot is not free after it ran the done callbacks, checked under the lock)
- Modify: `src/text_input.c` (call `CC_RequestFrames(0)` when the field is focused, next to the caret `lit` computation)
- Modify: `src/progress.c` (call `CC_RequestFrames(0)` in `CC_LinearProgress` and `CC_CircularProgress` when value is below 0, in both backend and headless paths)
- Create: `tests/redraw_test.c`
- Modify: `CMakeLists.txt` (add `ccompose_add_test(ccompose_redraw_test tests/redraw_test.c)` after `ccompose_input_test`)

- [ ] Step 1: In `src/core.c` add file statics `static double cc__frames_until = 0.0;` and `static bool cc__frame_requested = false;` and the global `bool cc__redraw_wanted = false;`. Add

```c
void CC_RequestFrames(double seconds) {
  cc__frame_requested = true;
  if (seconds > 0.0) {
    double until = CC_Time() + seconds;
    if (until > cc__frames_until)
      cc__frames_until = until;
  }
}
```

  At the end of `CC_Init`, after `cc__initialized = true;`, call `CC_RequestFrames(0.1);`. In `CC_Shutdown` reset `cc__frames_until = 0.0; cc__frame_requested = false; cc__redraw_wanted = false;`. In `CC_Begin` replace `cc__task_poll();` with `if (cc__task_poll()) CC_RequestFrames(0);`. In `CC_End`, after `Clay_EndLayout`, compute `cc__redraw_wanted = cc__frame_requested || CC_Time() < cc__frames_until || cc__clay_animating(); cc__frame_requested = false;` in both builds, then pass it to `cc__backend_end_frame(commands, cc__redraw_wanted)` in the backend build.

- [ ] Step 2: In `src/clay_impl.c`, outside the backend `#ifdef` so headless has it, add `bool cc__clay_animating(void)` that returns false when `Clay_GetCurrentContext()` is NULL, true when any entry of `context->transitionDatas` has `state != CLAY_TRANSITION_STATE_IDLE`, true when any entry of `context->scrollContainerDatas` has nonzero `scrollMomentum.x` or `.y` or `pointerScrollActive`, else false. Use the `Clay__TransitionDataInternalArray_Get` and `Clay__ScrollContainerDataInternalArray_Get` accessors. In `cc__backend_end_frame(Clay_RenderCommandArray commands, bool redraw)`, before `EndDrawing()` call `DisableEventWaiting()` when `redraw` else `EnableEventWaiting()`, and after `EndDrawing()` call `CC_RequestFrames(0.1)` when `!redraw` (the wait returned on input).

- [ ] Step 3: Edit `src/task.c`, `src/text_input.c` and `src/progress.c` as listed in Files.

- [ ] Step 4: In `include/ccompose/core.h` after `CC_FrameTime`, add:

```c
/* Keep drawing frames for at least `seconds` from now, for animations.
 * ccompose is idle by default: after a frame it waits for input before
 * drawing the next one. 0 or less asks for the next frame only, so an
 * animation calls CC_RequestFrames(0) every frame it runs. A shorter
 * request never cuts a longer one short. ccompose's own animating parts,
 * such as a focused text field, an indeterminate progress, a transition,
 * scroll momentum and a running CC_Spawn task, request frames
 * themselves. */
void CC_RequestFrames(double seconds);
```

- [ ] Step 5: Create `tests/redraw_test.c`, headless, declaring `extern bool cc__redraw_wanted;` itself, with a frame helper that runs `CC_Begin(); <body>; CC_End();` and a busy wait on `CC_Time()` like `tests/time_test.c`. Assert in order: the first frame after `CC_Init` sets it; after waiting 0.15 s an empty frame clears it; `CC_RequestFrames(0)` inside a frame sets it and the next empty frame clears it; `CC_RequestFrames(0.2)` then `CC_RequestFrames(0.01)` keeps it set on a frame 0.05 s later and clears it after 0.25 s; a frame with `CC_TextInputFocus("field")` and `TextInput("field", &edit)` sets it, and after `CC_TextInputBlur()` an empty frame clears it; a frame with `LinearProgress(-1.0f)` sets it, the next empty frame clears it; a `CC_Spawn` task whose work spins until an `atomic_bool` (or `volatile int` under the lock-free C11 `stdatomic.h`) release flag sets it on frames while unfinished, and after release and the frame that runs its done callback, the following empty frame clears it. Register it in `CMakeLists.txt`.

- [ ] Step 6: Run the verify clause.

- [ ] Step 7: Commit: `Idle between frames so desktop apps stop redrawing while nothing changes (#27)` with a Lore body and `Tested:` trailer.

### Task 2: Keep the examples animating → verify: `cmake --build build` exits 0 and `grep -c "CC_RequestFrames(0)" examples/demo.c examples/landing.c` reports 1 for each file

**Blocked by:** Task 1

**Files:**
- Modify: `examples/demo.c` (in `frame`, next to `canvas_state.t = (float)GetTime();`)
- Modify: `examples/landing.c` (in `frame`, next to `g_field.t = (float)GetTime();`)

- [ ] Step 1: Add `CC_RequestFrames(0); /* the canvas animates every frame */` (landing: `/* the starfield twinkles every frame */`) on the line after each time read.
- [ ] Step 2: Run the verify clause.
- [ ] Step 3: Commit: `Request frames in the examples so their animations run while ccompose idles`.

### Task 3: Draw a frame after done callbacks run → verify: `cmake --build build-headless && ctest --test-dir build-headless --output-on-failure` exits 0 and lists `ccompose_redraw_test` as passed, and `clang-format --dry-run --Werror src/task.c tests/redraw_test.c` exits 0

**Blocked by:** Task 1

**Files:**
- Modify: `src/task.c` (`cc__task_poll` returns `busy || n > 0`, so the frame after a done callback draws its result and polls any task the callback spawned)
- Modify: `tests/redraw_test.c` (the task case also asserts that the frame whose `CC_Begin` runs the done callback sets `cc__redraw_wanted`)

- [ ] Step 1: Make the edit in `src/task.c` and update its doc comment in `src/internal.h` to say it returns true while any slot is in use or a done callback ran.
- [ ] Step 2: Extend the test as listed.
- [ ] Step 3: Run the verify clause.
- [ ] Step 4: Commit: `Draw the frame after a task's done callback so its result shows while idle`.

### Task 4: Drop stdatomic from the redraw test so it builds on MSVC → verify: `grep -c stdatomic tests/redraw_test.c` prints 0, `cmake --build build-headless && ctest --test-dir build-headless --output-on-failure` exits 0 and lists `ccompose_redraw_test` as passed, and `clang-format --dry-run --Werror tests/redraw_test.c` exits 0

**Blocked by:** Task 3

**Files:**
- Modify: `tests/redraw_test.c`

- [ ] Step 1: Remove `#include <stdatomic.h>` and both `atomic_bool` statics. The work function spins on the wall clock instead of a release flag: read `timespec_get(&ts, TIME_UTC)` (include `<time.h>`) at its start and loop until 0.3 s have passed. `done_ran` becomes a plain `static bool`, safe because done callbacks run on the main thread inside `CC_Begin`. Assert the two frames right after `CC_Spawn` want a redraw, then run frames (as today, up to 5000 with a 1 ms wait) until `done_ran`, keep the assert that the frame which ran the callback wants a redraw and the next empty frame does not. Update the header comment if it mentions the release flag.
- [ ] Step 2: Run the verify clause.
- [ ] Step 3: Commit: `Time the redraw test's task on the wall clock so the test builds with MSVC`.
