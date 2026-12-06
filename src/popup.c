/* popup.c: Popup scope and the Dropdown built on it. */

#include "internal.h"

/* The one open popup, by id hash, 0 when none is open. armed turns true
 * once the pointer is seen not pressed this frame, so the press that
 * opened the popup does not close it again. */
static uint32_t cc__popup_open_id = 0;
static bool cc__popup_armed = false;
static int cc__popup_highlight = 0;
static CC_Vector2 cc__popup_last_pointer = {0};

void cc__popup_reset(void) {
  cc__popup_open_id = 0;
  cc__popup_armed = false;
  cc__popup_highlight = 0;
}

static uint32_t cc__popup_hash(CC_String id) { return CC_SID(id).id; }

static void cc__popup_open_hash(uint32_t hash) {
  cc__popup_open_id = hash;
  cc__popup_armed = false;
}

void CC_PopupOpen(const char *id) {
  if (id != NULL)
    cc__popup_open_hash(cc__popup_hash(CC_StrIntern(id)));
}

void CC_PopupClose(void) { cc__popup_open_id = 0; }

bool CC_PopupIsOpen(const char *id) {
  return id != NULL && cc__popup_open_id != 0 &&
         cc__popup_open_id == cc__popup_hash(CC_StrIntern(id));
}

void CC_PopupToggle(const char *id) {
  if (CC_PopupIsOpen(id))
    CC_PopupClose();
  else
    CC_PopupOpen(id);
}

bool cc__popup_key(CC_Key key) {
  if (key != CC_KEY_ESCAPE || cc__popup_open_id == 0)
    return false;
  CC_PopupClose();
  return true;
}

int cc__dropdown_highlight(void) { return cc__popup_highlight; }

