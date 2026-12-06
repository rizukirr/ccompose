# clamp-corner-radius: Implementation Plan

**Spec:** docs/specs/2026-12-06-clamp-corner-radius-design.md
**Goal:** Every corner radius the raylib renderer draws is clamped to half the element's shorter side.
**Architecture:** One pure internal helper, `cc__clamp_corners`, lives in `src/clay_impl.c` outside the backend guard so the headless library links it, and is declared in `src/internal.h`. The renderer, which `src/clay_impl.c` includes after `internal.h`, calls it at every site that reads a command's `cornerRadius`.

## Global constraints
- No new dependency. No public API change: the helper is `cc__` internal, declared in `src/internal.h`.
- Do not edit `external/clay/`.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.
- Indentation follows the edited file: `src/clay_impl.c`, `src/internal.h` and the renderer use 2 spaces.

### Task 1: clamp helper with a headless test → verify: `cmake -S . -B build-headless -DCCOMPOSE_BACKEND_RAYLIB=OFF && cmake --build build-headless && ctest --test-dir build-headless --output-on-failure` exits 0 and its output lists `ccompose_corner_radius_test` as passed

**Blocked by:** none

**Files:**
- Modify: `src/clay_impl.c` (insert after the `#include "internal.h"` line, before `#ifndef CCOMPOSE_NO_BACKEND`)
- Modify: `src/internal.h` (the `clay_impl.c` section)
- Create: `tests/corner_radius_test.c`
- Modify: `CMakeLists.txt` (the `ccompose_add_test` list)

- [x] Step 1: In `src/clay_impl.c`, after `#include "internal.h"`, add:

```c
Clay_CornerRadius cc__clamp_corners(Clay_CornerRadius r, float width,
                                    float height) {
  float max = (width < height ? width : height) * 0.5f;
  if (!(max > 0))
    max = 0;
  float *c[4] = {&r.topLeft, &r.topRight, &r.bottomLeft, &r.bottomRight};
  for (int i = 0; i < 4; i++)
    *c[i] = *c[i] > max ? max : (*c[i] > 0 ? *c[i] : 0);
  return r;
}
```

- [x] Step 2: In `src/internal.h`, inside the `clay_impl.c` section comment block and before its `#ifndef CCOMPOSE_NO_BACKEND`, add:

```c
/* Each corner clamped to [0, min(width, height) / 2], as CSS does, so an
 * oversized radius such as RadiusAll(999) draws a pill. */
Clay_CornerRadius cc__clamp_corners(Clay_CornerRadius r, float width,
                                    float height);
```

- [x] Step 3: Create `tests/corner_radius_test.c`:

```c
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
```

- [x] Step 4: In `CMakeLists.txt`, after the `ccompose_add_test(ccompose_task_test ...)` line, add `ccompose_add_test(ccompose_corner_radius_test tests/corner_radius_test.c)` aligned with its neighbours.
- [x] Step 5: Run `cmake -S . -B build-headless -DCCOMPOSE_BACKEND_RAYLIB=OFF && cmake --build build-headless && ctest --test-dir build-headless --output-on-failure`
- [x] Step 6: Commit `src/clay_impl.c`, `src/internal.h`, `tests/corner_radius_test.c` and `CMakeLists.txt`.

### Task 2: clamp radii at every renderer draw site → verify: `cmake -S . -B build && cmake --build build` exits 0, `ctest --test-dir build --output-on-failure` exits 0, and `grep -n 'cornerRadius' renderer/raylib/clay_renderer_raylib.c` shows no read of a render command's radius that reaches a draw call without passing through `cc__clamp_corners` (comment lines and the `CC_RoundedImageCacheEntry` docs excepted)

**Blocked by:** Task 1

**Files:**
- Modify: `renderer/raylib/clay_renderer_raylib.c` (`cc__paint_shadow`, and the IMAGE, RECTANGLE, BORDER and CUSTOM cases of `Clay_Raylib_Render`)

- [x] Step 1: At the top of `cc__paint_shadow`, before `CC_ShadowOpts s = slot->opts;`, add so both shadow call sites are covered by one clamp against the shadowed element's box:

```c
  radius = cc__clamp_corners((Clay_CornerRadius){radius, radius, radius, radius},
                             bb.width, bb.height)
               .topLeft;
```

- [x] Step 2: In the IMAGE case, just before the `/* Rounded path: ...` comment, add `float img_radius = cc__clamp_corners(imgData->cornerRadius, boundingBox.width, boundingBox.height).topLeft;`. Replace `imgData->cornerRadius.topLeft > 0` with `img_radius > 0` and `(imgData->cornerRadius.topLeft * 2.0f) / shorter` with `(img_radius * 2.0f) / shorter`.
- [x] Step 3: In the RECTANGLE case, replace `Clay_RectangleRenderData *config = &renderCommand->renderData.rectangle;` with:

```c
      Clay_RectangleRenderData rect = renderCommand->renderData.rectangle;
      rect.cornerRadius = cc__clamp_corners(rect.cornerRadius,
                                            boundingBox.width,
                                            boundingBox.height);
      Clay_RectangleRenderData *config = &rect;
```

- [x] Step 4: In the BORDER case, replace `Clay_BorderRenderData *config = &renderCommand->renderData.border;` with:

```c
      Clay_BorderRenderData border = renderCommand->renderData.border;
      border.cornerRadius = cc__clamp_corners(border.cornerRadius,
                                              boundingBox.width,
                                              boundingBox.height);
      Clay_BorderRenderData *config = &border;
```

This feeds both `cc__draw_rounded_border` and the ring fallback.
- [x] Step 5: In the CUSTOM case's Draw slot background block, after `Clay_BoundingBox bg_bb = bg->boundingBox;`, add `float bg_radius = cc__clamp_corners(bg_cfg->cornerRadius, bg_bb.width, bg_bb.height).topLeft;`, then replace `bg_cfg->cornerRadius.topLeft > 0` with `bg_radius > 0` and `(bg_cfg->cornerRadius.topLeft * 2)` with `(bg_radius * 2)`.
- [x] Step 6: Run `cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure`
- [x] Step 7: Run `grep -n 'cornerRadius' renderer/raylib/clay_renderer_raylib.c` and check each hit.
- [x] Step 8: Commit `renderer/raylib/clay_renderer_raylib.c`.
