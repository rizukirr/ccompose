#include "ccompose.h"
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include "stdint.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"

#define CLAY_RECTANGLE_TO_RAYLIB_RECTANGLE(rectangle)                          \
  (Rectangle) {                                                                \
    .x = rectangle.x, .y = rectangle.y, .width = rectangle.width,              \
    .height = rectangle.height                                                 \
  }
#define CLAY_COLOR_TO_RAYLIB_COLOR(color)                                      \
  (Color) {                                                                    \
    .r = (unsigned char)roundf(color.r), .g = (unsigned char)roundf(color.g),  \
    .b = (unsigned char)roundf(color.b), .a = (unsigned char)roundf(color.a)   \
  }

Camera Raylib_camera;

typedef enum { CUSTOM_LAYOUT_ELEMENT_TYPE_3D_MODEL } CustomLayoutElementType;

typedef struct {
  Model model;
  float scale;
  Vector3 position;
  Matrix rotation;
} CustomLayoutElement_3DModel;

typedef struct {
  CustomLayoutElementType type;
  union {
    CustomLayoutElement_3DModel model;
  } customData;
} CustomLayoutElement;

const char *overlayShaderCode =
    "#version 330\n"
    "\n"
    "in vec2 fragTexCoord;\n"
    "in vec4 fragColor;\n"
    "\n"
    "uniform sampler2D texture0;\n"
    "uniform vec4 overlayColor;\n"
    "\n"
    "out vec4 finalColor;\n"
    "\n"
    "void main()\n"
    "{\n"
    "    vec4 texelColor = texture(texture0, fragTexCoord) * fragColor;\n"
    "\n"
    "    vec3 blendedRGB = mix(texelColor.rgb, overlayColor.rgb, "
    "overlayColor.a);\n"
    "\n"
    "    finalColor = vec4(blendedRGB, texelColor.a);\n"
    "}";

Shader overlayShader;
int colorLoc;
bool overlayEnabled = false;

void InitOverlay() {
  overlayShader = LoadShaderFromMemory(0, overlayShaderCode);
  colorLoc = GetShaderLocation(overlayShader, "overlayColor");
}

void SetColorOverlay(Color color) {
  overlayEnabled = true;
  float colorFloat[4] = {
      (float)color.r / 255.0f,
      (float)color.g / 255.0f,
      (float)color.b / 255.0f,
      (float)color.a / 255.0f,
  };

  SetShaderValue(overlayShader, colorLoc, colorFloat, SHADER_UNIFORM_VEC4);
  BeginShaderMode(overlayShader);
}

void DisableColorOverlay() {
  if (overlayEnabled) {
    EndShaderMode();
    overlayEnabled = false;
  }
}

// Get a ray trace from the screen position (i.e mouse) within a specific
// section of the screen
Ray GetScreenToWorldPointWithZDistance(Vector2 position, Camera camera,
                                       int screenWidth, int screenHeight,
                                       float zDistance) {
  Ray ray = {0};

  // Calculate normalized device coordinates
  // NOTE: y value is negative
  float x = (2.0f * position.x) / (float)screenWidth - 1.0f;
  float y = 1.0f - (2.0f * position.y) / (float)screenHeight;
  float z = 1.0f;

  // Store values in a vector
  Vector3 deviceCoords = {x, y, z};

  // Calculate view matrix from camera look at
  Matrix matView = MatrixLookAt(camera.position, camera.target, camera.up);

  Matrix matProj = MatrixIdentity();

  if (camera.projection == CAMERA_PERSPECTIVE) {
    // Calculate projection matrix from perspective
    matProj = MatrixPerspective(camera.fovy * DEG2RAD,
                                ((double)screenWidth / (double)screenHeight),
                                0.01f, zDistance);
  } else if (camera.projection == CAMERA_ORTHOGRAPHIC) {
    double aspect = (double)screenWidth / (double)screenHeight;
    double top = camera.fovy / 2.0;
    double right = top * aspect;

    // Calculate projection matrix from orthographic
    matProj = MatrixOrtho(-right, right, -top, top, 0.01, 1000.0);
  }

  // Unproject far/near points
  Vector3 nearPoint = Vector3Unproject(
      (Vector3){deviceCoords.x, deviceCoords.y, 0.0f}, matProj, matView);
  Vector3 farPoint = Vector3Unproject(
      (Vector3){deviceCoords.x, deviceCoords.y, 1.0f}, matProj, matView);

  // Calculate normalized direction vector
  Vector3 direction = Vector3Normalize(Vector3Subtract(farPoint, nearPoint));

  ray.position = farPoint;

  // Apply calculated vectors to ray
  ray.direction = direction;

  return ray;
}

