/* Raylib backend test. Needs a display and uses a hidden window.
 *
 * Invariants:
 *   1. Drawing text, shutting down, starting again and drawing text is clean.
 *   2. Text with a font id that was never loaded is measured and drawn with
 *      the default font, both just past the font table and far past it.
 *   3. An app that calls Clay_Raylib_Render itself draws with the fonts in
 *      the array it passes.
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
    frame();
    frame();
    own_fonts();
    CC_Shutdown();
  }
  return 0;
}
