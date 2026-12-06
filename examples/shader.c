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
 *    so a white texture stretched over bb in shader mode always fills the
 *    box, whatever size the layout gives it. The shader gets the size as a
 *    uniform. Nothing needs resizing.
 *
 * 3. Where the callback runs. ccompose calls Draw callbacks from CC_End,
 *    between raylib's BeginDrawing and EndDrawing, with a scissor set to
 *    the box. BeginShaderMode and EndShaderMode are safe here. Do not call
 *    BeginDrawing again. A shader that needs several passes would render
 *    into a RenderTexture2D first: BeginTextureMode changes the target and
 *    the projection but keeps the scissor ccompose set for the box, which
 *    would clip the offscreen pass, so do those passes before CC_Begin,
 *    recreate the texture when bb changes size, and draw it with
 *    DrawTextureRec, flipping the source height because render textures
 *    are stored upside down.
 *
 * 4. Uniforms. Time comes from CC_Time and the mouse from raylib's
 *    GetMousePosition, which is in the same pixels as bb. The shader reads
 *    fragTexCoord, which raylib maps from 0,0 at the top left of the
 *    stretched texture to 1,1 at the bottom right. DrawRectangleRec would
 *    not work, because raylib draws shapes with a 1 pixel region of its
 *    default font texture, so a rectangle's fragTexCoord barely changes
 *    across it. gl_FragCoord would be flipped and scaled on high DPI
 *    screens.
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
static const char *FRAGMENT_SOURCE = SHADER_HEADER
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
  Texture2D white;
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
  DrawTexturePro(s->white, (Rectangle){0, 0, 1, 1},
                 (Rectangle){bb.x, bb.y, bb.width, bb.height}, (Vector2){0, 0},
                 0.0f, WHITE);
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
    Text("The box below is one texture drawn in shader mode. Resize the "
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

  /* A 1x1 white texture to draw the box with. Its full source rectangle
   * gives fragTexCoord 0,0 at the top left of the box and 1,1 at the
   * bottom right. */
  Image pixel = GenImageColor(1, 1, WHITE);
  g_state.white = LoadTextureFromImage(pixel);
  UnloadImage(pixel);

  CC_RUN_LOOP(frame);

  /* Before CC_Shutdown: it closes the window and the GL context. */
  UnloadTexture(g_state.white);
  UnloadShader(g_state.shader);
  CC_Shutdown();
  return 0;
}