static int cc__clamp(int v, int lo, int hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

bool cc__dropdown_key(CC_Key key, int count, int *selected) {
  if (count <= 0 || selected == NULL)
    return false;
  int h = cc__popup_highlight;
  switch (key) {
  case CC_KEY_UP:
    h--;
    break;
  case CC_KEY_DOWN:
    h++;
    break;
  case CC_KEY_HOME:
    h = 0;
    break;
  case CC_KEY_END:
    h = count - 1;
    break;
  case CC_KEY_ENTER:
    *selected = cc__clamp(h, 0, count - 1);
    CC_PopupClose();
    return true;
  default:
    break;
  }
  cc__popup_highlight = cc__clamp(h, 0, count - 1);
  return false;
}

CC_Scope CC_OpenPopup(CC_String id, CC_ElementDeclaration decl) {
  uint32_t hash = cc__popup_hash(id);
  if (cc__popup_open_id == 0 || cc__popup_open_id != hash)
    return (CC_Scope){0};
  if (CC_KeyPressed(CC_KEY_ESCAPE))
    cc__popup_key(CC_KEY_ESCAPE);
  bool pressed =
      Clay_GetPointerState().state == CLAY_POINTER_DATA_PRESSED_THIS_FRAME;
  if (!pressed)
    cc__popup_armed = true;
  else if (cc__popup_armed && !CC_PointerOver(CC_SID(id)))
    CC_PopupClose();
  if (cc__popup_open_id != hash)
    return (CC_Scope){0};

  if (decl.floating.attachTo == CLAY_ATTACH_TO_NONE) {
    decl.floating.attachTo = CLAY_ATTACH_TO_PARENT;
    decl.floating.attachPoints =
        (Clay_FloatingAttachPoints){.element = CLAY_ATTACH_POINT_LEFT_TOP,
                                    .parent = CLAY_ATTACH_POINT_LEFT_BOTTOM};
  }
  if (decl.floating.zIndex == 0)
    decl.floating.zIndex = 100;
  decl.layout.layoutDirection = CLAY_TOP_TO_BOTTOM;
  cc__open_element_with_id(id);
  Clay__ConfigureOpenElement(decl);
  cc__push_parent(false, &decl);
  return (CC_Scope){.active = 1};
}

static CC_Color cc__or(CC_Color c, CC_Color fallback) {
  return c.a == 0 ? fallback : c;
}

bool CC_Dropdown(const char *id, const char *const *labels, int count,
                 int *selected, CC_DropdownOpts opts) {
  if (id == NULL || labels == NULL || count <= 0 || selected == NULL)
    return false;
  CC_String name = CC_StrIntern(id);
  const char *popup = CC_IdF("%s.popup", id);
  Clay_PointerData pointer = Clay_GetPointerState();
  bool pressed = pointer.state == CLAY_POINTER_DATA_PRESSED_THIS_FRAME;

  if (pressed && CC_PointerOver(CC_SID(name))) {
    if (CC_PopupIsOpen(popup)) {
      CC_PopupClose();
    } else {
      CC_PopupOpen(popup);
      cc__popup_highlight = cc__clamp(*selected, 0, count - 1);
    }
  }

  CC_Color text = cc__or(opts.textColor, cc__font_global_color);
  CC_Color hl = text;
  hl.a *= 0.15f;
  hl = cc__or(opts.highlightColor, hl);
  CC_Color hl_text = cc__or(opts.highlightTextColor, text);
  CC_TextElementConfig cfg = {
      .fontId =
          opts.fontId
              ? opts.fontId
              : (uint16_t)(cc__font_global_id > 0 ? cc__font_global_id : 0),
      .fontSize =
          opts.fontSize ? opts.fontSize : (uint16_t)CC_GetGlobalFontSize(),
      .textColor = text};
  uint16_t pad = opts.padding ? opts.padding : 10;
  float radius = opts.cornerRadius > 0.0f ? opts.cornerRadius : 6.0f;
  CC_SizingAxis height = cc__axis_or(opts.sizing.height, Fixed(32));
  const char *current =
      (*selected >= 0 && *selected < count && labels[*selected] != NULL)
          ? labels[*selected]
          : "";
  CC_ElementData trigger = CC_GetElementData(CC_SID(name));
  float min_width = trigger.found ? trigger.boundingBox.width : 0.0f;

  /* Hover moves the highlight only when the pointer moved, so a resting
   * pointer does not undo the arrow keys. */
  bool moved = pointer.position.x != cc__popup_last_pointer.x ||
               pointer.position.y != cc__popup_last_pointer.y;
  cc__popup_last_pointer = pointer.position;

  bool picked = false;
  CC_Scope row =
      CC_OpenElement(name, CC_LEFT_TO_RIGHT,
                     (CC_ElementDeclaration){
                         .layout = {.sizing = {opts.sizing.width, height},
                                    .padding = {pad, pad, 0, 0},
                                    .childAlignment = {.y = CC_ALIGN_Y_CENTER}},
                         .backgroundColor = opts.color,
                         .cornerRadius = RadiusAll(radius)});
  CC__Text(CC_StrIntern(current), cfg);

  CC_Scope list = CC_OpenPopup(
      CC_StrIntern(popup),
      (CC_ElementDeclaration){
          .layout = {.sizing = {CLAY_SIZING_FIT(min_width, 0), Fit()},
                     .padding = {0, 0, 4, 4}},
          .backgroundColor = cc__or(opts.popupColor, Color(255, 255, 255, 255)),
          .cornerRadius = RadiusAll(radius)});
  if (list.active) {
    static const CC_Key keys[] = {CC_KEY_UP, CC_KEY_DOWN, CC_KEY_HOME,
                                  CC_KEY_END, CC_KEY_ENTER};
    for (size_t k = 0; k < sizeof keys / sizeof keys[0]; ++k) {
      if (CC_KeyPressed(keys[k]) && cc__dropdown_key(keys[k], count, selected))
        picked = true;
    }
    for (int i = 0; i < count; ++i) {
      CC_String option = CC_StrIntern(CC_IdI(id, i));
      bool over = CC_PointerOver(CC_SID(option));
      if (over && moved)
        cc__popup_highlight = i;
      if (over && pressed && !picked) {
        *selected = i;
        CC_PopupClose();
        picked = true;
      }
      bool lit = i == cc__popup_highlight;
      CC_TextElementConfig opt_cfg = cfg;
      opt_cfg.textColor = lit ? hl_text : text;
      CC_Scope opt = CC_OpenElement(
          option, CC_LEFT_TO_RIGHT,
          (CC_ElementDeclaration){
              .layout = {.sizing = {Grow(), height},
                         .padding = {pad, pad, 0, 0},
                         .childAlignment = {.y = CC_ALIGN_Y_CENTER}},
              .backgroundColor = lit ? hl : (CC_Color){0}});
      CC__Text(CC_StrIntern(labels[i] ? labels[i] : ""), opt_cfg);
      CC_CloseScope(&opt);
    }
    CC_CloseScope(&list);
  }
  CC_CloseScope(&row);
  return picked;
}