// Decode the UTF-8 code point at s (at most len bytes). A malformed or
// truncated sequence yields '?' and consumes one byte, so measuring always
// advances and never reads past the slice.
static inline int cc__utf8_decode(const char *s, int len, int *bytes) {
  const unsigned char *u = (const unsigned char *)s;
  int need = u[0] < 0x80             ? 1
             : (u[0] & 0xE0) == 0xC0 ? 2
             : (u[0] & 0xF0) == 0xE0 ? 3
             : (u[0] & 0xF8) == 0xF0 ? 4
                                     : 0;
  *bytes = 1;
  if (need == 1)
    return u[0];
  if (need == 0 || need > len)
    return '?';
  int cp = u[0] & (0x7F >> need);
  for (int k = 1; k < need; k++) {
    if ((u[k] & 0xC0) != 0x80)
      return '?';
    cp = (cp << 6) | (u[k] & 0x3F);
  }
  *bytes = need;
  return cp;
}

/* The font loaded as id, or raylib's default font when there is none. The
 * count only describes ccompose's own table. An app that calls
 * Clay_Raylib_Render itself passes its own array and vouches for its ids. */
static inline Font cc__font_or_default(const Font *fonts, int id) {
  if ((fonts != cc__fonts || id < cc__font_count) && fonts[id].glyphs)
    return fonts[id];
  return GetFontDefault();
}

static inline Clay_Dimensions Raylib_MeasureText(Clay_StringSlice text,
                                                 Clay_TextElementConfig *config,
                                                 void *userData) {
  // Measure string size for Font
  Clay_Dimensions textSize = {0};

  float maxTextWidth = 0.0f;
  float lineTextWidth = 0;
  int maxLineCharCount = 0;
  int lineCharCount = 0;

  float textHeight = config->fontSize;
  Font *fonts = (Font *)userData;
  Font fontToUse = cc__font_or_default(fonts, config->fontId);

  float scaleFactor = config->fontSize / (float)fontToUse.baseSize;

  for (int i = 0; i < text.length; lineCharCount++) {
    if (text.chars[i] == '\n') {
      maxTextWidth = fmax(maxTextWidth, lineTextWidth);
      maxLineCharCount = CLAY__MAX(maxLineCharCount, lineCharCount);
      lineTextWidth = 0;
      lineCharCount = 0;
      ++i;
      continue;
    }
    // Decode one UTF-8 code point. Indexing glyphs by byte - 32 read before
    // the array for any byte above 0x7F (char is signed), so non-ASCII text
    // measured with whatever memory lay there.
    int bytes = 1;
    int codepoint = cc__utf8_decode(text.chars + i, text.length - i, &bytes);
    i += bytes;
    int index = GetGlyphIndex(fontToUse, codepoint);
    if (fontToUse.glyphs[index].advanceX != 0)
      lineTextWidth += fontToUse.glyphs[index].advanceX;
    else
      lineTextWidth +=
          (fontToUse.recs[index].width + fontToUse.glyphs[index].offsetX);
  }

  maxTextWidth = fmax(maxTextWidth, lineTextWidth);
  maxLineCharCount = CLAY__MAX(maxLineCharCount, lineCharCount);

  textSize.width =
      maxTextWidth * scaleFactor + (lineCharCount * config->letterSpacing);
  textSize.height = textHeight;

  return textSize;
}

void Clay_Raylib_Initialize(int width, int height, const char *title,
                            unsigned int flags) {
  SetConfigFlags(flags);
  InitWindow(width, height, title);
  /* InitWindow can return without a window. Drawing then loops or crashes. */
  if (!IsWindowReady()) {
    fprintf(stderr, "ccompose: could not open a window, is there a display?\n");
    exit(EXIT_FAILURE);
  }
  InitOverlay();
  //    EnableEventWaiting();
}

// A MALLOC'd buffer, that we keep modifying inorder to save from so many Malloc
// and Free Calls. Call Clay_Raylib_Close() to free
static char *temp_render_buffer = NULL;
static int temp_render_buffer_len = 0;

/* --- CC_ImageRef shape (ccompose divergence from upstream Clay) ---
 *
 * ccompose's Image() macro wraps the raw Texture2D pointer in a small
 * struct so it can carry a scale mode (FILL / FIT / CROP) alongside the
 * texture. The renderer dereferences imageData as CC_ImageRef* instead
 * of Texture2D*. When this file is #included from src/ccompose.c, the
 * type already exists from ccompose.h — the guards avoid redefinition.
 * When the renderer is built standalone by upstream consumers, these
 * definitions provide the type locally. */
