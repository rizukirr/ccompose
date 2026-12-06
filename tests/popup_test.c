/* Headless test - Popup and Dropdown.
 *
 * Invariants:
 *   1. An open popup emits its rectangle above zIndex 0, a closed one
 *      emits nothing.
 *   2. A popup survives the press that opened it and a press inside it,
 *      and closes on a later press outside it and on Escape.
 *   3. A press on the dropdown trigger shows the options, a press on
 *      option 2 sets selected to 2, returns true and closes the list. A
 *      press on the trigger while open closes it.
 *   4. Up, Down, Home and End move a clamped highlight that starts at the
 *      selection, and Enter picks it.
 *   5. Custom colours from the options struct reach the render commands.
 * */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>

#include "../src/internal.h"

static const CC_Color MENU = {10, 20, 30, 255};
static const CC_Color TRIGGER = {200, 10, 10, 255};
static const CC_Color LIST = {10, 200, 10, 255};
static const CC_Color HIGHLIGHT = {10, 10, 200, 255};
static const CC_Color HL_TEXT = {250, 250, 0, 255};

static const char *const LABELS[] = {"Alpha", "Beta", "Gamma", "Delta"};

static bool saw_error = false;

static void err_handler(CC_ErrorData err) {
  saw_error = true;
  fprintf(stderr, "clay error: %.*s\n", (int)err.errorText.length,
          err.errorText.chars);
}

/* "Anchor" is 100x30 at the top left, "Menu" a 80x60 popup below it. */
static CC_RenderCommandArray popup_frame(bool open_now) {
  CC_Begin();
  if (open_now)
    CC_PopupOpen("Menu");
  Row("Root", .layout = {.sizing = {Grow(), Grow()}}) {
    Row("Anchor", .layout = {.sizing = {Fixed(100), Fixed(30)}}) {
      Popup("Menu", .layout = {.sizing = {Fixed(80), Fixed(60)}},
            .backgroundColor = MENU) {}
    }
  }
  return CC_End();
}

static int selected = 0;
static bool picked = false;

static CC_RenderCommandArray dropdown_frame(void) {
  CC_Begin();
  Row("Root", .layout = {.sizing = {Grow(), Grow()}}) {
    picked = Dropdown("Pick", LABELS, 4, &selected, .color = TRIGGER,
                      .popupColor = LIST, .highlightColor = HIGHLIGHT,
                      .highlightTextColor = HL_TEXT);
  }
  return CC_End();
}

/* The rectangle drawn for id, or NULL. */
static CC_RenderCommand *find_rect(CC_RenderCommandArray cmds, const char *id) {
  uint32_t want = CC_SID(CC_StrIntern(id)).id;
  for (int32_t i = 0; i < cmds.length; ++i) {
    CC_RenderCommand *c = CC_RenderCommandArray_Get(&cmds, i);
    if (c && c->commandType == CLAY_RENDER_COMMAND_TYPE_RECTANGLE &&
        c->id == want)
      return c;
  }
  return NULL;
}

