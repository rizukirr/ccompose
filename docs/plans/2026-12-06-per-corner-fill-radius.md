# per-corner-fill-radius: Implementation Plan

**Spec:** docs/specs/2026-12-06-per-corner-fill-radius-design.md
**Goal:** Filled rectangles draw each corner with its own radius.
**Architecture:** A pure internal helper, `cc__rounded_rect_fan`, lives in `src/clay_impl.c` next to `cc__clamp_corners`, outside the backend guard, and is declared in `src/internal.h`. The renderer, which `src/clay_impl.c` includes after `internal.h`, gains a static `cc__fill_rect` that the RECTANGLE case and the Draw slot background call.

## Global constraints
- No new dependency. No public API change: the helper is `cc__` internal, declared in `src/internal.h`.
- Do not edit `external/clay/`.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.
- Indentation follows the edited file: `src/clay_impl.c`, `src/internal.h` and the renderer use 2 spaces.

### Task 1: fan outline helper with a headless test → verify: `cmake -S . -B build-headless -DCCOMPOSE_BACKEND_RAYLIB=OFF && cmake --build build-headless && ctest --test-dir build-headless --output-on-failure` exits 0 and its output lists `ccompose_rounded_fan_test` as passed

**Blocked by:** none

**Files:**
- Modify: `src/clay_impl.c` (after `cc__clamp_corners`, before `#ifndef CCOMPOSE_NO_BACKEND`, and add `#include <math.h>` after `#include "internal.h"`)
- Modify: `src/internal.h` (after the `cc__clamp_corners` declaration)
- Create: `tests/rounded_fan_test.c`
- Modify: `CMakeLists.txt` (the `ccompose_add_test` list)

- [ ] Step 1: In `src/clay_impl.c`, after `cc__clamp_corners`, add:

```c
int cc__rounded_rect_fan(float x, float y, float w, float h,
                         Clay_CornerRadius r, int segments, float *xy) {
  float rad[4] = {r.topLeft, r.bottomLeft, r.bottomRight, r.topRight};
  float cx[4] = {x + rad[0], x + rad[1], x + w - rad[2], x + w - rad[3]};
  float cy[4] = {y + rad[0], y + h - rad[1], y + h - rad[2], y + rad[3]};
  int n = 0;
  xy[n++] = x + w * 0.5f;
  xy[n++] = y + h * 0.5f;
  for (int k = 0; k < 4; k++) {
    if (!(rad[k] > 0)) {
      xy[n++] = cx[k];
      xy[n++] = cy[k];
      continue;
    }
    float start = (270.0f - 90.0f * k) * 3.14159265f / 180.0f;
    for (int s = 0; s <= segments; s++) {
      float a = start - 1.57079633f * s / segments;
      xy[n++] = cx[k] + rad[k] * cosf(a);
      xy[n++] = cy[k] + rad[k] * sinf(a);
    }
  }
  xy[n] = xy[2];
  xy[n + 1] = xy[3];
  n += 2;
  return n / 2;
}
```

- [ ] Step 2: In `src/internal.h`, after the `cc__clamp_corners` declaration, add:

```c
/* Outline of a box with per-corner radii as a triangle fan for raylib's
 * DrawTriangleFan, written as x, y pairs into xy: the centre, then the
 * perimeter counter-clockwise on screen (y down) from the top of the
 * top-left corner, then the first perimeter point again. A rounded corner
 * adds segments + 1 points, a square one adds 1, so xy needs room for
 * 2 * (2 + 4 * (segments + 1)) floats. Radii must already be clamped.
 * Returns the number of points. */
int cc__rounded_rect_fan(float x, float y, float w, float h,
                         Clay_CornerRadius r, int segments, float *xy);
```

- [ ] Step 3: Create `tests/rounded_fan_test.c`:

```c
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
  Clay_CornerRadius r = {8, 8, 0, 0}; /* topLeft, topRight, bottomLeft, bottomRight */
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
```