#ifndef CC_IMAGE_REF_DEFINED_
#define CC_IMAGE_REF_DEFINED_ 1
typedef enum {
  CC_IMAGE_FILL = 0,
  CC_IMAGE_FIT,
  CC_IMAGE_CROP,
} CC_ImageScale;
#endif

#ifndef CC_IMAGE_REF_STRUCT_DEFINED_
#define CC_IMAGE_REF_STRUCT_DEFINED_ 1
typedef struct {
  Texture2D *texture;
  CC_ImageScale scale;
} CC_ImageRef;
#endif

// Call after closing the window to clean up the render buffer
void Clay_Raylib_Close() {
  if (temp_render_buffer)
    free(temp_render_buffer);
  temp_render_buffer = NULL;
  temp_render_buffer_len = 0;
  UnloadShader(overlayShader);

  CloseWindow();
}

/* ccompose draw-slot forward decl - must match CC_DrawSlot in ccompose.h */
#define CC_DRAW_SLOT_TAG (-1)
typedef struct {
  int _tag;
  void (*fn)(Clay_BoundingBox bb, void *user);
  void *user;
} CC_DrawSlotFwd;

/* Paints a Shadow() slot behind its element. The blur is faked with
 * stacked rounded rectangles so it needs no shader. Each layer's alpha
 * is chosen so the fully overlapped middle composites to the requested
 * alpha. No scissor: the shadow is meant to reach outside the box.
 * vibekit: Clay culls fully off-screen elements, so their shadow is not
 * drawn even when it would reach on screen. Emit the shadow as its own
 * floating root if that ever shows. */
#define CC_SHADOW_LAYERS 8
static void cc__paint_shadow(Clay_BoundingBox bb, float radius,
                             const CC_ShadowSlot *slot) {
  radius = cc__clamp_corners((Clay_CornerRadius){radius, radius, radius, radius},
                             bb.width, bb.height)
               .topLeft;
  CC_ShadowOpts s = slot->opts;
  Rectangle base = {bb.x + s.offset.x - s.spread, bb.y + s.offset.y - s.spread,
                    bb.width + 2 * s.spread, bb.height + 2 * s.spread};
  float base_radius = radius + s.spread > 0 ? radius + s.spread : 0;
  int layers = s.blur > 0 ? CC_SHADOW_LAYERS : 1;
  float a = s.color.a / 255.0f;
  float layer_a = layers == 1 ? a : 1.0f - powf(1.0f - a, 1.0f / layers);
  Color c = {(unsigned char)s.color.r, (unsigned char)s.color.g,
             (unsigned char)s.color.b, (unsigned char)(layer_a * 255.0f + 0.5f)};
  for (int i = layers; i >= 1; --i) {
    float grow = layers == 1 ? 0 : s.blur * i / layers;
    Rectangle r = {base.x - grow, base.y - grow, base.width + 2 * grow,
                   base.height + 2 * grow};
    if (r.width <= 0 || r.height <= 0)
      continue;
    float shorter = r.width < r.height ? r.width : r.height;
    float rad = base_radius > 0 ? base_radius + grow : 0;
    if (rad > 0)
      DrawRectangleRounded(r, rad * 2 / shorter, 8, c);
    else
      DrawRectangleRec(r, c);
  }
}

static bool cc__is_ccompose_draw_slot(const Clay_RenderCommand *renderCommand,
                                      CC_DrawSlotFwd **out_slot) {
  if (!renderCommand ||
      renderCommand->commandType != CLAY_RENDER_COMMAND_TYPE_CUSTOM) {
    return false;
  }

  Clay_CustomRenderData *config = (Clay_CustomRenderData *)&renderCommand->renderData.custom;
  CustomLayoutElement *data = (CustomLayoutElement *)config->customData;
  if (!data) {
    return false;
  }

  CC_DrawSlotFwd *slot = (CC_DrawSlotFwd *)data;
  if (slot->_tag != CC_DRAW_SLOT_TAG) {
    return false;
  }

  if (out_slot) {
    *out_slot = slot;
  }
  return true;
}

static bool cc__next_command_is_same_id_background(
    const Clay_RenderCommandArray *renderCommands, int current_index) {
  int next_index = current_index + 1;
  if (!renderCommands || next_index >= renderCommands->length) {
    return false;
  }

  Clay_RenderCommand *current =
      Clay_RenderCommandArray_Get((Clay_RenderCommandArray *)renderCommands,
                                  current_index);
  Clay_RenderCommand *next =
      Clay_RenderCommandArray_Get((Clay_RenderCommandArray *)renderCommands,
                                  next_index);

  if (!current || !next) {
    return false;
  }

  return next->commandType == CLAY_RENDER_COMMAND_TYPE_RECTANGLE &&
         next->id == current->id;
}

