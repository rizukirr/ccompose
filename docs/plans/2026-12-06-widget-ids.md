# widget-ids: Implementation Plan

**Spec:** docs/specs/2026-12-06-widget-ids-design.md
**Goal:** Add `CC_IdF` and `CC_IdI` so every id-taking widget accepts a formatted or indexed id that ccompose interns.
**Architecture:** `CC_IdF` lives in `src/intern.c` beside `CC_StrIntern`, formats with `vsnprintf` into a stack buffer or a heap buffer when longer, and returns the interned chars. `CC_IdI` is a macro over `CC_IdF`. Widgets are unchanged because they already intern a `const char *` id.

## Global constraints
- No new dependency. Only `CC_IdF` and `CC_IdI` are added to the public API.
- Do not edit `external/clay/`.
- C11. Indentation follows the edited file (2 spaces).
- Commits carry no Co-Authored-By trailer and no Generated-with line.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

### Task 1: CC_IdF, CC_IdI and their headless test → verify: `cmake -S . -B build-h -DCCOMPOSE_BACKEND_RAYLIB=OFF && cmake --build build-h && ctest --test-dir build-h --output-on-failure` exits 0, and `clang-format --dry-run --Werror include/ccompose/types.h include/ccompose/button.h src/intern.c tests/id_test.c` exits 0

**Blocked by:** none

**Files:**
- Modify: `include/ccompose/types.h` (after the `CC__Str` define)
- Modify: `include/ccompose/button.h` (the comment paragraph that says to use Row/Box plus `CC_PointerOver(CLAY_IDI("row", i))` for indexed ids)
- Modify: `src/intern.c` (append after `CC_StrIntern`, add includes)
- Create: `tests/id_test.c`
- Modify: `CMakeLists.txt` (test list, after `ccompose_time_test`)

- [ ] Step 1: In `include/ccompose/types.h`, after `#define CC__Str(s) CC_StrIntern(s)`, add:

```c
/* Format an id like printf and intern it. The result stays valid until
 * CC_Shutdown(), so pass it to any id-taking widget without managing a
 * buffer:
 *
 *     for (int i = 0; i < 7; ++i) {
 *         if (CC_Clicked(CC_IdF("week.day%d", i))) pick(i);
 *         Button(CC_IdF("week.day%d", i), ...) { ... }
 *     }
 *
 * Every distinct id is kept until CC_Shutdown(), so format ids from a
 * bounded set (indices, keys), not from values that change every frame. */
#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 1, 2)))
#endif
const char *CC_IdF(const char *fmt, ...);

/* Indexed id: the interned string "label[index]", for list rows and grid
 * cells, e.g. Button(CC_IdI("row", i), ...) with CC_Clicked(CC_IdI("row",
 * i)). It is a string id, so it does not match CC_IDI("row", i), which
 * hashes the pair differently. */
#define CC_IdI(label, index) CC_IdF("%s[%d]", (label), (int)(index))
```

- [ ] Step 2: In `include/ccompose/button.h`, replace the paragraph

```
 * The id passed to Button / CC_Hovered / CC_Clicked is hashed at
 * runtime via CC_SID. For indexed ids (e.g. list rows), use Row/Box +
 * CC_PointerOver(CLAY_IDI("row", i)) directly.
```

with

```
 * The id passed to Button / CC_Hovered / CC_Clicked is hashed at
 * runtime via CC_SID. For indexed ids (e.g. list rows), pass
 * CC_IdI("row", i), or CC_IdF("row.%d", i) for any printf format.
 * ccompose interns the result, so there is no buffer to manage.
```

- [ ] Step 3: In `src/intern.c`, add `#include <stdarg.h>` next to the other includes, and append:

