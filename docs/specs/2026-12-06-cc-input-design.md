---
title: cc-input
date: 2026-12-06
status: approved
---

# cc-input: Design

## Problem

Apps include raylib.h to read the keyboard and mouse: `IsKeyDown`, `IsKeyPressed`, `GetMouseDelta`, `GetMouseWheelMoveV` and `IsMouseButtonDown`, for Ctrl `+` / `-` / `0` zoom, Escape to cancel an edit, and knowing whether the mouse moved. Issue #28.

## Goals

1. A new public header `include/ccompose/input.h`, included from `ccompose.h`, declares the enum `CC_Key` with `CC_KEY_*` constants for every key raylib 5.5 names on desktop (letters, digits, punctuation, whitespace and editing keys, arrows, navigation, locks, F1 to F12, modifiers, keypad), the enum `CC_MouseButton` with `CC_MOUSE_LEFT`, `CC_MOUSE_RIGHT` and `CC_MOUSE_MIDDLE`, and the modifier flags `CC_MOD_SHIFT`, `CC_MOD_CTRL`, `CC_MOD_ALT` and `CC_MOD_SUPER`. Each `CC_KEY_*` and `CC_MOUSE_*` value equals raylib's value of the same name. Criterion: `src/input.c` holds one `_Static_assert` per constant comparing it to raylib's, and the default raylib build compiles.
2. `bool CC_KeyDown(CC_Key)`, `bool CC_KeyPressed(CC_Key)`, `bool CC_MouseDown(CC_MouseButton)`, `bool CC_MousePressed(CC_MouseButton)`, `CC_Vector2 CC_MouseDelta(void)` and `CC_Vector2 CC_WheelDelta(void)` return raylib's `IsKeyDown`, `IsKeyPressed`, `IsMouseButtonDown`, `IsMouseButtonPressed`, `GetMouseDelta` and `GetMouseWheelMoveV` with the raylib backend. Headless builds return false and `{0, 0}`. Criterion: headless test `ccompose_input_test` asserts the headless values for every function, and the raylib build compiles and its tests pass.
3. `int CC_ModsDown(void)` returns the bitwise OR of the `CC_MOD_*` flags whose left or right key is held. `bool CC_ShortcutPressed(int mods, CC_Key key)` is true on the frame `key` is pressed while the held modifiers are exactly `mods`, so `CC_ShortcutPressed(CC_MOD_CTRL, CC_KEY_Z)` is false while Ctrl and Shift are held. Criterion: headless test asserts `CC_ModsDown() == 0` and `CC_ShortcutPressed` false. The raylib path is `CC_KeyPressed(key) && CC_ModsDown() == mods`, checked by reading.
4. `bool CC_MouseActive(void)` is true when the mouse moved, the wheel moved, or the left, right or middle button was pressed or released this frame. Criterion: headless test asserts false.

## Non-goals

- Moving ccompose's own input reads (`src/button.c`, `src/scroll.c`, `src/text_input.c`, `src/clay_impl.c`) onto the new functions.
- Key release, key repeat, mouse position or text character queries. Clay already exposes the pointer position.
- Headless input injection for tests.
- Android-only keys (`KEY_BACK`, `KEY_MENU`, `KEY_VOLUME_*`) and extra mouse buttons.

## Constraints

- No new dependency. Only the names in the goals are added to the public API.
- Do not edit `external/clay/`.
- C11. Indentation is 2 spaces, per `.clang-format`.
- Commits carry no Co-Authored-By trailer and no Generated-with line.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

## Approach

Pushback: the smaller version passes raylib's `int` key codes through untyped. Decided (by `decide`): typed `CC_Key` constants with raylib's numeric values, because the issue asks for ccompose constants and equal values make each wrapper a direct call with no mapping table. A future backend maps the values itself.

A new module, `include/ccompose/input.h` and `src/input.c`, added to the `ccompose_define_library` source list. `src/input.c` has a raylib block (static asserts plus the wrappers) and a headless block returning false and `{0, 0}`. `CC_ModsDown` and `CC_ShortcutPressed` are written once above the split on top of `CC_KeyDown` and `CC_KeyPressed`. The umbrella header comment lists the new functions.

## Alternatives considered

- Adding the functions to `button.h`: rejected, that header is about element interaction, and keyboard input is not.
- A switch-based mapping from `CC_Key` to raylib keys: more code for the same result while the values match.

## Testing

New headless test `tests/input_test.c`, registered as `ccompose_input_test`, covering the headless half of goals 2 to 4. Goal 1 and the raylib half of goal 2 are covered by building the default raylib configuration, where every static assert is compiled.

## Open questions

N/A: every question was settled by `decide` and logged.
