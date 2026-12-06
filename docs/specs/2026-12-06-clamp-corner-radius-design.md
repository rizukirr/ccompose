---
title: clamp-corner-radius
date: 2026-12-06
status: approved
---

# clamp-corner-radius: Design

## Problem

The raylib renderer passes each corner radius through as given. When a radius is larger than half the element's shorter side, the border fallback path (used when side widths differ or the border shader cannot load) draws its corner rings with that radius, so arcs land far outside the element, across the window (issue #25). Fills, rounded images and shadows only stay correct because raylib's `DrawRectangleRounded` caps roundness at 1, which ccompose never relies on by design. Apps work around it by sizing pills so the radius is exactly half the height.

## Goals

1. A pure helper `cc__clamp_corners(Clay_CornerRadius r, float width, float height)` returns each corner clamped to `[0, min(width, height) / 2]`. Criterion: `tests/corner_radius_test.c` asserts that radius 999 on a 100x30 box gives 15 on every corner, that radii already under the limit come back unchanged, that a negative radius becomes 0, and that a zero or negative size gives 0. The test passes under `ctest` in a headless build.
2. Every rounded draw site in `renderer/raylib/clay_renderer_raylib.c` uses clamped radii: the RECTANGLE fill, the BORDER case (both the shader path and the ring fallback), the rounded IMAGE mask, the background drawn under a Draw slot, and both Shadow paint calls. Criterion: `grep -n cornerRadius` in the renderer shows every read of a command's `cornerRadius` going through `cc__clamp_corners`, and the raylib build compiles.
3. `RadiusAll(999)` draws a pill at any size. Criterion: follows from goals 1 and 2, since every site sees at most half the shorter side.

## Non-goals

- Drawing each fill corner with its own radius. That is issue #26, a separate task.
- Changing how Clay computes or stores radii.

## Constraints

- No new dependency. No public API change: the helper is `cc__` internal, declared in `src/internal.h`.
- The helper must link in the headless library, so it lives in `src/clay_impl.c` outside the `CCOMPOSE_NO_BACKEND` guard.
- Do not edit `external/clay/`.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

## Approach

Pushback answered by decide: raylib already caps fill roundness, so only the border fallback visibly breaks. The task names fills, borders, rounded images and shadows, so the larger framing stands and every site is clamped.

Add `cc__clamp_corners` in `src/clay_impl.c` above the backend guard and declare it in `src/internal.h`. In the renderer, each case that reads a command's `cornerRadius` first takes `Clay_CornerRadius cr = cc__clamp_corners(<command radius>, bb.width, bb.height)` and uses `cr` from then on. For shadows the clamp uses the shadowed element's own bounding box, then spread and blur add to it as before. The border shader keeps its own clamp, which becomes a no-op.

## Alternatives considered

- Clamp only in the border ring fallback. The laziest change that fixes the reported symptom, but it leaves fills, images and shadows dependent on raylib's internal cap, and the task asks for every site.
- Rewrite the radii inside the render command array once before the draw loop. One call site, but it mutates Clay's output through a union whose layouts only happen to match, and the lookahead reads of the next command would still need care.

## Testing

`tests/corner_radius_test.c`, registered with `ccompose_add_test`, calls the helper headlessly with the cases in goal 1. The raylib build (`cmake -S . -B build && cmake --build build`) must compile the renderer with the new calls. Full `ctest` must pass.

## Open questions

N/A: none left after decide answered the pushback and approach.
