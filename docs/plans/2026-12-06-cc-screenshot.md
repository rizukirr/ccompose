# cc-screenshot: Implementation Plan

**Spec:** docs/specs/2026-12-06-cc-screenshot-design.md
**Goal:** Add `bool CC_Screenshot(const char *path)`, which saves the frame `CC_End()` just drew to an image file.
**Architecture:** One public function declared in `include/ccompose/core.h` and defined in `src/core.c` beside `CC_End`. The raylib build reads the screen with `LoadImageFromScreen` and writes it with `ExportImage`. The headless build returns false.

## Global constraints
- No new dependency. raylib already provides `LoadImageFromScreen`, `ExportImage` and `UnloadImage`.
- Public API names follow `CC_*`, internal ones `cc__*`, 2 space indent as in the existing sources (clang-format in CI).
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

### Task 1: CC_Screenshot with its headless test → verify: `cmake -S . -B build-t6 -DCCOMPOSE_BACKEND_RAYLIB=OFF && cmake --build build-t6 && ctest --test-dir build-t6 --output-on-failure` exits 0, `cmake -S . -B build-t6r && cmake --build build-t6r` exits 0, and `clang-format --dry-run --Werror include/ccompose/core.h src/core.c tests/screenshot_test.c` exits 0

**Blocked by:** none

**Files:**
- Modify: `include/ccompose/core.h` (after the `CC_End` declaration, line 126)
- Modify: `src/core.c` (after `CC_End`, end of file)
- Create: `tests/screenshot_test.c`
- Modify: `CMakeLists.txt` (the `ccompose_add_test` list, after `ccompose_rounded_fan_test`)

- [ ] Step 1: In `include/ccompose/core.h`, directly after `CC_RenderCommandArray CC_End(void);`, add:

```c

/* Save the frame CC_End() just drew to an image file at `path`, for
 * visual tests and bug reports. Call it after CC_End() and before the
 * next CC_Begin(). raylib picks the format from the extension, so use
 * ".png". The image is the window's size in render pixels, which is
 * larger than the layout size on a high DPI display.
 *
 * Returns true when the file was written. Returns false and writes
 * nothing when path is NULL, before CC_Init(), and always in headless
 * mode (CCOMPOSE_NO_BACKEND), where there is no window to read. */
bool CC_Screenshot(const char *path);
```

- [ ] Step 2: At the end of `src/core.c`, after `CC_End`, add:

```c

bool CC_Screenshot(const char *path) {
#ifndef CCOMPOSE_NO_BACKEND
  if (path == NULL || !cc__initialized)
    return false;
  /* vibekit: reads the back buffer after EndDrawing swapped it, as
   * raylib's own F12 screenshot does. GL leaves it undefined, so a driver
   * that discards it gives a blank image. Upgrade path: capture inside
   * cc__backend_end_frame before EndDrawing. */
  Image img = LoadImageFromScreen();
  bool ok = ExportImage(img, path);
  UnloadImage(img);
  return ok;
#else
  (void)path;
  return false;
#endif
}
```

- [ ] Step 3: Create `tests/screenshot_test.c`:

```c
/* Headless test - CC_Screenshot.
 *
 * Invariant: with no window to read, CC_Screenshot returns false and
 * writes no file, before CC_Init, after a frame, and for a NULL path. */

#include <assert.h>
#include <stdio.h>

#include "ccompose.h"

static const char *shot = "ccompose_screenshot_test.png";

static int file_exists(const char *path) {
  FILE *f = fopen(path, "rb");
  if (f == NULL)
    return 0;
  fclose(f);
  return 1;
}

int main(void) {
  remove(shot);

  assert(!CC_Screenshot(shot));
  assert(!CC_Screenshot(NULL));

  CC_Init();
  CC_Begin();
  Column("root", .layout = {.sizing = {Grow(), Grow()}}) {}
  CC_End();

  assert(!CC_Screenshot(shot));
  assert(!CC_Screenshot(NULL));
  assert(!file_exists(shot));

  CC_Shutdown();
  printf("screenshot_test: ok\n");
  return 0;
}
```

- [ ] Step 4: In `CMakeLists.txt`, after the line `ccompose_add_test(ccompose_rounded_fan_test   tests/rounded_fan_test.c)`, add `ccompose_add_test(ccompose_screenshot_test    tests/screenshot_test.c)`.
- [ ] Step 5: Run `clang-format -i include/ccompose/core.h src/core.c tests/screenshot_test.c`.
- [ ] Step 6: Run `cmake -S . -B build-t6 -DCCOMPOSE_BACKEND_RAYLIB=OFF && cmake --build build-t6 && ctest --test-dir build-t6 --output-on-failure`.
- [ ] Step 7: Run `cmake -S . -B build-t6r && cmake --build build-t6r`.
- [ ] Step 8: Commit the four files, not the build directories, with a subject saying why and no Co-Authored-By trailer or Generated line.
