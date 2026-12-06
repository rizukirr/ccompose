---
status: approved
topic: toast
---

# Toast widget design

Issue #31 asks for a toast: a short message that floats above the layout and goes away by itself after a set time. Every app currently keeps its own message buffer, deadline and floating Row, and has to remember to keep drawing frames until the deadline so the toast disappears under idle redraw.

## Goals

1. `CC_ShowToast(message, seconds)` copies the message and shows it for `seconds` (3 when 0 or less). A second call replaces the first. A NULL message hides the toast. Criterion: headless test, the toast's text appears in the render commands right after the call and is gone once `seconds` have passed.
2. `Toast(...)` called once per frame inside the layout draws the current toast, floating on the root at the bottom centre, and returns true while one is showing. Criterion: headless test checks the return value and that the text render command is present only while showing.
3. The toast keeps frames coming until it expires, so it disappears under idle redraw. Criterion: headless test checks that a frame with a showing toast sets the internal `cc__redraw_wanted` flag after `CC_End`, read the way `tests/redraw_test.c` reads it, and an empty frame after expiry and 0.15 s more does not.
4. Unstyled and configured through options, the way `LinearProgress` takes `CC_LinearProgressOpts`: background, text colour, font id, font size, padding, corner radius, distance from the bottom edge and z index, each with a default when left zero.
5. `CC_Shutdown` hides any toast, so a toast shown before shutdown does not reappear after the next `CC_Init`.

## Non-goals

- A queue or stack of toasts. One at a time, a new one replaces the old.
- Enter and exit animation.
- Action buttons inside the toast. An app that needs one builds its own floating Row.
- The wiki page: pushing the wiki repository is outside the yolo go.

## Constraints

- No new dependency. Time comes from `CC_Time`, frames from `CC_RequestFrames`.
- New module `include/ccompose/toast.h` and `src/toast.c`, included from `ccompose.h` and listed in `CMakeLists.txt`, per AGENTS.md.
- 2 space indent, clang-format clean.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

## Approach

A static 256 byte buffer and a `double` deadline in `src/toast.c`. `CC_ShowToast` copies with `snprintf` and sets the deadline from `CC_Time()`. `CC_Toast(opts)` returns false when `CC_Time()` is at or past the deadline, otherwise calls `CC_RequestFrames(deadline - now)`, opens a floating element attached to the root with `CC_ATTACH_POINT_CENTER_BOTTOM` on both sides, puts one `Text` in it from the static buffer, and returns true. The buffer outlives `CC_End`, which satisfies Clay's rule that text must stay valid until the layout ends.

Alternatives considered: a toast passed its message every frame by the app (as Muslimtify's `ui_toast` does) keeps the deadline in the app, which is the state the issue wants gone. A queue costs a ring buffer and a timing policy nobody asked for.