static bool same_color(CC_Color a, CC_Color b) {
  return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

static bool has_text_color(CC_RenderCommandArray cmds, CC_Color color) {
  for (int32_t i = 0; i < cmds.length; ++i) {
    CC_RenderCommand *c = CC_RenderCommandArray_Get(&cmds, i);
    if (c && c->commandType == CLAY_RENDER_COMMAND_TYPE_TEXT &&
        same_color(c->renderData.text.textColor, color))
      return true;
  }
  return false;
}

/* Press at the centre of id's box from the last layout. */
static void press_on(const char *id) {
  CC_ElementData d = CC_GetElementData(CC_SID(CC_StrIntern(id)));
  assert(d.found);
  CC_BoundingBox b = d.boundingBox;
  Clay_SetPointerState(
      (CC_Vector2){b.x + b.width / 2.0f, b.y + b.height / 2.0f}, true);
}

static void release(void) {
  Clay_PointerData p = Clay_GetPointerState();
  Clay_SetPointerState(p.position, false);
}

static void test_popup(void) {
  CC_RenderCommandArray cmds = popup_frame(false);
  CC_RenderCommand *menu = find_rect(cmds, "Menu");
  assert(menu == NULL);

  /* Goal 1: open shows it above the layout, close hides it. */
  CC_PopupOpen("Menu");
  cmds = popup_frame(false);
  menu = find_rect(cmds, "Menu");
  assert(menu != NULL);
  assert(menu->zIndex > 0);
  bool open = CC_PopupIsOpen("Menu");
  assert(open);
  CC_PopupClose();
  cmds = popup_frame(false);
  menu = find_rect(cmds, "Menu");
  assert(menu == NULL);

  /* Goal 2: the opening press does not close it. */
  Clay_SetPointerState((CC_Vector2){50, 15}, true);
  cmds = popup_frame(true);
  menu = find_rect(cmds, "Menu");
  assert(menu != NULL);
  release();
  popup_frame(false);
  open = CC_PopupIsOpen("Menu");
  assert(open);

  /* A press inside keeps it open. */
  Clay_SetPointerState((CC_Vector2){40, 60}, true);
  popup_frame(false);
  open = CC_PopupIsOpen("Menu");
  assert(open);
  release();
  popup_frame(false);

  /* A press outside closes it. */
  Clay_SetPointerState((CC_Vector2){300, 200}, true);
  cmds = popup_frame(false);
  menu = find_rect(cmds, "Menu");
  assert(menu == NULL);
  open = CC_PopupIsOpen("Menu");
  assert(!open);
  release();
  popup_frame(false);

  /* Escape closes it. */
  CC_PopupOpen("Menu");
  popup_frame(false);
  bool closed = cc__popup_key(CC_KEY_ESCAPE);
  assert(closed);
  open = CC_PopupIsOpen("Menu");
  assert(!open);
}

static void test_dropdown(void) {
  Clay_SetPointerState((CC_Vector2){390, 290}, false);
  selected = 1;
  CC_RenderCommandArray cmds = dropdown_frame();
  CC_RenderCommand *opt = find_rect(cmds, CC_IdI("Pick", 0));
  assert(opt == NULL);

  /* Goal 3: a press on the trigger opens the list. */
  press_on("Pick");
  cmds = dropdown_frame();
  assert(!picked);
  bool open = CC_PopupIsOpen("Pick.popup");
  assert(open);
  for (int i = 0; i < 4; ++i) {
    CC_ElementData d =
        CC_GetElementData(CC_SID(CC_StrIntern(CC_IdI("Pick", i))));
    assert(d.found);
  }

  /* Goal 4: keys move the highlight from the selection. */
  int h = cc__dropdown_highlight();
  assert(h == 1);
  bool done = cc__dropdown_key(CC_KEY_DOWN, 4, &selected);
  h = cc__dropdown_highlight();
  assert(!done && h == 2);
  cc__dropdown_key(CC_KEY_END, 4, &selected);
  cc__dropdown_key(CC_KEY_DOWN, 4, &selected);
  h = cc__dropdown_highlight();
  assert(h == 3);
  cc__dropdown_key(CC_KEY_HOME, 4, &selected);
  cc__dropdown_key(CC_KEY_UP, 4, &selected);
  h = cc__dropdown_highlight();
  assert(h == 0);
  cc__dropdown_key(CC_KEY_DOWN, 4, &selected);
  cc__dropdown_key(CC_KEY_DOWN, 4, &selected);
  cc__dropdown_key(CC_KEY_DOWN, 4, &selected);

  /* Goal 5: the highlighted option and the list use the custom colours. */
  release();
  cmds = dropdown_frame();
  CC_RenderCommand *trigger = find_rect(cmds, "Pick");
  assert(trigger != NULL);
  bool ok = same_color(trigger->renderData.rectangle.backgroundColor, TRIGGER);
  assert(ok);
  CC_RenderCommand *list = find_rect(cmds, "Pick.popup");
  assert(list != NULL);
  assert(list->zIndex > 0);
  ok = same_color(list->renderData.rectangle.backgroundColor, LIST);
  assert(ok);
  opt = find_rect(cmds, CC_IdI("Pick", 3));
  assert(opt != NULL);
  ok = same_color(opt->renderData.rectangle.backgroundColor, HIGHLIGHT);
  assert(ok);
  bool hl_text = has_text_color(cmds, HL_TEXT);
  assert(hl_text);

  /* Enter picks the highlight and closes. */
  done = cc__dropdown_key(CC_KEY_ENTER, 4, &selected);
  assert(done && selected == 3);
  open = CC_PopupIsOpen("Pick.popup");
  assert(!open);

  /* Goal 3: open again, press option 2. */
  dropdown_frame();
  press_on("Pick");
  dropdown_frame();
  release();
  dropdown_frame();
  press_on(CC_IdI("Pick", 2));
  dropdown_frame();
  assert(picked && selected == 2);
  open = CC_PopupIsOpen("Pick.popup");
  assert(!open);
  release();
  cmds = dropdown_frame();
  opt = find_rect(cmds, CC_IdI("Pick", 0));
  assert(opt == NULL && !picked);

  /* A press on the trigger while open closes it. */
  press_on("Pick");
  dropdown_frame();
  release();
  dropdown_frame();
  open = CC_PopupIsOpen("Pick.popup");
  assert(open);
  press_on("Pick");
  dropdown_frame();
  open = CC_PopupIsOpen("Pick.popup");
  assert(!open);
  release();
  dropdown_frame();

  /* An out of range selection and bad arguments do not crash. */
  selected = 9;
  dropdown_frame();
  bool bad = CC_Dropdown("Bad", NULL, 3, &selected, (CC_DropdownOpts){0});
  assert(!bad);
}

int main(void) {
  CC_SetViewport(400.0f, 300.0f);
  CC_SetErrorHandler(err_handler);
  CC_Init();

  test_popup();
  test_dropdown();

  assert(!saw_error && "Clay error leaked");
  CC_Shutdown();
  printf("popup ok\n");
  return 0;
}
