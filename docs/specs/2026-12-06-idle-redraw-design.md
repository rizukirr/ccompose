---
title: idle-redraw
date: 2026-12-06
status: approved
---

# idle-redraw: Design

## Problem

A ccompose app redraws at the display rate even when nothing changes, so an idle desktop app burns CPU and GPU. Apps work around it with raylib's `EnableEventWaiting` and their own bookkeeping for animations. Issue #27.

## Goals

1. `void CC_RequestFrames(double seconds)` is declared in `include/ccompose/core.h`. It asks ccompose to keep drawing frames for at least `seconds` from now. `0` or less asks for the next frame only. A shorter request never cuts a longer one short. Criterion: the headless test `ccompose_redraw_test` checks each of these through the internal flag `cc__redraw_wanted`, which `CC_End` sets to whether the next frame should draw without waiting for input.
2. Idle by default: when no frame is requested, the raylib backend enables raylib event waiting before `EndDrawing`, so the app sleeps until input arrives. When frames are requested it disables event waiting. Criterion: the default raylib build compiles and its tests pass, and `src/clay_impl.c` calls `EnableEventWaiting` and `DisableEventWaiting` from `cc__backend_end_frame`.
3. After `CC_Init`, and after every wait for input, ccompose keeps drawing for 0.1 s so state changed by the input shows. Criterion: in `ccompose_redraw_test`, the first frame after `CC_Init` sets `cc__redraw_wanted`, and a frame begun more than 0.15 s after the last request with nothing animating clears it.
4. ccompose's own animating parts request frames: a focused text field (caret blink), an indeterminate linear or circular progress (value below 0), an unfinished `CC_Spawn` task, and any Clay transition that is not idle or scroll container with momentum. Criterion: `ccompose_redraw_test` shows `cc__redraw_wanted` set by a frame with a focused `TextInput`, a frame with `LinearProgress(-1)`, and a frame while a spawned task is unfinished, and cleared again once each is gone. Transitions and momentum are covered by reading the code in review.
5. The demo and landing examples keep animating. Criterion: `examples/demo.c` and `examples/landing.c` call `CC_RequestFrames(0)` in their frame function, and the raylib build compiles them.

## Non-goals

- `CC_SetBackgroundFPS` or any lowered rate for an unfocused window.
- Waking exactly at the next caret blink edge.
- Waking the main thread from a worker thread.

## Constraints

- No new dependency. Only `CC_RequestFrames` is added to the public API.
- Do not edit `external/clay/` or `include/clay.h`.
- C11. Indentation follows the edited file (2 spaces in `src/` and `include/ccompose/`).
- Commits carry no Co-Authored-By trailer and no Generated-with line.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

## Approach

Pushback: a caret that requests frames only until its next blink edge would let a focused field idle, but raylib event waiting has no timeout, so it needs a platform hook. Decided (by `decide`): a focused field draws continuously, as the issue's own app does today.

`src/core.c` keeps a request deadline (`CC_Time()` based) and a next-frame flag. `CC_End` lays out, then decides: redraw is wanted when the flag is set, the deadline is in the future, or `cc__clay_animating()` reports an active transition or scroll momentum. It stores the decision in `bool cc__redraw_wanted`, clears the flag, and passes the decision to `cc__backend_end_frame`, which toggles raylib event waiting before `EndDrawing` and, when it waited, calls `CC_RequestFrames(0.1)` after. `CC_Init` ends with `CC_RequestFrames(0.1)`. `CC_Shutdown` resets the deadline and flag. `cc__task_poll` returns whether any task slot is still in use, and `CC_Begin` requests the next frame when it does. `CC_TextInput` requests the next frame while focused. `CC_LinearProgress` and `CC_CircularProgress` request it for a value below 0. `cc__clay_animating` lives in `src/clay_impl.c`, the TU with Clay's internals, and walks the current context's `transitionDatas` for a state other than idle and `scrollContainerDatas` for nonzero momentum or an active pointer scroll.

## Alternatives considered

- A frame counter instead of a 0.1 s settle window. Rejected: seconds behave the same with or without vsync.
- Hooking ccompose's easing functions to request frames. Rejected: misses `CC_EaseOut`, which is Clay's own.
