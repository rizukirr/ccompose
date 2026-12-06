# toggle and segmented control: Design

status: approved

## Intent

Add a toggle switch widget and a segmented control widget to ccompose, unstyled and configured through an options struct the way Button, Progress and TextInput are, for issue #31.

## Goals

1. `Toggle("id", &on)` draws a pill track with a round knob, flips `*on` on the frame the track is clicked, and returns true on that frame. Criterion: a headless test presses the pointer over the track and sees `*on` flip, the return value true, and the knob move to the other side.
2. `Segmented("id", labels, count, &selected)` draws one segment per label, sets `*selected` to the clicked segment and returns true on that frame. The selected segment gets `selectedColor`. Criterion: a headless test clicks the second segment and sees `selected == 1`, the return value true, and the selected background on that segment only.
3. Every colour, size and radius comes from the options struct, with zero meaning a default. Criterion: a headless test passes custom colours and finds them in the render commands.

## Non-goals

- No animation of the knob.
- No keyboard focus or keyboard selection.
- No disabled state.

## Constraints

- No new dependency. Public API `CC_*`, internal `cc__*`, 2 space indent, clang-format clean.
- Clicks read Clay's pointer state (`CLAY_POINTER_DATA_PRESSED_THIS_FRAME` over the element), which the raylib backend feeds each frame, so the widgets work and are testable headless.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

## Approach

New module `include/ccompose/toggle.h` and `src/toggle.c` holding both widgets. Each is a plain function taking `const char *id`, a pointer to the caller's state and an options struct, with a macro taking designated initialisers, like `TextInput`. Segment ids are `CC_IdI(id, i)`, so apps can query `CC_Hovered(CC_IdI("mode", 1))`.

### Alternatives considered

- Using `CC_Clicked` for the press. It is always false headless, so the widgets could not be tested. Clay's pointer state is what `CC_Clicked` is fed from under raylib, so the behaviour matches.
- Keeping the state inside ccompose keyed by id. The caller already owns a `bool` or an `int`, and the toast module shows library state needs reset and shutdown handling, so the caller keeps it.
