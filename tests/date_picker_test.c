/* Headless test - DatePicker.
 *
 * Invariants:
 *   1. A press on the trigger opens the calendar of the date's month,
 *      with one cell per day and day 1 under its weekday.
 *   2. A press on a day sets the date, returns true and closes it.
 *   3. Prev and next page months across years without changing the
 *      date.
 *   4. Arrow and page keys move a highlight across months and years,
 *      Enter picks it.
 *   5. Custom colours reach the render commands, the selected and the
 *      highlighted day are marked.
 *   6. An invalid date and NULL arguments do not crash.
 * */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>

#include "../src/internal.h"

static const CC_Color TRIGGER = {200, 10, 10, 255};
static const CC_Color POPUP = {10, 200, 10, 255};
static const CC_Color HIGHLIGHT = {10, 10, 200, 255};
static const CC_Color HL_TEXT = {250, 250, 0, 255};
static const CC_Color SELECTED = {120, 0, 120, 255};
static const CC_Color SEL_TEXT = {0, 250, 250, 255};

static bool saw_error = false;

static void err_handler(CC_ErrorData err) {
  saw_error = true;
  fprintf(stderr, "clay error: %.*s\n", (int)err.errorText.length,
          err.errorText.chars);
}

static CC_Date date;
static bool picked = false;

static CC_RenderCommandArray frame(void) {
  CC_Begin();
  Row("Root", .layout = {.sizing = {Grow(), Grow()}}) {
    picked =
        DatePicker("Day", &date, .color = TRIGGER, .popupColor = POPUP,
                   .highlightColor = HIGHLIGHT, .highlightTextColor = HL_TEXT,
                   .selectedColor = SELECTED, .selectedTextColor = SEL_TEXT);
  }
  return CC_End();
}

static CC_ElementData data(const char *id) {
  return CC_GetElementData(CC_SID(CC_StrIntern(id)));
}

static bool found(const char *id) { return data(id).found; }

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

static bool same_date(CC_Date a, int y, int m, int d) {
  return a.year == y && a.month == m && a.day == d;
}

/* Press at the centre of id's box from the last layout. */
static void press_on(const char *id) {
  CC_ElementData d = data(id);
  assert(d.found);
  CC_BoundingBox b = d.boundingBox;
  Clay_SetPointerState(
      (CC_Vector2){b.x + b.width / 2.0f, b.y + b.height / 2.0f}, true);
}

static void release(void) {
  Clay_PointerData p = Clay_GetPointerState();
  Clay_SetPointerState(p.position, false);
}

/* Press and release id, one frame each. */
static void click(const char *id) {
  press_on(id);
  frame();
  release();
  frame();
}

static void test_calendar(void) {
  Clay_SetPointerState((CC_Vector2){590, 490}, false);
  date = (CC_Date){2026, 12, 6};
  frame();
  bool ok = found(CC_IdI("Day", 1));
  assert(!ok);

  /* Goal 1: December 2026 has 31 days and starts on a Tuesday. */
  click("Day");
  ok = CC_PopupIsOpen("Day.popup");
  assert(ok);
  for (int d = 1; d <= 31; ++d) {
    ok = found(CC_IdI("Day", d));
    assert(ok);
  }
  ok = found(CC_IdI("Day", 32));
  assert(!ok);
  CC_ElementData first = data(CC_IdI("Day", 1));
  CC_ElementData tue = data(CC_IdI("Day.wd", 2));
  assert(tue.found);
  assert(first.boundingBox.x == tue.boundingBox.x);
  assert(first.boundingBox.y > tue.boundingBox.y);

  /* Goal 5: colours on the trigger, popup, selected and highlighted day. */
  bool moved = cc__datepicker_key(CC_KEY_RIGHT, &date);
  assert(!moved);
  CC_RenderCommandArray cmds = frame();
  CC_RenderCommand *r = find_rect(cmds, "Day");
  assert(r != NULL);
  ok = same_color(r->renderData.rectangle.backgroundColor, TRIGGER);
  assert(ok);
  r = find_rect(cmds, "Day.popup");
  assert(r != NULL);
  assert(r->zIndex > 0);
  ok = same_color(r->renderData.rectangle.backgroundColor, POPUP);
  assert(ok);
  r = find_rect(cmds, CC_IdI("Day", 6));
  assert(r != NULL);
  ok = same_color(r->renderData.rectangle.backgroundColor, SELECTED);
  assert(ok);
  r = find_rect(cmds, CC_IdI("Day", 7));
  assert(r != NULL);
  ok = same_color(r->renderData.rectangle.backgroundColor, HIGHLIGHT);
  assert(ok);
  ok = has_text_color(cmds, HL_TEXT);
  assert(ok);
  ok = has_text_color(cmds, SEL_TEXT);
  assert(ok);

  /* Goal 2: a press on day 15 picks it and closes. */
  press_on(CC_IdI("Day", 15));
  frame();
  assert(picked);
  ok = same_date(date, 2026, 12, 15);
  assert(ok);
  ok = CC_PopupIsOpen("Day.popup");
  assert(!ok);
  release();
  frame();
  assert(!picked);
}

