# Plan: sharp text above the load size

Spec: docs/specs/2026-12-06-sharp-large-text-design.md

## Task 1: size scan, rebuild and docs

Files: `src/font.c`, `src/internal.h`, `src/clay_impl.c`, `include/ccompose/text.h`, `tests/font_atlas_test.c`, `CMakeLists.txt`.

1. `include/ccompose/text.h`: add `#define CC_FONT_MAX_ATLAS_SIZE 128` near `CC_LoadFont`, and rewrite the "Drawing larger than base_size still blurs" sentence: text drawn larger than `base_size` rebuilds the atlas at the drawn size, up to `CC_FONT_MAX_ATLAS_SIZE`, so it stays sharp. Font 0, raylib's bitmap default, is never rebuilt.
2. `src/font.c`, outside the backend guard: `void cc__font_wanted_sizes(Clay_RenderCommandArray commands, int *want, int count)`. For each text command with `fontId < count`, `want[fontId] = max(want[fontId], min(fontSize, CC_FONT_MAX_ATLAS_SIZE))`. The caller zeroes `want`. Declare it in `src/internal.h` with a comment.
3. `src/font.c`, backend: keep `static char *cc__font_paths[CC_MAX_FONTS]`, a malloc copy of the path in `CC_LoadFont`. Add `bool cc__font_grow(Clay_RenderCommandArray commands)`: zeroes a want array, calls the scan, and for each id from 1 below `cc__font_count` with a path and `want[id] > cc__fonts[id].baseSize`, loads the font at `want[id]` with the same `LoadFontEx(path, size, 0, 400)`, mipmaps and trilinear filter. On success it unloads the old one and stores the new one. On failure it keeps the old one. Returns true if any font changed. Add `void cc__font_free_paths(void)` that frees and nulls the paths. Declare both in `internal.h` under the backend guard.
4. `src/clay_impl.c`: in `cc__backend_end_frame`, before `BeginDrawing`, `if (cc__font_grow(commands)) redraw = true, CC_RequestFrames(0)`. In `cc__backend_shutdown`, call `cc__font_free_paths()`.
5. `tests/font_atlas_test.c`: build a `Clay_RenderCommandArray` by hand with text commands (font 1 at 20 and 48, font 2 at 300, a rectangle command with garbage text data, font id 9 when count is 4) and check the scan gives `{0, 48, 128, 0}` and leaves ids at or past count alone. Register it in `CMakeLists.txt` with `ccompose_add_test(ccompose_font_atlas_test tests/font_atlas_test.c)`.

→ verify: `cmake -S . -B build-h -DCCOMPOSE_BACKEND_RAYLIB=OFF && cmake --build build-h && ctest --test-dir build-h --output-on-failure` passes all tests including `ccompose_font_atlas_test`. `cmake -S . -B build-r && cmake --build build-r` builds with no new warnings. `clang-format --dry-run --Werror` on the changed C files is clean.