// Clip regions nest (a clipped cell inside a scroll container), but raylib's
// scissor is a single rectangle: EndScissorMode() turns clipping off, so after
// an inner region ended everything else in the outer one drew unclipped. Keep
// a stack, clip each region to the one around it, and restore the outer region
// when an inner one ends.
#define CC_SCISSOR_STACK_MAX 32
static Rectangle cc__scissor_stack[CC_SCISSOR_STACK_MAX];
static int cc__scissor_depth = 0;

static void cc__scissor_apply(Rectangle r) {
  BeginScissorMode((int)roundf(r.x), (int)roundf(r.y), (int)roundf(r.width),
                   (int)roundf(r.height));
}

static void cc__scissor_push(Rectangle r) {
  if (cc__scissor_depth > 0) {
    Rectangle o = cc__scissor_stack[cc__scissor_depth - 1];
    float x0 = fmaxf(r.x, o.x), y0 = fmaxf(r.y, o.y);
    float x1 = fminf(r.x + r.width, o.x + o.width);
    float y1 = fminf(r.y + r.height, o.y + o.height);
    r = (Rectangle){x0, y0, fmaxf(0.0f, x1 - x0), fmaxf(0.0f, y1 - y0)};
  }
  if (cc__scissor_depth < CC_SCISSOR_STACK_MAX)
    cc__scissor_stack[cc__scissor_depth] = r;
  cc__scissor_depth++;
  cc__scissor_apply(r);
}

static void cc__scissor_pop(void) {
  if (cc__scissor_depth > 0)
    cc__scissor_depth--;
  if (cc__scissor_depth > 0) {
    int top = cc__scissor_depth < CC_SCISSOR_STACK_MAX ? cc__scissor_depth - 1
                                                       : CC_SCISSOR_STACK_MAX - 1;
    cc__scissor_apply(cc__scissor_stack[top]);
  } else {
    EndScissorMode();
  }
}

// Rounded borders and images are plain triangles with no shader or render
// texture of their own, so they join raylib's batch with everything around
// them and any active shader, such as the color overlay, applies to them.

#define CC__ARC_SEGMENTS_MAX 32
#define CC__CONTOUR_POINTS_MAX (4 * (CC__ARC_SEGMENTS_MAX + 1))

// Segments that keep a quarter circle within 0.1px of the true arc.
static int cc__arc_segments(float radius) {
  if (radius <= 0.1f)
    return 1;
  int n = (int)ceilf(0.7853982f / acosf(1.0f - 0.1f / radius));
  return n > CC__ARC_SEGMENTS_MAX ? CC__ARC_SEGMENTS_MAX : (n < 1 ? 1 : n);
}

// The outline of bb moved out by offset pixels, or in when it is negative, as
// 4 * (segments + 1) points counter-clockwise on screen from the top left. A
// corner whose radius is used up becomes a sharp one.
static void cc__contour(Clay_BoundingBox bb, Clay_CornerRadius r, float offset,
                        int segments, Vector2 *out) {
  const float rad[4] = {r.topLeft, r.bottomLeft, r.bottomRight, r.topRight};
  float half = fminf(bb.width, bb.height) * 0.5f;
  for (int k = 0; k < 4; k++) {
    float arc = fmaxf(rad[k] + offset, 0.0f);
    float inset = fminf(arc - offset, half);
    float cx = k < 2 ? bb.x + inset : bb.x + bb.width - inset;
    float cy = k == 0 || k == 3 ? bb.y + inset : bb.y + bb.height - inset;
    for (int i = 0; i <= segments; i++) {
      float a = (270.0f - 90.0f * k - 90.0f * i / segments) * DEG2RAD;
      *out++ = (Vector2){cx + arc * cosf(a), cy + arc * sinf(a)};
    }
  }
}

