---
status: approved
topic: shader-example
---

# Shader example design

Issue #35: an app that paints a fragment shader inside a `Draw` callback has to work out on its own where to load and unload the shader relative to `CC_Init` and `CC_Shutdown`, how to follow a bounding box that changes size, that the callback already runs inside raylib's drawing, and how to feed time and mouse position to uniforms. A small runnable example answers each of those in code.

## Goals

1. `examples/shader.c` builds as target `ccompose_shader` into `build/examples/ccompose_shader` whenever the other examples build. Criterion: `cmake --build` of a raylib build produces the binary.
2. The example paints an animated fragment shader filling a `Draw` element's bounding box, with plain ccompose text laid on top, and the shader reacts to time and to the mouse position inside the box. Criterion: a run in a real window compiles and links the shader with no raylib shader error in the log, and a screenshot taken after a few frames shows non-background shader pixels inside the box and none outside it.
3. Comments in the example answer the four questions in issue #35: load after `CC_Init` and unload before `CC_Shutdown`, the box size arrives each frame through `bb` so no render texture needs resizing, the callback runs between `BeginDrawing` and `EndDrawing` with ccompose's scissor set so it may call `BeginShaderMode` directly but needs care with `BeginTextureMode`, and uniforms come from `CC_Time` and from raylib's `GetMousePosition`, which is in the same pixels as `bb`.
4. The example keeps animating under idle redraw by calling `CC_RequestFrames(0)` each frame.

## Non-goals

- The "Custom drawing with a shader" page on ccompose-web or the wiki: pushing another repository is outside the yolo go. The issue stays open for it.
- A render texture path. Drawing a rectangle in shader mode covers the box directly, and the comments say when a render texture would be needed.
- A new public API.

## Constraints

- No new dependency. The example includes `raylib.h`, which the raylib backend already provides, as `examples/landing.c` does.
- Builds on native GL 3.3 and on Emscripten (GLSL ES 100), choosing the shader source with `#ifdef __EMSCRIPTEN__`. Shader source is embedded as strings, so no new resource file.
- 2 space indent, clang-format clean.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

## Approach

Load the shader with `LoadShaderFromMemory(NULL, fragment_source)` after `CC_Init`, look up three uniform locations (`uSize`, `uTime`, `uMouse`), and unload it before `CC_Shutdown`. The `Draw` callback sets the uniforms from `bb`, `CC_Time()` and `GetMousePosition()` relative to `bb`, then wraps a `DrawTexturePro` of a 1x1 white texture stretched over `bb` in `BeginShaderMode` and `EndShaderMode`. The texture is made after `CC_Init` and unloaded with the shader. A full source rectangle maps texture coordinates 0 to 1 across `bb` with 0,0 at the top left, so the shader reads `fragTexCoord`. `DrawRectangleRec` would not do: raylib's `InitWindow` points the shapes texture at a 1 pixel region of the default font atlas, so a rectangle's texture coordinates span almost nothing and never needs `gl_FragCoord`, which would be flipped and scaled on high DPI screens.

Alternatives considered: rendering into a `RenderTexture2D` and blitting it, as Muslimtify's sky dial does, adds resize handling and a texture mode switch inside a draw pass that already has a scissor and a batch running, and buys nothing for a shader that only reads its own coordinates. It is described in a comment for shaders that need several passes.
