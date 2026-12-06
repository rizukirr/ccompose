# shader-example: Implementation Plan

**Spec:** docs/specs/2026-12-06-shader-example-design.md
**Goal:** Add `examples/shader.c`, a runnable app whose `Draw` callback paints an animated fragment shader into its bounding box, with comments that answer the questions in issue #35.
**Architecture:** One new example file and one line in `examples/CMakeLists.txt`. The shader source is embedded as C strings, GLSL 330 natively and GLSL ES 100 under Emscripten, sharing one body. The callback sets uniforms and draws `DrawRectangleRec(bb)` inside `BeginShaderMode`.

## Global constraints
- No new dependency, no public API change, no change under `src/`, `include/`, `renderer/` or `external/`.
- 2 space indent, clang-format clean (CI runs it).
- Comments in plain prose: no em dash, no semicolon, no curly quotes.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

### Task 1: shader example → verify: `cmake -S . -B build-t15 -DCCOMPOSE_BUILD_TESTS=OFF && cmake --build build-t15 --target ccompose_shader` exits 0 and `test -x build-t15/examples/ccompose_shader`, and `clang-format --dry-run --Werror examples/shader.c` exits 0

**Blocked by:** none

**Files:**
- Create: `examples/shader.c`
- Modify: `examples/CMakeLists.txt` (add `ccompose_add_example(ccompose_shader  shader.c)` after the `ccompose_landing` line, aligned like the others)

- [ ] Step 1: Create `examples/shader.c` with this content:

