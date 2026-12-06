---
title: cc-screenshot
date: 2026-12-06
status: approved
---

# cc-screenshot: Design

## Problem

Issue #30. Rendering one frame to a PNG is the cheapest visual test a ccompose app can have, but today an app has to include raylib.h and call `LoadImageFromScreen` and `ExportImage` itself. ccompose should offer `bool CC_Screenshot(const char *path)`, valid after `CC_End()`.

## Goals

1. `CC_Screenshot(path)` called after `CC_End()` in a raylib build writes the frame just drawn to `path` as an image and returns true. Criterion: a program that draws a solid red box over a blue background, calls `CC_End()` then `CC_Screenshot("x.png")`, gets true, and the PNG it wrote has a red pixel inside the box and a blue pixel outside it.
2. `CC_Screenshot` returns false and writes nothing when there is no window to read: in a headless build (`CCOMPOSE_NO_BACKEND`), before `CC_Init()`, or when `path` is NULL. Criterion: a headless CTest asserts false and that no file appears at the path.
3. The function is declared in `include/ccompose/core.h` with a comment that says when it is valid, what it captures and what it returns. Criterion: the header compiles in the sdk consumer and every existing test still passes.

## Non-goals

- Enforcing the `.png` extension. The path goes to raylib's `ExportImage`, which picks the format from the extension.
- The wiki doc section the issue suggests. The wiki is a separate repository and pushing to it is outside this run, so the pull request notes it for the maintainer.
- Capturing offscreen or without a window.

## Constraints

- No new dependency. raylib already provides `LoadImageFromScreen`, `ExportImage` and `UnloadImage`.
- Public API names follow `CC_*`, internal ones `cc__*`, 2 space indent as in the existing sources (clang-format in CI).
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

## Approach

Approach A. `CC_Screenshot` lives in `src/core.c` beside `CC_End`. In a raylib build it returns false when `path` is NULL or `cc__initialized` is false, otherwise it calls `LoadImageFromScreen()`, `ExportImage(img, path)`, `UnloadImage(img)` and returns the export result. In a headless build it returns false. The image is at the window's render size in pixels, so on a high DPI display it is the scaled size, the same as raylib's own screenshot.

Pushback outcome: no simpler framing, the requirement is already minimal.

## Alternatives considered

A, read the screen after `CC_End` (chosen). Smallest change, mirrors raylib's own F12 screenshot, which reads the same buffer after `EndDrawing` swaps, and the Muslimtify code that motivated the issue. The ceiling: the OpenGL spec leaves the back buffer undefined after a swap, so a driver that discards it would give a blank image. The upgrade path is approach C.

B, redraw the retained render commands into an offscreen render texture and export that. Defined on every driver, but it runs every Draw callback a second time, breaks a Draw callback that uses texture mode itself, and adds about 30 lines.

C, `CC_Screenshot` records the path and the next `CC_End` reads the pixels before `EndDrawing`. Defined behaviour, but it captures the next frame, not the last one, and the return value cannot report whether the export worked.

## Testing

- A headless CTest, `tests/screenshot_test.c`, covers goal 2: false in a headless build, before and after `CC_Init`, with a NULL path, and no file written.
- Goal 1 needs a window, which CI does not have, so verify runs a throwaway program against the raylib build on this machine's display and checks two pixels of the PNG.

## Open questions

N/A: every question was answered by the decision log for this task.
