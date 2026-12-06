---
title: widget-ids
date: 2026-12-06
status: approved
---

# widget-ids: Design

## Problem

`Button`, `CC_Hovered`, `CC_Clicked`, `CC_ElementDataOf`, `Row`, `Column`, `Box`, `Image`, `CC_TextInput` and the scroll helpers take a string id and intern it. An app that needs one id per list row formats its own ids into a buffer it manages, with rules about when that buffer may be reused. Issue #32.

## Goals

1. `const char *CC_IdF(const char *fmt, ...)` is declared in `include/ccompose/types.h`. It formats like `printf` and returns an interned string that stays valid until `CC_Shutdown()`. Criterion: the headless test `ccompose_id_test` asserts `strcmp(CC_IdF("week.day%d", 3), "week.day3") == 0` and that two calls with the same result return the same pointer.
2. `CC_IdI(label, index)` is a macro in `include/ccompose/types.h` that returns the interned string `"<label>[<index>]"`. Criterion: `ccompose_id_test` asserts `strcmp(CC_IdI("row", 2), "row[2]") == 0` and that `CC_IdI("row1", 1)` and `CC_IdI("row", 11)` differ.
3. A formatted result longer than any internal buffer is interned whole, never truncated. Criterion: `ccompose_id_test` formats a 600-character id and asserts `strlen` of the result is 600.
4. The helpers work in every id slot without new widget variants. Criterion: `ccompose_id_test` lays out three `Button(CC_IdI("btn", i), ...)` cells, pushes the pointer over the second, and after a frame asserts `CC_Hovered(CC_IdI("btn", 1))` is true, `CC_Hovered(CC_IdI("btn", 0))` is false, and `CC_ElementDataOf(CC_IdF("btn[%d]", 2)).found` is true.
5. GCC and Clang check `CC_IdF` arguments against the format string. Criterion: the declaration carries `__attribute__((format(printf, 1, 2)))` under `__GNUC__`, and the build passes with the project's warnings.

## Non-goals

- `ButtonI`, `ButtonF` or other per-widget variants.
- Making `CC_IdI` hash the same as `CC_IDI`/`CLAY_IDI`. They are different ids, and the header says so.
- Freeing ids before `CC_Shutdown()`.
- The wiki page. Pushing the wiki repo is outside this run.

## Constraints

- No new dependency. Only `CC_IdF` and `CC_IdI` are added to the public API.
- Do not edit `external/clay/`.
- C11. Indentation follows the edited file (2 spaces).
- Commits carry no Co-Authored-By trailer and no Generated-with line.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

## Approach

Pushback: the issue proposes per-widget indexed variants such as `ButtonI`. Every id-taking widget already takes a `const char *` and interns it, so one helper that returns an interned string serves every widget at once. Decided (by `decide`): the smaller version, two helpers and no widget variants.

`src/intern.c` gains `CC_IdF`. It runs `vsnprintf` into a 256-byte stack buffer. When the result does not fit, it allocates `length + 1` bytes, formats again with a copy of the `va_list`, interns, and frees the buffer. It returns `CC_StrIntern(buf).chars`. A negative `vsnprintf` result returns `""`. Out of memory follows the intern table's existing rule: print and exit.

`CC_IdI(label, index)` expands to `CC_IdF("%s[%d]", (label), (int)(index))`. The bracket separator keeps `("row1", 1)` and `("row", 11)` apart.

`include/ccompose/button.h` drops the advice to fall back to `Row` plus `CC_PointerOver(CLAY_IDI(...))` and points at the helpers.

## Alternatives considered

- `ButtonI`/`ButtonF` style variants per widget: doubles the API surface for each of a dozen id slots, and every new widget needs its own pair.
- A ring buffer of formatted ids, as the app in the issue does: brings back the reuse rule the issue wants gone.

## Testing

New headless test `tests/id_test.c`, registered as `ccompose_id_test`, covering goals 1 to 4. Goal 5 is covered by building with the default warnings on GCC/Clang.

## Open questions

N/A: every question was settled by `decide` and logged.
