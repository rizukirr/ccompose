# toggle and segmented control: Implementation Plan

**Spec:** docs/specs/2026-12-06-toggle-segmented-design.md
**Goal:** Add `Toggle` and `Segmented` widgets with headless tests.
**Architecture:** New module `include/ccompose/toggle.h` and `src/toggle.c`. Both read Clay's pointer state for the press, mutate caller state, and emit plain Clay elements.

## Global constraints
- No new dependency.
- Public API `CC_*`, internal `cc__*`, 2 space indent, clang-format clean (CI runs it).
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

### Task 1: toggle module, both widgets, headless test → verify: `cmake -S . -B build-t10 -DCCOMPOSE_BACKEND_RAYLIB=OFF && cmake --build build-t10 && ctest --test-dir build-t10 --output-on-failure` exits 0, `cmake -S . -B build-t10r && cmake --build build-t10r` exits 0, and `clang-format --dry-run --Werror include/ccompose/toggle.h src/toggle.c include/ccompose.h tests/toggle_test.c` exits 0

**Blocked by:** none

**Files:**
- Create: `include/ccompose/toggle.h`
- Create: `src/toggle.c`
- Create: `tests/toggle_test.c`
- Modify: `include/ccompose.h` (add `#include "ccompose/toggle.h"` after `text_input.h`)
- Modify: `CMakeLists.txt` (add `src/toggle.c` to `ccompose_define_library`, and `ccompose_add_test(ccompose_toggle_test tests/toggle_test.c)` after the last `ccompose_add_test` line)

- [ ] Step 1: `toggle.h` declares:
  - `CC_ToggleOpts { float width; /* 44 */ float height; /* 24 */ float knobInset; /* 3 */ CC_Color onColor; /* global font color */ CC_Color offColor; /* onColor at 25% alpha */ CC_Color knobColor; /* white */ }`
  - `bool CC_Toggle(const char *id, bool *on, CC_ToggleOpts opts);` and `#define Toggle(id, on, ...) CC_Toggle((id), (on), (CC_ToggleOpts){__VA_ARGS__})`
  - `CC_SegmentedOpts { CC_Sizing sizing; /* width Fit, height Fixed(32) */ uint16_t fontId; uint16_t fontSize; /* globals */ uint16_t padding; /* 12, horizontal per segment */ float cornerRadius; /* 6, track and segments */ CC_Color color; /* track, default transparent */ CC_Color selectedColor; /* global font color */ CC_Color textColor; /* global font color */ CC_Color selectedTextColor; /* white */ }`
  - `bool CC_Segmented(const char *id, const char *const *labels, int count, int *selected, CC_SegmentedOpts opts);` and the `Segmented(id, labels, count, selected, ...)` macro.
  - A doc comment with usage, segment ids `CC_IdI(id, i)`, and the headless note.
- [ ] Step 2: `toggle.c`: a static `cc__pressed(CC_String id)` returning `CC_PointerOver(CC_SID(id)) && Clay_GetPointerState().state == CLAY_POINTER_DATA_PRESSED_THIS_FRAME`. Toggle: intern id, flip on press, then open the track (`CC_OpenElement`, LEFT_TO_RIGHT, Fixed width and height, padding knobInset, childAlignment x right when on else left, y center, radius 999, on or off colour) with one knob leaf (`cc__leaf`, Fixed square of height minus 2 insets, radius 999, knobColor). Segmented: NULL or empty guard, clamp nothing but only set on press, open track with id, each segment `CC_OpenElement(CC_StrIntern(CC_IdI(id, i)))` Grow width and height, padding x = padding, centred children, selectedColor and selectedTextColor when `i == *selected`, text via `CC__Text`.
- [ ] Step 3: `tests/toggle_test.c` headless, err handler asserting no Clay error, covering the three spec goals by `Clay_SetPointerState` press over the element and scanning render commands by id (pattern from `tests/button_test.c`).
- [ ] Step 4: register in `ccompose.h` and `CMakeLists.txt`, run the verify clause.