static void test_paging(void) {
  /* Goal 3: next shows January 2027 and leaves the date alone. */
  click("Day");
  click("Day.next");
  bool ok = CC_PopupIsOpen("Day.popup");
  assert(ok);
  CC_Date h = cc__datepicker_highlight();
  ok = h.year == 2027 && h.month == 1;
  assert(ok);
  ok = same_date(date, 2026, 12, 15);
  assert(ok);
  ok = found(CC_IdI("Day", 31));
  assert(ok);

  /* Another next shows February 2027, 28 days. */
  click("Day.next");
  ok = found(CC_IdI("Day", 28)) && !found(CC_IdI("Day", 29));
  assert(ok);

  /* Prev twice goes back across the year to December 2026. */
  click("Day.prev");
  click("Day.prev");
  h = cc__datepicker_highlight();
  ok = h.year == 2026 && h.month == 12;
  assert(ok);

  /* Next then a day picks a January 2027 date. */
  click("Day.next");
  press_on(CC_IdI("Day", 20));
  frame();
  assert(picked);
  ok = same_date(date, 2027, 1, 20);
  assert(ok);
  release();
  frame();
}

static void test_keys(void) {
  /* Goal 4: keys move across months and years from 2026-01-31. */
  date = (CC_Date){2026, 1, 31};
  click("Day");
  CC_Date h = cc__datepicker_highlight();
  bool ok = same_date(h, 2026, 1, 31);
  assert(ok);
  cc__datepicker_key(CC_KEY_PAGE_DOWN, &date);
  h = cc__datepicker_highlight();
  ok = same_date(h, 2026, 2, 28);
  assert(ok);
  cc__datepicker_key(CC_KEY_RIGHT, &date);
  h = cc__datepicker_highlight();
  ok = same_date(h, 2026, 3, 1);
  assert(ok);
  cc__datepicker_key(CC_KEY_LEFT, &date);
  h = cc__datepicker_highlight();
  ok = same_date(h, 2026, 2, 28);
  assert(ok);
  for (int i = 0; i < 10; ++i)
    cc__datepicker_key(CC_KEY_PAGE_DOWN, &date);
  h = cc__datepicker_highlight();
  ok = same_date(h, 2026, 12, 28);
  assert(ok);
  cc__datepicker_key(CC_KEY_DOWN, &date);
  h = cc__datepicker_highlight();
  ok = same_date(h, 2027, 1, 4);
  assert(ok);
  cc__datepicker_key(CC_KEY_UP, &date);
  cc__datepicker_key(CC_KEY_PAGE_UP, &date);
  h = cc__datepicker_highlight();
  ok = same_date(h, 2026, 11, 28);
  assert(ok);
  frame();

  /* Enter picks the highlight and closes. */
  bool done = cc__datepicker_key(CC_KEY_ENTER, &date);
  assert(done);
  ok = same_date(date, 2026, 11, 28);
  assert(ok);
  ok = CC_PopupIsOpen("Day.popup");
  assert(!ok);
  frame();
}

static void test_invalid(void) {
  /* Goal 6: an invalid date opens on the nearest valid one. */
  date = (CC_Date){2026, 13, 40};
  frame();
  click("Day");
  CC_Date h = cc__datepicker_highlight();
  bool ok = same_date(h, 2026, 12, 31);
  assert(ok);
  ok = found(CC_IdI("Day", 31));
  assert(ok);
  CC_PopupClose();
  frame();

  bool bad = CC_DatePicker("Bad", NULL, (CC_DatePickerOpts){0});
  assert(!bad);
  bad = CC_DatePicker(NULL, &date, (CC_DatePickerOpts){0});
  assert(!bad);
}

int main(void) {
  CC_SetViewport(600.0f, 500.0f);
  CC_SetErrorHandler(err_handler);
  CC_Init();

  test_calendar();
  test_paging();
  test_keys();
  test_invalid();

  assert(!saw_error && "Clay error leaked");
  CC_Shutdown();
  printf("date picker ok\n");
  return 0;
}
