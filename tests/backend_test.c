/* Raylib backend test. Needs a display and uses a hidden window.
 *
 * Invariants:
 *   1. Drawing text, shutting down, starting again and drawing text is clean.
 *   2. Text with a font id that was never loaded is measured and drawn with
 *      the default font, both just past the font table and far past it.
 *   3. An app that calls Clay_Raylib_Render itself draws with the fonts in
 *      the array it passes.
 *   4. A rounded image keeps its transparent pixels and cuts each corner by
 *      its own radius, also inside a render texture the app opened.
 *   5. A color overlay still applies after a rounded border.
 * */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

#include "ccompose.h"

/* Compiled into the library but not in its headers. */
void Clay_Raylib_Render(Clay_RenderCommandArray commands, Font *fonts);

#define SKIPPED 77

static void frame(void) {
  CC_Begin();
  Column("root", .layout = {.sizing = {Grow(), Grow()}}) {
    Text("hello", .fontSize = 20);
    Text("hello", .fontId = 16, .fontSize = 20);
    Text("hello", .fontId = 4000, .fontSize = 20);
  }
  CC_RenderCommandArray cmds = CC_End();

  float width[3];
  int texts = 0;
  for (int32_t i = 0; i < cmds.length; ++i) {
    CC_RenderCommand *c = CC_RenderCommandArray_Get(&cmds, i);
    if (c && c->commandType == CLAY_RENDER_COMMAND_TYPE_TEXT) {
      assert(texts < 3);
      width[texts++] = c->boundingBox.width;
    }
  }
  assert(texts == 3 && width[0] > 0.0f);
  assert(width[1] == width[0] && width[2] == width[0]);
}

/* Total brightness of a text drawn with font id out of fonts. */
static long ink(Font *fonts, uint16_t id) {
  CC_Begin();
  Column("own") { Text("Wg", .fontId = id, .fontSize = 40); }
  CC_RenderCommandArray cmds = Clay_EndLayout(0.0f);
  RenderTexture2D target = LoadRenderTexture(200, 100);
  BeginTextureMode(target);
  ClearBackground(BLACK);
  Clay_Raylib_Render(cmds, fonts);
  EndTextureMode();
  Image image = LoadImageFromTexture(target.texture);
  long sum = 0;
  for (int y = 0; y < image.height; ++y)
    for (int x = 0; x < image.width; ++x)
      sum += GetImageColor(image, x, y).r;
  UnloadImage(image);
  UnloadRenderTexture(target);
  return sum;
}

static void own_fonts(void) {
  /* The default font with every glyph drawn as the one for '.'. */
  Font dots = GetFontDefault();
  Rectangle recs[256];
  assert(dots.glyphCount <= 256);
  for (int i = 0; i < dots.glyphCount; ++i)
    recs[i] = dots.recs[GetGlyphIndex(dots, '.')];
  dots.recs = recs;
  Font fonts[2] = {GetFontDefault(), dots};
  assert(ink(fonts, 0) > 0);
  assert(ink(fonts, 1) != ink(fonts, 0) && "own font ignored");
}

static bool near(Color a, Color b) {
  return abs(a.r - b.r) < 8 && abs(a.g - b.g) < 8 && abs(a.b - b.b) < 8;
}

static void rounded(void) {
  const Color pure_blue = {0, 0, 255, 255};
  /* Left half clear, right half red. */
  Image half = GenImageColor(40, 40, BLANK);
  ImageDrawRectangle(&half, 20, 0, 20, 40, RED);
  Texture2D texture = LoadTextureFromImage(half);
  UnloadImage(half);
  CC_Sizing size = {Fixed(40), Fixed(40)};

  CC_Begin();
  Row("row") {
    Image("image", ImgFill(&texture), .layout = {.sizing = size},
          .cornerRadius = RadiusTopBottom(16, 0));
    Row("tinted", .overlayColor = Color(0, 0, 255, 255)) {
      Box("bordered", .layout = {.sizing = size}, .cornerRadius = RadiusAll(8),
          .border = {.color = Color(255, 0, 0, 255), .width = BorderAll(4)}) {}
      Box("plain", .layout = {.sizing = size},
          .backgroundColor = Color(255, 0, 0, 255)) {}
    }
  }
  CC_RenderCommandArray cmds = Clay_EndLayout(0.0f);
  RenderTexture2D target = LoadRenderTexture(120, 40);
  BeginTextureMode(target);
  ClearBackground(GREEN);
  Font font = GetFontDefault();
  Clay_Raylib_Render(cmds, &font);
  EndTextureMode();
  Image out = LoadImageFromTexture(target.texture);
  ImageFlipVertical(&out);

  assert(near(GetImageColor(out, 10, 20), GREEN) && "clear pixels filled");
  assert(near(GetImageColor(out, 30, 20), RED));
  assert(near(GetImageColor(out, 38, 1), GREEN) && "top corner not cut");
  assert(near(GetImageColor(out, 38, 38), RED) && "square corner cut");
  assert(near(GetImageColor(out, 42, 20), pure_blue) && "border");
  assert(near(GetImageColor(out, 60, 20), GREEN) && "border filled its box");
  assert(near(GetImageColor(out, 100, 20), pure_blue) && "overlay lost");
  UnloadImage(out);
  UnloadRenderTexture(target);
  UnloadTexture(texture);
}

int main(void) {
#ifdef __linux__
  if (getenv("DISPLAY") == NULL && getenv("WAYLAND_DISPLAY") == NULL) {
    puts("no display, skipped");
    return SKIPPED;
  }
#endif
  SetTraceLogLevel(LOG_WARNING);
  CC_SetWindowFlags(FLAG_WINDOW_HIDDEN);
  for (int session = 0; session < 3; ++session) {
    CC_Init();
    CC_RequestFrames(60); /* or a slow frame leaves it waiting for input */
    frame();
    frame();
    own_fonts();
    rounded();
    CC_Shutdown();
  }
  return 0;
}
