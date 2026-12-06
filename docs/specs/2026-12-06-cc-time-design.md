---
title: cc-time
date: 2026-12-06
status: approved
---

# cc-time: Design

## Problem

Apps call raylib's `GetTime()` and `GetFrameTime()` for timers and animation, so their timing code depends on the backend and they must include raylib.h. Issue #29.

## Goals

1. `double CC_Time(void)` is declared in `include/ccompose/core.h` and returns seconds since `CC_Init()`. Before `CC_Init()` and after `CC_Shutdown()` it returns 0. Criterion: the headless test `ccompose_time_test` asserts 0 before init, a value that never decreases across calls after init, and 0 after shutdown.
2. `float CC_FrameTime(void)` is declared in `include/ccompose/core.h` and returns seconds between the starts of the last two frames. Criterion: in `ccompose_time_test`, after two `CC_Begin`/`CC_End` frames with a busy wait of at least 20 ms between the two `CC_Begin` calls, `CC_FrameTime()` is at least 0.015 and below 5. Before the second frame it returns 0.
3. With the raylib backend, `CC_Time()` returns `GetTime()` and `CC_FrameTime()` returns `GetFrameTime()`. Criterion: the default raylib build compiles and its tests pass.
4. Headless builds (`CCOMPOSE_NO_BACKEND`) use a real clock from C11 `timespec_get`. Criterion: the headless test passes on the CI matrix (Linux, macOS, Windows MSVC).

## Non-goals

- Switching ccompose's own clocks (`cc__time` in `src/progress.c`, `GetTimeForCaret` in `src/text_input.c`) to `CC_Time`. Headless output of the caret and spinners stays as it is.
- Passing a headless frame time into `Clay_EndLayout`.
- A pause, scale or fixed-step clock.

## Constraints

- No new dependency. Only the two functions above are added to the public API.
- Do not edit `external/clay/`.
- C11. Indentation follows the edited file (2 spaces in `src/core.c` and `include/ccompose/core.h`).
- Commits carry no Co-Authored-By trailer and no Generated-with line.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

## Approach

Pushback: the smaller version is a wrapper over raylib that returns 0 headless. Decided (by `decide`): the slightly larger version with a real headless clock, because a constant 0 cannot be tested and hides timer bugs in headless apps.

`src/core.c` gains both functions. Backend builds return `GetTime()` and `GetFrameTime()` when `cc__initialized`, else 0. raylib starts its timer in `InitWindow`, which `CC_Init` calls, so `GetTime()` counts from `CC_Init`. Headless builds keep a static `double` start time set in `CC_Init`, a static last-begin time and a static frame time, updated in `CC_Begin`. The clock reads `timespec_get(&ts, TIME_UTC)` as `ts.tv_sec + ts.tv_nsec / 1e9`. A negative delta (the wall clock stepped back) counts as 0. `CC_Shutdown` resets the headless state.

## Alternatives considered

- A new `time.h` module: rejected as more files for two functions that belong to the lifecycle.
- `clock_gettime(CLOCK_MONOTONIC)` headless: monotonic, but not on MSVC, so it needs a second Windows path. `timespec_get` works on all three CI platforms with one path.

## Testing

New headless test `tests/time_test.c`, registered as `ccompose_time_test`, covering goals 1, 2 and 4. Goal 3 is covered by building the default raylib configuration.

## Open questions

N/A: every question was settled by `decide` and logged.
