# Repository Guidelines

## Project Structure & Module Organization
- `src/`: library implementation, one `.c` per module (`core.c`, `element.c`, `text_input.c`, ...). `clay_impl.c` holds `CLAY_IMPLEMENTATION`, the raylib renderer and the backend glue. `internal.h` declares the `cc__*` state shared between modules and is never installed.
- `include/`: `ccompose.h` is the umbrella header users include. Each module's public API lives in `include/ccompose/<module>.h` (`types.h`, `sugar.h`, `core.h`, `element.h`, ...). Vendored `clay.h` sits next to them.
- `tests/`: headless CTest smoke tests (`smoke_test.c`).
- `examples/`: runnable sample app (`demo.c`).
- `renderer/raylib/`: bundled raylib renderer headers/sources.
- `external/clay/`: upstream Clay dependency (treat as vendored; avoid local edits unless updating vendor code intentionally).
- Docs: the GitHub wiki (`https://github.com/rizukirr/ccompose.wiki.git`), cloned separately. It is not in this repo. Update it alongside any public API change.

## Build, Test, and Development Commands
- Configure: `cmake -S . -B build`
- Build all: `cmake --build build`
- Run tests: `ctest --test-dir build --output-on-failure`
- Run example: `./build/examples/ccompose_demo`
- Headless build (CI-friendly): `cmake -S . -B build -DCCOMPOSE_BACKEND_RAYLIB=OFF`
- Disable optional targets as needed:
  - `-DCCOMPOSE_BUILD_TESTS=OFF`
  - `-DCCOMPOSE_BUILD_EXAMPLES=OFF`

## Coding Style & Naming Conventions
- Language: C11+ (configured via `CCOMPOSE_C_STANDARD`, defaults to `11`).
- Indentation: 4 spaces; no tabs.
- Naming:
  - Public API: `CC_*` (functions/types/macros).
  - Internal symbols: `cc__*`. File-local ones are `static`. Ones shared across modules are declared in `src/internal.h`.
- New feature: add `include/ccompose/<module>.h`, include it from `ccompose.h`, add `src/<module>.c` to the `ccompose_define_library` source list in `CMakeLists.txt`.
  - Files: lowercase snake case (`text_input.c`, `smoke_test.c`).
- Prefer small, focused functions and direct use of existing Clay/ccompose helpers before adding abstractions.

## Testing Guidelines
- Framework: CTest + C assertions (`assert`).
- Add/extend tests in `tests/` and register them in `CMakeLists.txt` with `add_test(...)`.
- Keep tests deterministic and headless when possible (`CCOMPOSE_NO_BACKEND` path).
- Naming: `<feature>_test.c` or `<scope>_smoke_test.c`.

## Commit & Pull Request Guidelines
- Follow the Lore commit protocol used in this repository:
  - Subject explains **why**.
  - Include trailers when relevant: `Constraint:`, `Rejected:`, `Confidence:`, `Scope-risk:`, `Directive:`, `Tested:`, `Not-tested:`.
- Keep commits small and reversible; avoid mixing refactors with behavior changes.
- PRs should include:
  - concise problem/solution summary,
  - verification evidence (build + `ctest` output),
  - linked issue(s), and
  - screenshots/GIFs for UI-visible example changes.

## Security & Configuration Tips
- Do not commit generated build artifacts from `build/`.
- Prefer `CCOMPOSE_BACKEND_RAYLIB=OFF` for CI/headless environments.
- When touching `external/clay/` or `renderer/raylib/`, document version/source rationale in the PR.