- [ ] Step 4: In `CMakeLists.txt`, after the `ccompose_add_test(ccompose_corner_radius_test ...)` line, add `ccompose_add_test(ccompose_rounded_fan_test   tests/rounded_fan_test.c)` aligned with its neighbours.
- [ ] Step 5: Run `cmake -S . -B build-headless -DCCOMPOSE_BACKEND_RAYLIB=OFF && cmake --build build-headless && ctest --test-dir build-headless --output-on-failure`
- [ ] Step 6: Commit `src/clay_impl.c`, `src/internal.h`, `tests/rounded_fan_test.c` and `CMakeLists.txt`.

### Task 2: fill each corner with its own radius in the renderer → verify: `cmake -S . -B build && cmake --build build` exits 0, `ctest --test-dir build --output-on-failure` exits 0, and the render check program `/tmp/cc26/repro.c` built against this branch prints `top-left bg, bottom-left fill, bottom-right fill`

**Blocked by:** Task 1

**Files:**
- Modify: `renderer/raylib/clay_renderer_raylib.c` (add `cc__fill_rect` before `Clay_Raylib_Render`, and use it in the RECTANGLE case and the CUSTOM case's Draw slot background block)

- [ ] Step 1: Before `void Clay_Raylib_Render(`, add:

```c
// Fills a box with each corner's own radius. Equal corners keep raylib's
// rounded rectangle, different ones draw one convex triangle fan, so a
// translucent fill has no darker seams.
#define CC__FILL_SEGMENTS 8
static void cc__fill_rect(Clay_BoundingBox bb, Clay_CornerRadius r, Color c) {
  r = cc__clamp_corners(r, bb.width, bb.height);
  if (r.topLeft == r.topRight && r.topLeft == r.bottomLeft &&
      r.topLeft == r.bottomRight) {
    if (r.topLeft > 0) {
      float shorter = bb.width < bb.height ? bb.width : bb.height;
      DrawRectangleRounded((Rectangle){bb.x, bb.y, bb.width, bb.height},
                           r.topLeft * 2 / shorter, 8, c);
    } else {
      DrawRectangle(bb.x, bb.y, bb.width, bb.height, c);
    }
    return;
  }
  Vector2 pts[2 + 4 * (CC__FILL_SEGMENTS + 1)];
  int n = cc__rounded_rect_fan(bb.x, bb.y, bb.width, bb.height, r,
                               CC__FILL_SEGMENTS, &pts[0].x);
  DrawTriangleFan(pts, n, c);
}
```

- [ ] Step 2: Replace the body of the RECTANGLE case (from `Clay_RectangleRenderData rect = ...` to the closing `}` of its `else` branch) with:

```c
      Clay_RectangleRenderData *config = &renderCommand->renderData.rectangle;
      cc__fill_rect(boundingBox, config->cornerRadius,
                    CLAY_COLOR_TO_RAYLIB_COLOR(config->backgroundColor));
```

keeping its `break;`.
- [ ] Step 3: In the CUSTOM case's Draw slot background block, replace the `float bg_radius = ...` line and the `if (bg_radius > 0) { ... } else { ... }` that follows with:

```c
            cc__fill_rect(bg_bb, bg_cfg->cornerRadius,
                          CLAY_COLOR_TO_RAYLIB_COLOR(bg_cfg->backgroundColor));
```

- [ ] Step 4: Run `cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure`
- [ ] Step 5: Run the render check: `/tmp/cc26/repro.c` (written by the lead) built with `cc -I include -I renderer/raylib /tmp/cc26/repro.c build/lib/libccompose.a /usr/lib/libraylib.so.6.2.0 -lm -o /tmp/cc26/repro_head`, then `/tmp/cc26/repro_head`. At the base branch it prints `top-left bg, bottom-left bg, bottom-right bg`.
- [ ] Step 6: Commit `renderer/raylib/clay_renderer_raylib.c`.