// Draws a rounded border with one uniform width, its edges faded over one
// pixel. Returns false when the widths differ, so the caller falls back.
static bool cc__draw_rounded_border(Clay_BoundingBox bb,
                                    const Clay_BorderRenderData *b) {
  float w = b->width.left;
  if (w <= 0 || b->width.right != w || b->width.top != w ||
      b->width.bottom != w)
    return false;
  Clay_CornerRadius r = b->cornerRadius;
  int segments = cc__arc_segments(fmaxf(fmaxf(r.topLeft, r.topRight),
                                        fmaxf(r.bottomLeft, r.bottomRight)));
  int points = 4 * (segments + 1);
  Vector2 ring[4][CC__CONTOUR_POINTS_MAX];
  const float offset[4] = {0.5f, -0.5f, 0.5f - w, -0.5f - w};
  for (int i = 0; i < 4; i++)
    cc__contour(bb, r, offset[i], segments, ring[i]);

  Color c = CLAY_COLOR_TO_RAYLIB_COLOR(b->color);
  const unsigned char alpha[4] = {0, c.a, c.a, 0};
  Texture2D tex = GetShapesTexture();
  Rectangle src = GetShapesTextureRectangle();
  rlCheckRenderBatchLimit(3 * 4 * points);
  rlSetTexture(tex.id);
  rlBegin(RL_QUADS);
  rlNormal3f(0.0f, 0.0f, 1.0f);
  rlTexCoord2f((src.x + src.width * 0.5f) / tex.width,
               (src.y + src.height * 0.5f) / tex.height);
  for (int band = 0; band < 3; band++) {
    for (int i = 0; i < points; i++) {
      int next = (i + 1) % points;
      rlColor4ub(c.r, c.g, c.b, alpha[band]);
      rlVertex2f(ring[band][i].x, ring[band][i].y);
      rlVertex2f(ring[band][next].x, ring[band][next].y);
      rlColor4ub(c.r, c.g, c.b, alpha[band + 1]);
      rlVertex2f(ring[band + 1][next].x, ring[band + 1][next].y);
      rlVertex2f(ring[band + 1][i].x, ring[band + 1][i].y);
    }
  }
  rlEnd();
  rlSetTexture(0);
  return true;
}

// Draws src out of tex into dst with each corner cut to its own radius.
#define CC__IMAGE_SEGMENTS 16
static void cc__draw_rounded_image(Texture2D tex, Rectangle src, Rectangle dst,
                                   Clay_CornerRadius r, Color tint) {
  Vector2 pts[2 + 4 * (CC__IMAGE_SEGMENTS + 1)];
  int n = cc__rounded_rect_fan(dst.x, dst.y, dst.width, dst.height, r,
                               CC__IMAGE_SEGMENTS, &pts[0].x);
  // At scales like 1.5 a pixel centre lands exactly between two texels, and
  // rounding would pick a different one in each triangle.
  const float nudge = 1.0f / 256.0f;
  rlCheckRenderBatchLimit(2 * n);
  rlSetTexture(tex.id);
  rlBegin(RL_QUADS);
  rlColor4ub(tint.r, tint.g, tint.b, tint.a);
  rlNormal3f(0.0f, 0.0f, 1.0f);
  for (int i = 1; i < n - 1; i += 2) {
    const int quad[4] = {0, i, i + 1, i + 2 < n ? i + 2 : i + 1};
    for (int k = 0; k < 4; k++) {
      Vector2 p = pts[quad[k]];
      float u = src.x + (p.x - dst.x) / dst.width * src.width;
      float v = src.y + (p.y - dst.y) / dst.height * src.height;
      rlTexCoord2f((u + nudge) / tex.width, (v + nudge) / tex.height);
      rlVertex2f(p.x, p.y);
    }
  }
  rlEnd();
  rlSetTexture(0);
}

// Fills a box with each corner's own radius. Equal corners keep raylib's
// rounded rectangle, different ones draw one convex triangle fan, so a
// translucent fill has no darker seams.
#define CC__FILL_SEGMENTS 8
static void cc__fill_rect(Clay_BoundingBox bb, Clay_CornerRadius r, Color c) {
  r = cc__clamp_corners(r, bb.width, bb.height);
  if (r.topLeft == r.topRight && r.topLeft == r.bottomLeft &&
      r.topLeft == r.bottomRight) {
    if (r.topLeft > 0) {
      float shorter = bb.width < bb.height ? bb.width : bb.height;
      DrawRectangleRounded((Rectangle){bb.x, bb.y, bb.width, bb.height},
                           r.topLeft * 2 / shorter, 8, c);
    } else {
      DrawRectangle(bb.x, bb.y, bb.width, bb.height, c);
    }
    return;
  }
  Vector2 pts[2 + 4 * (CC__FILL_SEGMENTS + 1)];
  int n = cc__rounded_rect_fan(bb.x, bb.y, bb.width, bb.height, r,
                               CC__FILL_SEGMENTS, &pts[0].x);
  DrawTriangleFan(pts, n, c);
}

