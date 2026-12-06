---
title: per-corner-fill-radius
date: 2026-12-06
status: approved
---

# per-corner-fill-radius: Design

## Problem

The raylib renderer fills a rounded element with `DrawRectangleRounded`, passing only `cornerRadius.topLeft`, so all four corners get that one radius (issue #26). `RadiusTopBottom(8, 0)` on a filled element draws four rounded corners, while the element's border already honours each corner. The same single-radius fill paints the background under a Draw slot.

## Goals

1. A pure helper `cc__rounded_rect_fan(float x, float y, float w, float h, Clay_CornerRadius r, int segments, float *xy)` writes a triangle-fan outline of the box: the centre first, then the perimeter counter-clockwise on screen (y down) starting at the top of the top-left corner, then the first perimeter point again to close it. A corner with radius > 0 adds `segments + 1` points on its arc, a corner with radius 0 adds its exact corner point. It returns the number of points. Criterion: `tests/rounded_fan_test.c` asserts, for a 100x40 box at (10, 20) with radii top-left 8, top-right 8, bottom-right 0, bottom-left 0 and 4 segments, that the count is 1 + 5 + 1 + 1 + 5 + 1 = 14, that the first point is the centre (60, 40), that the second point is (18, 20), that the bottom-left and bottom-right points are exactly (10, 60) and (110, 60), that every perimeter point lies inside the box and that the last point equals the second. The test passes under `ctest` in a headless build.
2. The RECTANGLE case and the Draw slot background fill each corner with its own radius. Criterion: a hidden-window render of a 100x40 blue element with `RadiusTopBottom(16, 0)` on white shows the top-left corner pixel (1 px in from the corner) as background and the bottom-left and bottom-right corner pixels as fill. At the base branch the bottom corner pixels are background.
3. Elements whose four radii are equal draw exactly as before, through `DrawRectangleRounded` or `DrawRectangle`. Criterion: the renderer code takes the old call for equal corners, checked by reading the diff.

## Non-goals

- Per-corner radii for rounded images and shadows. Both still use one radius.
- Anti-aliasing the fill edge.

## Constraints

- No new dependency. No public API change: the helper is `cc__` internal, declared in `src/internal.h`.
- The helper must link in the headless library, so it lives in `src/clay_impl.c` outside the `CCOMPOSE_NO_BACKEND` guard, next to `cc__clamp_corners`.
- Do not edit `external/clay/`.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

## Approach

`cc__rounded_rect_fan` walks the corners in screen counter-clockwise order (top-left, bottom-left, bottom-right, top-right). Corner k's arc runs from angle `270 - 90k` degrees down by 90 degrees around its own centre, so the arcs join through straight edges. The box is convex and the centre is inside it, so one fan covers it with no overlap, and a translucent fill composites evenly.

In the renderer a static `cc__fill_rect(Clay_BoundingBox, Clay_CornerRadius, Color)` clamps the radii with `cc__clamp_corners`. Equal corners keep the existing `DrawRectangleRounded` or `DrawRectangle` call. Different corners build the fan with 8 segments into a `Vector2` array and draw it with `DrawTriangleFan`. The RECTANGLE case and the Draw slot background both call it.

## Alternatives considered

- Reuse the border's signed-distance shader with the width set to cover the whole box. One shader already honours each corner and is anti-aliased, but every fill would then depend on the shader loading, and every fill's pixels would change, with a fallback still needed.
- Draw four `DrawCircleSector` calls plus rectangles, as the app workaround in the issue does. Pieces overlap at the seams, so a translucent fill shows darker lines.

## Testing

`tests/rounded_fan_test.c`, registered with `ccompose_add_test`, checks the helper headlessly. A hidden-window render program checks goal 2 at the base branch and on the run branch. The raylib build must compile and full `ctest` must pass.

## Open questions

N/A: decide answered scope and approach.