```c
/* ccompose shader example.
 *
 * A Draw callback that paints an animated fragment shader into its
 * bounding box, with ordinary ccompose text laid on top. Move the mouse
 * over the box to light it up, and resize the window to see the shader
 * follow the box.
 *
 * Native:
 *     cmake -S . -B build && cmake --build build
 *     ./build/examples/ccompose_shader
 *
 * Web:
 *     emcmake cmake -S . -B build-web -DCCOMPOSE_BUILD_TESTS=OFF
 *     cmake --build build-web
 *     python3 -m http.server -d build-web/examples 8080
 *
 * What this example shows:
 *
 * 1. Lifetime. A shader is a GPU object, so it needs the GL context that
 *    CC_Init creates. Load it after CC_Init and unload it before
 *    CC_Shutdown, which closes the window and the context with it.
 *
 * 2. Size. The callback receives the element's bounding box every frame,
 *    so drawing a rectangle over bb in shader mode always fills the box,
 *    whatever size the layout gives it. The shader gets the size as a
 *    uniform. Nothing needs resizing.
 *
 * 3. Where the callback runs. ccompose calls Draw callbacks from CC_End,
 *    between raylib's BeginDrawing and EndDrawing, with a scissor set to
 *    the box. BeginShaderMode and EndShaderMode are safe here. Do not call
 *    BeginDrawing again. A shader that needs several passes would render
 *    into a RenderTexture2D first: BeginTextureMode changes the projection
 *    and ignores the scissor, so do those passes before CC_Begin (or in a
 *    callback, then restore the scissor yourself), recreate the texture
 *    when bb changes size, and draw it with DrawTextureRec, flipping the
 *    source height because render textures are stored upside down.
 *
 * 4. Uniforms. Time comes from CC_Time and the mouse from raylib's
 *    GetMousePosition, which is in the same pixels as bb. The shader reads
 *    fragTexCoord, which raylib maps from 0,0 at the top left of the
 *    rectangle to 1,1 at the bottom right. gl_FragCoord would be flipped
 *    and scaled on high DPI screens.
 *
 * 5. Idle redraw. ccompose draws a frame only on input by default, so an
 *    animation calls CC_RequestFrames(0) every frame it runs. */

#include "../include/ccompose.h"
#include "raylib.h"

#ifdef __EMSCRIPTEN__
#define SHADER_HEADER                                                          \
  "#version 100\n"                                                             \
  "precision mediump float;\n"                                                 \
  "varying vec2 fragTexCoord;\n"                                               \
  "#define FRAG_OUT gl_FragColor\n"
#else
#define SHADER_HEADER                                                          \
  "#version 330\n"                                                             \
  "in vec2 fragTexCoord;\n"                                                    \
  "out vec4 finalColor;\n"                                                     \
  "#define FRAG_OUT finalColor\n"
#endif

/* A slow plasma in box pixels, with a soft glow under the mouse. */
static const char *FRAGMENT_SOURCE =
    SHADER_HEADER
    "uniform vec2 uSize;\n"
    "uniform float uTime;\n"
    "uniform vec2 uMouse;\n"
    "void main() {\n"
    "  vec2 p = fragTexCoord * uSize;\n"
    "  float v = sin(p.x * 0.012 + uTime)\n"
    "          + sin(p.y * 0.017 - uTime * 1.3)\n"
    "          + sin((p.x + p.y) * 0.009 + uTime * 0.7);\n"
    "  vec3 col = 0.5 + 0.5 * cos(v + vec3(0.0, 2.0, 4.0));\n"
    "  col *= 0.55;\n"
    "  vec2 d = p - uMouse;\n"
    "  col += vec3(0.9, 0.95, 1.0) * exp(-dot(d, d) / 6000.0) * 0.7;\n"
    "  FRAG_OUT = vec4(col, 1.0);\n"
    "}\n";

typedef struct {
  Shader shader;
  int size_loc;
  int time_loc;
  int mouse_loc;
} ShaderState;

static ShaderState g_state;

static const CC_Color COLOR_TEXT = {240, 242, 248, 255};
static const CC_Color COLOR_MUTED = {150, 158, 180, 255};

static void paint_shader(CC_BoundingBox bb, void *user) {
  ShaderState *s = user;
  float size[2] = {bb.width, bb.height};
  float time = (float)CC_Time();
  Vector2 mouse = GetMousePosition();
  float local_mouse[2] = {mouse.x - bb.x, mouse.y - bb.y};

  SetShaderValue(s->shader, s->size_loc, size, SHADER_UNIFORM_VEC2);
  SetShaderValue(s->shader, s->time_loc, &time, SHADER_UNIFORM_FLOAT);
  SetShaderValue(s->shader, s->mouse_loc, local_mouse, SHADER_UNIFORM_VEC2);

  BeginShaderMode(s->shader);
  DrawRectangleRec((Rectangle){bb.x, bb.y, bb.width, bb.height}, WHITE);
  EndShaderMode();
}

static void frame(void) {
  CC_Begin();
  CC_RequestFrames(0); /* the shader animates every frame */

  Column("Root", .layout = {.sizing = {Grow(), Grow()},
                            .padding = PadAll(24),
                            .childGap = 16}) {
    Text("Fragment shader in a Draw callback", .textColor = COLOR_TEXT,
         .fontSize = 24);
    Text("The box below is one rectangle drawn in shader mode. Resize the "
         "window or move the mouse over it.",
         .textColor = COLOR_MUTED, .fontSize = 16,
         .wrapMode = CC_TEXT_WRAP_WORDS);

    Draw("Canvas", paint_shader, &g_state,
         .layout = {.sizing = {Grow(), Grow()},
                    .childAlignment = {.x = CC_ALIGN_X_CENTER,
                                       .y = CC_ALIGN_Y_CENTER}}) {
      Text("Children draw on top of the shader", .textColor = COLOR_TEXT,
           .fontSize = 20);
    }
  }

  CC_End();
}

int main(void) {
  CC_SetWindow(900, 640, "ccompose: shader in a Draw callback");
  CC_SetBackground((CC_Color){18, 18, 22, 255});
  CC_Init();

  /* After CC_Init: the GL context exists now. NULL keeps raylib's
   * default vertex shader. */
  g_state.shader = LoadShaderFromMemory(NULL, FRAGMENT_SOURCE);
  g_state.size_loc = GetShaderLocation(g_state.shader, "uSize");
  g_state.time_loc = GetShaderLocation(g_state.shader, "uTime");
  g_state.mouse_loc = GetShaderLocation(g_state.shader, "uMouse");

  CC_RUN_LOOP(frame);

  /* Before CC_Shutdown: it closes the window and the GL context. */
  UnloadShader(g_state.shader);
  CC_Shutdown();
  return 0;
}
```