void Clay_Raylib_Render(Clay_RenderCommandArray renderCommands, Font *fonts) {
  cc__scissor_depth = 0;

  int skip_index = -1;
  for (int j = 0; j < renderCommands.length; j++) {
    if (j == skip_index) {
      continue;
    }

    Clay_RenderCommand *renderCommand =
        Clay_RenderCommandArray_Get(&renderCommands, j);
    Clay_BoundingBox boundingBox = {
        renderCommand->boundingBox.x, renderCommand->boundingBox.y,
        renderCommand->boundingBox.width, renderCommand->boundingBox.height};
    switch (renderCommand->commandType) {
    case CLAY_RENDER_COMMAND_TYPE_TEXT: {
      Clay_TextRenderData *textData = &renderCommand->renderData.text;
      Font fontToUse = cc__font_or_default(fonts, textData->fontId);

      int strlen = textData->stringContents.length + 1;

      if (strlen > temp_render_buffer_len) {
        // Grow the temp buffer if we need a larger string
        if (temp_render_buffer)
          free(temp_render_buffer);
        temp_render_buffer = (char *)malloc(strlen);
        temp_render_buffer_len = strlen;
      }

      // Raylib uses standard C strings so isn't compatible with cheap slices,
      // we need to clone the string to append null terminator
      memcpy(temp_render_buffer, textData->stringContents.chars,
             textData->stringContents.length);
      temp_render_buffer[textData->stringContents.length] = '\0';
      DrawTextEx(fontToUse, temp_render_buffer,
                 (Vector2){boundingBox.x, boundingBox.y},
                 (float)textData->fontSize, (float)textData->letterSpacing,
                 CLAY_COLOR_TO_RAYLIB_COLOR(textData->textColor));

      break;
    }
    case CLAY_RENDER_COMMAND_TYPE_IMAGE: {
      Clay_ImageRenderData *imgData = &renderCommand->renderData.image;
      CC_ImageRef *ref = (CC_ImageRef *)imgData->imageData;
      /* Clay emits IMAGE before CUSTOM, so paint a Shadow() on the same
       * element now to keep it behind the image. */
      if (j + 1 < renderCommands.length) {
        Clay_RenderCommand *next = Clay_RenderCommandArray_Get(&renderCommands, j + 1);
        if (next->id == renderCommand->id &&
            next->commandType == CLAY_RENDER_COMMAND_TYPE_CUSTOM &&
            next->renderData.custom.customData &&
            ((CC_ShadowSlot *)next->renderData.custom.customData)->_tag ==
                CC_SHADOW_TAG) {
          cc__paint_shadow(next->boundingBox,
                           next->renderData.custom.cornerRadius.topLeft,
                           (const CC_ShadowSlot *)next->renderData.custom.customData);
          skip_index = j + 1;
        }
      }
      if (!ref || !ref->texture)
        break;
      Texture2D imageTexture = *ref->texture;
      Clay_Color tintColor = imgData->backgroundColor;
      if (tintColor.r == 0 && tintColor.g == 0 && tintColor.b == 0 &&
          tintColor.a == 0) {
        tintColor = (Clay_Color){255, 255, 255, 255};
      }

      /* Compute src/dst rectangles per scale mode. */
      float texW = (float)imageTexture.width;
      float texH = (float)imageTexture.height;
      float boxW = boundingBox.width;
      float boxH = boundingBox.height;
      Rectangle srcRect = {0, 0, texW, texH};
      Rectangle dstRect = {boundingBox.x, boundingBox.y, boxW, boxH};
      if (texW > 0 && texH > 0 && boxW > 0 && boxH > 0) {
        float texAspect = texW / texH;
        float boxAspect = boxW / boxH;
        switch (ref->scale) {
        case CC_IMAGE_FIT: {
          if (texAspect > boxAspect) {
            /* Image wider than box → fit width, letterbox top/bottom. */
            float newH = boxW / texAspect;
            dstRect =
                (Rectangle){boundingBox.x, boundingBox.y + (boxH - newH) * 0.5f,
                            boxW, newH};
          } else {
            /* Image taller than box → fit height, pillarbox sides. */
            float newW = boxH * texAspect;
            dstRect = (Rectangle){boundingBox.x + (boxW - newW) * 0.5f,
                                  boundingBox.y, newW, boxH};
          }
          break;
        }
        case CC_IMAGE_CROP: {
          if (texAspect > boxAspect) {
            /* Image wider than box → crop sides. */
            float effW = texH * boxAspect;
            srcRect = (Rectangle){(texW - effW) * 0.5f, 0, effW, texH};
          } else {
            /* Image taller than box → crop top/bottom. */
            float effH = texW / boxAspect;
            srcRect = (Rectangle){0, (texH - effH) * 0.5f, texW, effH};
          }
          break;
        }
        case CC_IMAGE_FILL:
        default:
          break;
        }
      }

      Color tint = CLAY_COLOR_TO_RAYLIB_COLOR(tintColor);
      Clay_CornerRadius r = cc__clamp_corners(imgData->cornerRadius,
                                              dstRect.width, dstRect.height);
      if (r.topLeft > 0 || r.topRight > 0 || r.bottomLeft > 0 ||
          r.bottomRight > 0)
        cc__draw_rounded_image(imageTexture, srcRect, dstRect, r, tint);
      else
        DrawTexturePro(imageTexture, srcRect, dstRect, (Vector2){0}, 0, tint);
      break;
    }
    case CLAY_RENDER_COMMAND_TYPE_SCISSOR_START: {
      cc__scissor_push((Rectangle){boundingBox.x, boundingBox.y,
                                   boundingBox.width, boundingBox.height});
      break;
    }
    case CLAY_RENDER_COMMAND_TYPE_SCISSOR_END: {
      cc__scissor_pop();
      break;
    }
    case CLAY_RENDER_COMMAND_TYPE_OVERLAY_COLOR_START: {
      SetColorOverlay(CLAY_COLOR_TO_RAYLIB_COLOR(
          renderCommand->renderData.overlayColor.color));
      break;
    }
    case CLAY_RENDER_COMMAND_TYPE_OVERLAY_COLOR_END: {
      DisableColorOverlay();
      break;
    }
    case CLAY_RENDER_COMMAND_TYPE_RECTANGLE: {
      Clay_RectangleRenderData *config = &renderCommand->renderData.rectangle;
      cc__fill_rect(boundingBox, config->cornerRadius,
                    CLAY_COLOR_TO_RAYLIB_COLOR(config->backgroundColor));
      break;
    }
    case CLAY_RENDER_COMMAND_TYPE_BORDER: {
      Clay_BorderRenderData border = renderCommand->renderData.border;
      border.cornerRadius = cc__clamp_corners(border.cornerRadius,
                                              boundingBox.width,
                                              boundingBox.height);
      Clay_BorderRenderData *config = &border;
      bool rounded = config->cornerRadius.topLeft > 0 ||
                     config->cornerRadius.topRight > 0 ||
                     config->cornerRadius.bottomLeft > 0 ||
                     config->cornerRadius.bottomRight > 0;
      if (rounded && cc__draw_rounded_border(boundingBox, config))
        break;
      // Left border
      if (config->width.left > 0) {
        DrawRectangleV(
            (Vector2){boundingBox.x,
                      boundingBox.y + config->cornerRadius.topLeft},
            (Vector2){config->width.left, boundingBox.height -
                                              config->cornerRadius.topLeft -
                                              config->cornerRadius.bottomLeft},
            CLAY_COLOR_TO_RAYLIB_COLOR(config->color));
      }
      // Right border
      if (config->width.right > 0) {
        DrawRectangleV(
            (Vector2){boundingBox.x + boundingBox.width - config->width.right,
                      boundingBox.y + config->cornerRadius.topRight},
            (Vector2){config->width.right,
                      boundingBox.height - config->cornerRadius.topRight -
                          config->cornerRadius.bottomRight},
            CLAY_COLOR_TO_RAYLIB_COLOR(config->color));
      }
      // Top border
      if (config->width.top > 0) {
        DrawRectangleV((Vector2){boundingBox.x + config->cornerRadius.topLeft,
                                 boundingBox.y},
                       (Vector2){boundingBox.width -
                                     config->cornerRadius.topLeft -
                                     config->cornerRadius.topRight,
                                 (int)config->width.top},
                       CLAY_COLOR_TO_RAYLIB_COLOR(config->color));
      }
      // Bottom border
      if (config->width.bottom > 0) {
        DrawRectangleV(
            (Vector2){boundingBox.x + config->cornerRadius.bottomLeft,
                      boundingBox.y + boundingBox.height -
                          config->width.bottom},
            (Vector2){boundingBox.width - config->cornerRadius.bottomLeft -
                          config->cornerRadius.bottomRight,
                      (int)config->width.bottom},
            CLAY_COLOR_TO_RAYLIB_COLOR(config->color));
      }
      if (config->cornerRadius.topLeft > 0) {
        DrawRing(
            (Vector2){roundf(boundingBox.x + config->cornerRadius.topLeft),
                      roundf(boundingBox.y + config->cornerRadius.topLeft)},
            roundf(config->cornerRadius.topLeft - config->width.top),
            config->cornerRadius.topLeft, 180, 270, 10,
            CLAY_COLOR_TO_RAYLIB_COLOR(config->color));
      }
      if (config->cornerRadius.topRight > 0) {
        DrawRing(
            (Vector2){roundf(boundingBox.x + boundingBox.width -
                             config->cornerRadius.topRight),
                      roundf(boundingBox.y + config->cornerRadius.topRight)},
            roundf(config->cornerRadius.topRight - config->width.top),
            config->cornerRadius.topRight, 270, 360, 10,
            CLAY_COLOR_TO_RAYLIB_COLOR(config->color));
      }
      if (config->cornerRadius.bottomLeft > 0) {
        DrawRing(
            (Vector2){roundf(boundingBox.x + config->cornerRadius.bottomLeft),
                      roundf(boundingBox.y + boundingBox.height -
                             config->cornerRadius.bottomLeft)},
            roundf(config->cornerRadius.bottomLeft - config->width.bottom),
            config->cornerRadius.bottomLeft, 90, 180, 10,
            CLAY_COLOR_TO_RAYLIB_COLOR(config->color));
      }
      if (config->cornerRadius.bottomRight > 0) {
        DrawRing(
            (Vector2){roundf(boundingBox.x + boundingBox.width -
                             config->cornerRadius.bottomRight),
                      roundf(boundingBox.y + boundingBox.height -
                             config->cornerRadius.bottomRight)},
            roundf(config->cornerRadius.bottomRight - config->width.bottom),
            config->cornerRadius.bottomRight, 0.1, 90, 10,
            CLAY_COLOR_TO_RAYLIB_COLOR(config->color));
      }
      break;
    }
    case CLAY_RENDER_COMMAND_TYPE_CUSTOM: {
      Clay_CustomRenderData *config = &renderCommand->renderData.custom;
      CustomLayoutElement *data = (CustomLayoutElement *)config->customData;
      if (!data)
        continue;

      if (((CC_ShadowSlot *)data)->_tag == CC_SHADOW_TAG) {
        cc__paint_shadow(renderCommand->boundingBox,
                         config->cornerRadius.topLeft,
                         (const CC_ShadowSlot *)data);
        break;
      }

      CC_DrawSlotFwd *slot = NULL;
      if (cc__is_ccompose_draw_slot(renderCommand, &slot)) {
        if (cc__next_command_is_same_id_background(&renderCommands, j)) {
          Clay_RenderCommand *bg = Clay_RenderCommandArray_Get(&renderCommands, j + 1);
          if (bg) {
            Clay_RectangleRenderData *bg_cfg = &bg->renderData.rectangle;
            Clay_BoundingBox bg_bb = bg->boundingBox;
            cc__fill_rect(bg_bb, bg_cfg->cornerRadius,
                          CLAY_COLOR_TO_RAYLIB_COLOR(bg_cfg->backgroundColor));
            skip_index = j + 1;
          }
        }

        Clay_BoundingBox bb = renderCommand->boundingBox;
        cc__scissor_push((Rectangle){bb.x, bb.y, bb.width, bb.height});
        if (slot->fn)
          slot->fn(bb, slot->user);
        cc__scissor_pop();
        break;
      }

      CustomLayoutElement *customElement = (CustomLayoutElement *)data;

      switch (customElement->type) {
      case CUSTOM_LAYOUT_ELEMENT_TYPE_3D_MODEL: {
        Clay_BoundingBox rootBox = renderCommands.internalArray[0].boundingBox;
        float scaleValue = CLAY__MIN(CLAY__MIN(1, 768 / rootBox.height) *
                                         CLAY__MAX(1, rootBox.width / 1024),
                                     1.5f);
        Ray positionRay = GetScreenToWorldPointWithZDistance(
            (Vector2){renderCommand->boundingBox.x +
                          renderCommand->boundingBox.width / 2,
                      renderCommand->boundingBox.y +
                          (renderCommand->boundingBox.height / 2) + 20},
            Raylib_camera, (int)roundf(rootBox.width),
            (int)roundf(rootBox.height), 140);
        BeginMode3D(Raylib_camera);
        DrawModel(customElement->customData.model.model, positionRay.position,
                  customElement->customData.model.scale * scaleValue,
                  WHITE); // Draw 3d model with texture
        EndMode3D();
        break;
      }
      default:
        break;
      }
      break;
    }
    default: {
      printf("Error: unhandled render command.");
      exit(1);
    }
    }
  }
}