```c
const char *CC_IdF(const char *fmt, ...) {
  char stack[256];
  va_list args;
  va_start(args, fmt);
  int length = vsnprintf(stack, sizeof stack, fmt, args);
  va_end(args);
  if (length < 0)
    return "";
  if ((size_t)length < sizeof stack)
    return CC_StrIntern(stack).chars;

  char *heap = (char *)malloc((size_t)length + 1u);
  if (heap == NULL) {
    fprintf(stderr, "ccompose: out of memory formatting id\n");
    exit(EXIT_FAILURE);
  }
  va_start(args, fmt);
  vsnprintf(heap, (size_t)length + 1u, fmt, args);
  va_end(args);
  const char *interned = CC_StrIntern(heap).chars;
  free(heap);
  return interned;
}
```

- [ ] Step 4: Create `tests/id_test.c`:

```c
/* Headless test - CC_IdF and CC_IdI.
 *
 * Invariants:
 *   1. CC_IdF formats like printf and interns: equal results share a
 *      pointer.
 *   2. CC_IdI(label, i) is "label[i]", and ("row1", 1) differs from
 *      ("row", 11).
 *   3. A long formatted id is interned whole.
 *   4. The ids work in Button, CC_Hovered and CC_ElementDataOf.
 * */

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "ccompose.h"

static bool saw_error = false;

static void err_handler(CC_ErrorData err) {
  saw_error = true;
  fprintf(stderr, "clay error: %.*s\n", (int)err.errorText.length,
          err.errorText.chars);
}

/* Three 100x40 buttons side by side: btn[0] at x 0..100, btn[1] at
 * 100..200, btn[2] at 200..300. */
static void frame(void) {
  CC_Begin();
  Row("Root", .layout = {.sizing = {Grow(), Grow()}}) {
    for (int i = 0; i < 3; ++i) {
      Button(CC_IdI("btn", i), .layout = {.sizing = {Fixed(100), Fixed(40)}},
             .backgroundColor = Color(40, 100, 200, 255)) {}
    }
  }
  CC_End();
}

int main(void) {
  CC_SetViewport(400.0f, 300.0f);
  CC_SetErrorHandler(err_handler);
  CC_Init();

  const char *a = CC_IdF("week.day%d", 3);
  assert(strcmp(a, "week.day3") == 0 && "CC_IdF format wrong");
  assert(CC_IdF("week.day%d", 3) == a && "CC_IdF not interned");
  assert(CC_IdF("week.%s%d", "day", 3) == a && "equal ids differ");

  assert(strcmp(CC_IdI("row", 2), "row[2]") == 0 && "CC_IdI format wrong");
  assert(strcmp(CC_IdI("row1", 1), CC_IdI("row", 11)) != 0 &&
         "CC_IdI collision");

  char long_part[601];
  memset(long_part, 'x', 600);
  long_part[600] = '\0';
  assert(strlen(CC_IdF("%s", long_part)) == 600 && "long id truncated");

  frame();
  Clay_SetPointerState((CC_Vector2){150, 20}, false);
  frame();
  assert(CC_Hovered(CC_IdI("btn", 1)) && "indexed button not hovered");
  assert(!CC_Hovered(CC_IdI("btn", 0)) && "wrong button hovered");
  assert(CC_ElementDataOf(CC_IdF("btn[%d]", 2)).found &&
         "formatted id did not find indexed button");

  assert(!saw_error && "Clay error leaked");

  CC_Shutdown();
  printf("id ok\n");
  return 0;
}
```

- [ ] Step 5: In `CMakeLists.txt`, after the `ccompose_time_test` line, add `    ccompose_add_test(ccompose_id_test            tests/id_test.c)`.
- [ ] Step 6: Run `clang-format -i include/ccompose/types.h include/ccompose/button.h src/intern.c tests/id_test.c`.
- [ ] Step 7: Run `cmake -S . -B build-h -DCCOMPOSE_BACKEND_RAYLIB=OFF && cmake --build build-h && ctest --test-dir build-h --output-on-failure`.
- [ ] Step 8: Run `cmake -S . -B build && cmake --build build` to build the raylib configuration with the format attribute.
- [ ] Step 9: Commit with the subject `Let widgets take formatted and indexed ids so apps stop managing id buffers` and `Closes #32` in the body.