- [ ] Step 2: In `examples/CMakeLists.txt`, add `ccompose_add_example(ccompose_shader  shader.c)` after the `ccompose_landing` line.

- [ ] Step 3: Run `clang-format -i examples/shader.c` so the file matches the repo style, then run the verify clause.

- [ ] Step 4: Commit with subject `Add a shader example so Draw callbacks have a working model for GPU drawing (#35)` and body naming what the comments answer, plus a `Tested:` trailer with the clause output. No Co-Authored-By trailer, no Generated line.

### Task 2: make fragTexCoord span the box → verify: the Task 1 clause passes, and a run of the example in a real window (40 frames, then `CC_Screenshot`) shows plasma bands that vary across the box: sampled pixels at the box's left, centre and right differ by more than 40 in at least one channel

**Blocked by:** 1

Root cause (verify round 1): raylib's `InitWindow` calls `SetShapesTexture` with a 1 pixel region of the default font atlas (`rcore.c`, the `SetShapesTexture(GetFontDefault().texture, ...)` call), so `DrawRectangleRec` gives every fragment almost the same `fragTexCoord` and the plasma renders flat.

**Files:**
- Modify: `examples/shader.c`

- [ ] Step 1: Add `Texture2D white;` to `ShaderState`.
- [ ] Step 2: In `main`, right after the uniform lookups, create it:

```c
  /* A 1x1 white texture to draw the box with. Its full source rectangle
   * gives fragTexCoord 0,0 at the top left of the box and 1,1 at the
   * bottom right. */
  Image pixel = GenImageColor(1, 1, WHITE);
  g_state.white = LoadTextureFromImage(pixel);
  UnloadImage(pixel);
```

and unload it next to the shader: `UnloadTexture(g_state.white);` right before `UnloadShader(g_state.shader);`.
- [ ] Step 3: In `paint_shader`, replace the `DrawRectangleRec(...)` line with:

```c
  DrawTexturePro(s->white, (Rectangle){0, 0, 1, 1},
                 (Rectangle){bb.x, bb.y, bb.width, bb.height},
                 (Vector2){0, 0}, 0.0f, WHITE);
```

- [ ] Step 4: In the top comment, point 2 says "drawing a rectangle over bb" and point 4 says raylib maps fragTexCoord "from 0,0 at the top left of the rectangle". Reword both to the white texture stretched over bb, and add one sentence to point 4: DrawRectangleRec would not work, because raylib draws shapes with a 1 pixel region of its default font texture, so a rectangle's fragTexCoord barely changes across it. In the second `Text` of `frame`, say "one texture drawn in shader mode" instead of "one rectangle drawn in shader mode".
- [ ] Step 5: `clang-format -i examples/shader.c`, run the Task 1 clause, commit with subject `Draw the shader example's box with a white texture so the shader sees the whole box (#35)` and a `Tested:` trailer. No Co-Authored-By trailer, no Generated line.

### Task 3: correct the scissor sentence → verify: the Task 1 clause passes, and `grep -c "ignores the scissor" examples/shader.c` prints 0

**Blocked by:** 2

Finding (verify round 2): raylib's `BeginTextureMode` binds the framebuffer and sets the viewport and projection but never touches the scissor, so the scissor ccompose set for the box stays on and clips the offscreen pass at the box's screen coordinates. The comment says the opposite.

**Files:**
- Modify: `examples/shader.c`

- [ ] Step 1: In point 3 of the top comment, replace "BeginTextureMode changes the projection and ignores the scissor, so do those passes before CC_Begin (or in a callback, then restore the scissor yourself)," with "BeginTextureMode changes the target and the projection but keeps the scissor ccompose set for the box, which would clip the offscreen pass, so do those passes before CC_Begin," keeping the rest of the sentence. Reflow the paragraph so no comment line passes 80 columns, including the "so a white texture stretched over bb" line in point 2.
- [ ] Step 2: `clang-format -i examples/shader.c`, run the clause, commit with subject `Correct the shader example's note on BeginTextureMode and the scissor (#35)` and a `Tested:` trailer. No Co-Authored-By trailer, no Generated line.
