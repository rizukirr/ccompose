# dropdown on a floating popup: Design

status: approved

## Intent

Add a dropdown widget to ccompose, built on a general floating popup that closes on an outside click or Escape, with keyboard choice, unstyled and configured through an options struct like Button, for issue #31.

## Goals

1. `Popup("id", ...)` is a scoped block that emits its children only while that popup is open, as a floating element above the layout attached to the enclosing element. `CC_PopupOpen`, `CC_PopupClose`, `CC_PopupToggle` and `CC_PopupIsOpen` control it. Criterion: a headless test opens a popup and finds its rectangle in the render commands with a zIndex above 0, then closes it and finds nothing.
2. An open popup closes on a pointer press outside it, but not on the press that opened it, and on Escape. Criterion: a headless test opens on a press frame and the popup survives that frame, then a later press outside closes it, and a press inside does not. A second test calls `cc__popup_key(CC_KEY_ESCAPE)` and sees it closed.
3. `Dropdown("id", labels, count, &selected)` shows `labels[selected]`, toggles its list on a press over it, sets `selected` to the pressed option and returns true on that frame, then closes. Option ids are `CC_IdI(id, i)`. Criterion: a headless test presses the trigger, sees the option rectangles, presses option 2 and sees `selected == 2`, the return value true and the popup closed.
4. While the list is open, Up and Down move a highlight, Home and End jump to the ends, and Enter picks the highlighted option. The highlight starts at the current selection. Criterion: a headless test drives `cc__dropdown_key` and checks the highlight and the pick.
5. Every colour, size and radius comes from the options struct, with zero meaning a default. Criterion: a headless test passes custom colours and finds them in the render commands.

## Non-goals

- No keyboard focus, so no opening the dropdown from the keyboard.
- No scrolling inside a long list.
- No more than one popup open at once.
- No animation.

## Constraints

- No new dependency. Public API `CC_*`, internal `cc__*`, 2 space indent, clang-format and cppcheck clean (no function call inside `assert`).
- Presses read Clay's pointer state, which the raylib backend feeds each frame, so behaviour is testable headless.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

## Approach

New module `include/ccompose/popup.h` and `src/popup.c` holding the popup and the dropdown. ccompose keeps one slot: the open popup's id hash, an armed flag and the dropdown highlight, cleared by `CC_Shutdown`. The popup scope is a floating element (attach to parent, element top left on parent bottom left, zIndex 100, clipTo none, pointer capture) so it escapes scroll clipping and blocks clicks below it. Before emitting, it handles Escape and the outside press. The dropdown's popup id is `CC_IdF("%s.popup", id)`, and its width is at least the trigger's width from the last layout.

### Alternatives considered

- Caller-owned open state (`bool *open`). Every dropdown would need a bool and a highlight int in the app, and two open menus would need the app to close one. One library slot is less code for apps and matches how menus behave.
- Injecting fake key presses into `input.c` for tests. That puts test plumbing in the shipped input path, where two small internal key handlers keep it out.
