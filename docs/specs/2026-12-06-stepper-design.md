# number stepper: Design

status: approved

## Intent

Add a number stepper widget to ccompose, unstyled and configured through an options struct the way Button, Progress and TextInput are, for issue #31.

## Goals

1. `Stepper("id", &value)` draws a minus button, the value as text and a plus button in one row. A press on minus lowers `*value` by `step`, a press on plus raises it, and the call returns true on that frame. Criterion: a headless test presses the pointer over each button and sees the value change by one step, the return value true on the press frame only, and the new value in the text render command.
2. `min` and `max` clamp the value when either is non-zero, and a press that cannot move the value returns false. Criterion: a headless test with `.min = 0, .max = 2` presses plus three times from 1 and minus three times from 2, and the value stays in 0 to 2 with false returned at each bound.
3. Every colour, size and radius comes from the options struct, with zero meaning a default. Criterion: a headless test passes custom colours and finds them in the render commands.

## Non-goals

- No floating point values.
- No press-and-hold repeat.
- No keyboard focus or typed entry.
- No disabled look at the bounds.

## Constraints

- No new dependency. Public API `CC_*`, internal `cc__*`, 2 space indent, clang-format clean.
- Presses read Clay's pointer state (`CLAY_POINTER_DATA_PRESSED_THIS_FRAME` over the element), as Toggle on PR #46 does, so the widget works and is testable headless.
- The value text is not interned, because every distinct value would stay in memory until CC_Shutdown. It is formatted into a static ring of buffers that outlives the frame's render.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

## Approach

New module `include/ccompose/stepper.h` and `src/stepper.c`. `CC_Stepper(const char *id, int *value, CC_StepperOpts opts)` with a `Stepper(id, value, ...)` macro taking designated initialisers. The buttons are opened with `CC_OpenButton`, so they get Button's hover and press feedback, with ids `"<id>.dec"` and `"<id>.inc"` from `CC_IdF`, so apps can query `CC_Hovered`. Arithmetic runs in `long long` and is clamped to the bounds and to the int range, so `INT_MAX` plus a step does not overflow.

### Alternatives considered

- Interning the value text with `CC_StrIntern`. One call, but a counter that runs through many values grows the intern table without bound. The ring costs a few lines and stays fixed.
- Keeping the value inside ccompose keyed by id. The caller already owns an `int`, and library state needs reset and shutdown handling.
