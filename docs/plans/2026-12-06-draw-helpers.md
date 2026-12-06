---
spec: docs/specs/2026-12-06-draw-helpers-design.md
date: 2026-12-06
---

# draw-helpers: Plan

## Global constraints

- No new dependency. Only `CC_ToRaylibColor`, `CC_FillRect`, `CC_FillRoundedRect`, `CC_FillArc` and `CC_StrokeLine` are added to the public API.
- Do not edit `external/clay/`.
- C11. 2-space indentation, `.clang-format` at the repo root.
- Commits carry no Co-Authored-By trailer and no Generated-with line.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

### Task 1: draw helpers with a headless test and the demo using them → verify: `cmake -S . -B build-headless -DCCOMPOSE_BACKEND_RAYLIB=OFF && cmake --build build-headless && ctest --test-dir build-headless --output-on-failure` exits 0 and lists `ccompose_draw_helpers_test` as passed, `cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure` exits 0, and `clang-format --dry-run --Werror src/draw.c src/clay_impl.c src/internal.h include/ccompose/draw.h include/ccompose.h tests/draw_helpers_test.c examples/demo.c` exits 0

**Blocked by:** none

**Files:**
- Modify: `include/ccompose/draw.h` (after `CC_AcquireDrawSlot`, before the `Draw` macros)
- Modify: `src/draw.c`
- Modify: `src/internal.h` (clay_impl.c section, after `cc__rounded_rect_fan`)
- Modify: `src/clay_impl.c` (backend section, after the `#include "clay_renderer_raylib.c"` line)
- Modify: `include/ccompose.h` ("What's in this header" comment, a `Draw helpers` entry after `Input`)
- Modify: `examples/demo.c` (`paint_canvas`)
- Create: `tests/draw_helpers_test.c`
- Modify: `CMakeLists.txt` (`ccompose_add_test(ccompose_draw_helpers_test tests/draw_helpers_test.c)` at the end of the test list)

- [ ] Step 1: In `include/ccompose/draw.h`, add a comment block saying these are for `Draw` callbacks so simple custom drawing needs no raylib calls, and that headless builds make them no-ops. Declare `void CC_FillRect(CC_BoundingBox bb, CC_Color color);`, `void CC_FillRoundedRect(CC_BoundingBox bb, CC_CornerRadius radius, CC_Color color);` (each corner clamped to half the shorter side), `void CC_FillArc(CC_Vector2 center, float inner_radius, float outer_radius, float start_deg, float end_deg, CC_Color color);` (degrees, 0 points right, positive is clockwise on screen, inner 0 gives a pie slice) and `void CC_StrokeLine(CC_Vector2 from, CC_Vector2 to, float thickness, CC_Color color);`. Under `#ifndef CCOMPOSE_NO_BACKEND`, define `static inline Color CC_ToRaylibColor(CC_Color c)` that rounds each channel (`+ 0.5f`) after clamping it to 0..255, returning `(Color){r, g, b, a}`.
- [ ] Step 2: In `src/internal.h` declare `void cc__fill_box(Clay_BoundingBox bb, Clay_CornerRadius r, Clay_Color c);` inside the existing `#ifndef CCOMPOSE_NO_BACKEND` block, with a one-line comment. In `src/clay_impl.c`, after `#include "clay_renderer_raylib.c"`, define it as `cc__fill_rect(bb, r, CC_ToRaylibColor(c));`.
- [ ] Step 3: In `src/draw.c`, raylib block: `CC_FillRect` calls `CC_FillRoundedRect(bb, (CC_CornerRadius){0}, color)`, `CC_FillRoundedRect` calls `cc__fill_box`, `CC_FillArc` calls `DrawRing((Vector2){center.x, center.y}, inner_radius, outer_radius, start_deg, end_deg, 0, CC_ToRaylibColor(color))` (segments 0 lets raylib pick), `CC_StrokeLine` calls `DrawLineEx`. Headless block: the same four as no-ops with `(void)` casts.
- [ ] Step 4: Create `tests/draw_helpers_test.c` with an invariants header comment like `tests/input_test.c`: `CC_SetViewport(800, 600); CC_Init(); CC_Begin();`, call each of the four helpers once with plausible arguments, `CC_End(); CC_Shutdown(); return 0;`. Register it in `CMakeLists.txt`.
- [ ] Step 5: In `examples/demo.c` `paint_canvas`, replace one hand-built `(Color){...}` with `CC_ToRaylibColor(...)` and add at least one call each to `CC_FillRoundedRect` (different corner radii), `CC_FillArc` and `CC_StrokeLine` so the raylib build compiles every helper. Keep the canvas look close to what it was.
- [ ] Step 6: Add `Draw helpers  CC_FillRect, CC_FillRoundedRect, CC_FillArc, CC_StrokeLine, CC_ToRaylibColor` to the "What's in this header" list in `include/ccompose.h`.
- [ ] Step 7: Run the verify clause, then commit with subject `Add drawing helpers so Draw callbacks need not convert colours or call raylib (#34)` and body `Closes #34.`, no trailers naming an AI.
