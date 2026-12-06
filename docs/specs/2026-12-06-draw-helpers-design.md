---
title: draw-helpers
date: 2026-12-06
status: approved
---

# draw-helpers: Design

## Problem

A `Draw` callback gets a `CC_BoundingBox` and draws with raylib, so it converts `CC_Color` (floats 0 to 255) to raylib's `Color` by hand and calls raylib directly for simple shapes. Issue #34.

## Goals

1. `Color CC_ToRaylibColor(CC_Color c)` is a `static inline` function in `include/ccompose/draw.h`, declared only when the raylib backend is on (raylib.h is already exposed then). Each channel is rounded to the nearest integer and clamped to 0 to 255. Criterion: the raylib build compiles a test call, and a headless test cannot see it, so a raylib-only check in `examples/demo.c` uses it.
2. `void CC_FillRect(CC_BoundingBox bb, CC_Color color)` fills the box. Criterion: raylib build compiles, the demo uses it.
3. `void CC_FillRoundedRect(CC_BoundingBox bb, CC_CornerRadius radius, CC_Color color)` fills the box with each corner's own radius, each clamped to half the shorter side, drawn by the same code the renderer uses for element backgrounds. Criterion: raylib build compiles, the demo uses it.
4. `void CC_FillArc(CC_Vector2 center, float inner_radius, float outer_radius, float start_deg, float end_deg, CC_Color color)` fills a ring segment (raylib `DrawRing`, angles in degrees, 0 points right, positive turns clockwise on screen). An inner radius of 0 gives a pie slice. Criterion: raylib build compiles, the demo uses it.
5. `void CC_StrokeLine(CC_Vector2 from, CC_Vector2 to, float thickness, CC_Color color)` draws a line (raylib `DrawLineEx`). Criterion: raylib build compiles, the demo uses it.
6. In headless builds the four draw functions exist and do nothing. Criterion: headless test `ccompose_draw_helpers_test` calls each one inside a frame and exits 0.

## Non-goals

- `CC_DrawText`, which the issue also mentions. It needs font and measure choices and is not in this task.
- Moving ccompose's own renderer onto these helpers.
- Stroked rectangles, circles and gradients.

## Constraints

- No new dependency. Only the names in the goals are added to the public API.
- Do not edit `external/clay/`.
- C11. Indentation is 2 spaces, per `.clang-format`.
- Commits carry no Co-Authored-By trailer and no Generated-with line.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

## Approach

The helpers join the existing draw module: declarations in `include/ccompose/draw.h`, bodies in `src/draw.c` with a raylib block and a headless block of no-ops. `CC_FillRoundedRect` reuses the renderer's per-corner fill: `src/clay_impl.c` gains `void cc__fill_box(Clay_BoundingBox, Clay_CornerRadius, Clay_Color)`, declared in `src/internal.h`, which calls the renderer's file-local `cc__fill_rect`. `CC_FillRect` is `CC_FillRoundedRect` with zero radii. `CC_ToRaylibColor` is `static inline` because raylib's `Color` is only visible with the backend on.

Pushback: the issue asks for backend-neutral calls, while `CC_ToRaylibColor` ties user code to raylib. Decided (by `decide`): ship both, as the task names both. The helper is gated on the backend so headless code cannot depend on it.

## Alternatives considered

- A macro for `CC_ToRaylibColor`: works without the backend guard but evaluates its argument four times.
- A new `paint` module: more files for five functions that belong next to `Draw`.

## Testing

New headless test `tests/draw_helpers_test.c`, registered as `ccompose_draw_helpers_test`. The raylib side is covered by `examples/demo.c`'s `paint_canvas`, which switches to the helpers and builds with the default configuration.
