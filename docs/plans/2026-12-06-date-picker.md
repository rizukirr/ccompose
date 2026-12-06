# date picker: Implementation Plan

**Spec:** docs/specs/2026-12-06-date-picker-design.md
**Goal:** Add `DatePicker`, a calendar on the dropdown's popup, with a headless test.
**Architecture:** `CC_Date`, `CC_DatePickerOpts`, `CC_DatePicker` and the `DatePicker` macro go in `include/ccompose/popup.h`, the code in `src/popup.c` beside `CC_Dropdown`, sharing its one popup slot. One static highlight date holds the shown month. Keys go through an internal `cc__datepicker_key` that the test calls directly.

## Global constraints
- No new dependency.
- Public API `CC_*`, internal `cc__*`, 2 space indent, clang-format and cppcheck clean (no function call inside `assert`).
- One popup open at a time, sharing the dropdown's slot, reset by `CC_Shutdown`.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

### Task 1: date picker and its headless test → verify: `cmake -S . -B build-t14 -DCCOMPOSE_BACKEND_RAYLIB=OFF && cmake --build build-t14 && ctest --test-dir build-t14 --output-on-failure` exits 0, `cmake -S . -B build-t14r && cmake --build build-t14r` exits 0, and `clang-format --dry-run --Werror include/ccompose/popup.h src/popup.c src/internal.h tests/date_picker_test.c` exits 0

**Blocked by:** none

**Files:**
- Modify: `include/ccompose/popup.h` (first comment line, and the new block before the closing `#ifdef __cplusplus`)
- Modify: `src/popup.c` (first comment line, `cc__popup_reset`, and the new block at the end of the file)
- Modify: `src/internal.h` (after `int cc__dropdown_highlight(void);`)
- Create: `tests/date_picker_test.c`
- Modify: `CMakeLists.txt` (after `ccompose_add_test(ccompose_popup_test         tests/popup_test.c)`)

- [ ] Step 1: In `include/ccompose/popup.h`, change the first comment line to `/* ccompose/popup.h: Popup, a floating block that closes on an outside` / ` * click or Escape, and Dropdown and DatePicker built on it.` and add before `#ifdef __cplusplus` / `}`:

```c
/* A calendar date. month is 1 to 12, day is 1 to the month's length. */
typedef struct {
  int year;
  int month;
  int day;
} CC_Date;

/* DatePicker - shows *date as YYYY-MM-DD and opens a calendar of its
 * month below it on a press. A press on a day sets *date, closes the
 * calendar and makes CC_DatePicker return true on that frame.
 *
 *     static CC_Date due = {2026, 12, 6};
 *     if (DatePicker("Due", &due)) save_due(due);
 *     DatePicker("Due", &due, .popupColor = COLOR_SURFACE, .cellSize = 28);
 *
 * The calendar is the popup CC_IdF("%s.popup", id). Its header holds
 * the buttons CC_IdF("%s.prev", id) and CC_IdF("%s.next", id), which
 * show the month before and after without changing *date. Day d is
 * CC_IdI(id, d) and weekday w, 0 for Sunday, is
 * CC_IdI(CC_IdF("%s.wd", id), w). Weeks start on Sunday, and month and
 * weekday names are English.
 *
 * While the calendar is open, Left and Right move the highlight a day,
 * Up and Down a week, Page Up and Page Down a month, and Enter picks
 * the highlighted day. Escape closes. The highlight starts at *date.
 * There is no keyboard focus, so the keyboard cannot open the calendar.
 *
 * Every field is optional, zero means the default noted beside it. An
 * invalid *date opens the calendar on the nearest valid date. Presses
 * come from Clay's pointer state, so headless tests drive it with
 * Clay_SetPointerState. */
typedef struct {
  CC_Sizing sizing;            /* trigger: Fit() width, Fixed(32) height. */
  uint16_t fontId;             /* global font. */
  uint16_t fontSize;           /* global font size. */
  uint16_t padding;            /* trigger left and right padding. 10. */
  uint16_t cellSize;           /* side of a day cell. Default 32. */
  float cornerRadius;          /* trigger, calendar and cells. Default 6. */
  CC_Color color;              /* trigger background. Transparent. */
  CC_Color textColor;          /* global font color. */
  CC_Color popupColor;         /* calendar background. White. */
  CC_Color highlightColor;     /* textColor at 15% of its alpha. */
  CC_Color highlightTextColor; /* textColor. */
  CC_Color selectedColor;      /* textColor at 35% of its alpha. */
  CC_Color selectedTextColor;  /* textColor. */
} CC_DatePickerOpts;

bool CC_DatePicker(const char *id, CC_Date *date, CC_DatePickerOpts opts);

#define DatePicker(id, date, ...)                                              \
  CC_DatePicker((id), (date), (CC_DatePickerOpts){__VA_ARGS__})
```

- [ ] Step 2: In `src/internal.h`, after `int cc__dropdown_highlight(void);`, add:

```c
/* Left and Right move the date picker highlight a day, Up and Down a
 * week, Page Up and Page Down a month with the day clamped to the
 * month's length. Enter sets *date to it, closes the popup and returns
 * true. */
bool cc__datepicker_key(CC_Key key, CC_Date *date);
CC_Date cc__datepicker_highlight(void);
```

- [ ] Step 3: In `src/popup.c`, change the first line to `/* popup.c: Popup scope and the Dropdown and DatePicker built on it. */`. Add the line `static CC_Date cc__date_highlight = {0};` after `static int cc__popup_highlight = 0;` and add `cc__date_highlight = (CC_Date){0};` to `cc__popup_reset`. Append at the end of the file:

```c
/* ---------- DatePicker ---------- */

static const char *const cc__month_names[] = {
    "January", "February", "March",     "April",   "May",      "June",
    "July",    "August",   "September", "October", "November", "December"};
static const char *const cc__weekday_names[] = {"Su", "Mo", "Tu", "We",
                                                "Th", "Fr", "Sa"};

static int cc__days_in_month(int year, int month) {
  static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  return month == 2 && leap ? 29 : days[cc__clamp(month, 1, 12) - 1];
}

/* 0 for Sunday, by Sakamoto's method. */
static int cc__weekday(int year, int month, int day) {
  static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (month < 3)
    year -= 1;
  int w = (year + year / 4 - year / 100 + year / 400 + t[month - 1] + day) % 7;
  return w < 0 ? w + 7 : w;
}

static CC_Date cc__date_clamp(CC_Date d) {
  d.month = cc__clamp(d.month, 1, 12);
  d.day = cc__clamp(d.day, 1, cc__days_in_month(d.year, d.month));
  return d;
}

static CC_Date cc__date_add_days(CC_Date d, int n) {
  d.day += n;
  while (d.day < 1) {
    if (--d.month < 1) {
      d.month = 12;
      d.year--;
    }
    d.day += cc__days_in_month(d.year, d.month);
  }
  while (d.day > cc__days_in_month(d.year, d.month)) {
    d.day -= cc__days_in_month(d.year, d.month);
    if (++d.month > 12) {
      d.month = 1;
      d.year++;
    }
  }
  return d;
}

static CC_Date cc__date_add_months(CC_Date d, int n) {
  d.month += n;
  while (d.month < 1) {
    d.month += 12;
    d.year--;
  }
  while (d.month > 12) {
    d.month -= 12;
    d.year++;
  }
  return cc__date_clamp(d);
}

CC_Date cc__datepicker_highlight(void) { return cc__date_highlight; }

bool cc__datepicker_key(CC_Key key, CC_Date *date) {
  if (date == NULL)
    return false;
  CC_Date h = cc__date_highlight;
  switch (key) {
  case CC_KEY_LEFT:
    h = cc__date_add_days(h, -1);
    break;
  case CC_KEY_RIGHT:
    h = cc__date_add_days(h, 1);
    break;
  case CC_KEY_UP:
    h = cc__date_add_days(h, -7);
    break;
  case CC_KEY_DOWN:
    h = cc__date_add_days(h, 7);
    break;
  case CC_KEY_PAGE_UP:
    h = cc__date_add_months(h, -1);
    break;
  case CC_KEY_PAGE_DOWN:
    h = cc__date_add_months(h, 1);
    break;
  case CC_KEY_ENTER:
    *date = h;
    CC_PopupClose();
    return true;
  default:
    break;
  }
  cc__date_highlight = h;
  return false;
}

/* A fixed cell holding centred text, for the header, weekdays and days. */
static void cc__date_cell(CC_String id, const char *label, float side,
                          float radius, CC_Color bg, CC_TextElementConfig cfg) {
  CC_Scope cell = CC_OpenElement(
      id, CC_LEFT_TO_RIGHT,
      (CC_ElementDeclaration){
          .layout = {.sizing = {Fixed(side), Fixed(side)},
                     .childAlignment = {.x = CC_ALIGN_X_CENTER,
                                        .y = CC_ALIGN_Y_CENTER}},
          .backgroundColor = bg,
          .cornerRadius = RadiusAll(radius)});
  if (label != NULL)
    CC__Text(CC_StrIntern(label), cfg);
  CC_CloseScope(&cell);
}

bool CC_DatePicker(const char *id, CC_Date *date, CC_DatePickerOpts opts) {
  if (id == NULL || date == NULL)
    return false;
  CC_String name = CC_StrIntern(id);
  const char *popup = CC_IdF("%s.popup", id);
  CC_String prev = CC_StrIntern(CC_IdF("%s.prev", id));
  CC_String next = CC_StrIntern(CC_IdF("%s.next", id));
  bool pressed =
      Clay_GetPointerState().state == CLAY_POINTER_DATA_PRESSED_THIS_FRAME;

  if (pressed && CC_PointerOver(CC_SID(name))) {
    if (CC_PopupIsOpen(popup)) {
      CC_PopupClose();
    } else {
      CC_PopupOpen(popup);
      cc__date_highlight = cc__date_clamp(*date);
    }
  }

  CC_Color text = cc__or(opts.textColor, cc__font_global_color);
  CC_Color hl = text;
  hl.a *= 0.15f;
  hl = cc__or(opts.highlightColor, hl);
  CC_Color sel = text;
  sel.a *= 0.35f;
  sel = cc__or(opts.selectedColor, sel);
  CC_Color hl_text = cc__or(opts.highlightTextColor, text);
  CC_Color sel_text = cc__or(opts.selectedTextColor, text);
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
  float side = opts.cellSize ? (float)opts.cellSize : 32.0f;
  CC_SizingAxis height = cc__axis_or(opts.sizing.height, Fixed(32));
  /* vibekit: each date shown is interned until CC_Shutdown, bounded by
   * the dates a user visits, a fixed buffer if that ever matters. */
  const char *label =
      CC_IdF("%04d-%02d-%02d", date->year, date->month, date->day);

  bool picked = false;
  CC_Scope row =
      CC_OpenElement(name, CC_LEFT_TO_RIGHT,
                     (CC_ElementDeclaration){
                         .layout = {.sizing = {opts.sizing.width, height},
                                    .padding = {pad, pad, 0, 0},
                                    .childAlignment = {.y = CC_ALIGN_Y_CENTER}},
                         .backgroundColor = opts.color,
                         .cornerRadius = RadiusAll(radius)});
  CC__Text(CC_StrIntern(label), cfg);

  CC_Scope cal = CC_OpenPopup(
      CC_StrIntern(popup),
      (CC_ElementDeclaration){
          .layout = {.padding = {8, 8, 8, 8}},
          .backgroundColor = cc__or(opts.popupColor, Color(255, 255, 255, 255)),
          .cornerRadius = RadiusAll(radius)});
  if (cal.active) {
    if (pressed && CC_PointerOver(CC_SID(prev)))
      cc__date_highlight = cc__date_add_months(cc__date_highlight, -1);
    if (pressed && CC_PointerOver(CC_SID(next)))
      cc__date_highlight = cc__date_add_months(cc__date_highlight, 1);
    static const CC_Key keys[] = {CC_KEY_LEFT,      CC_KEY_RIGHT,
                                  CC_KEY_UP,        CC_KEY_DOWN,
                                  CC_KEY_PAGE_UP,   CC_KEY_PAGE_DOWN,
                                  CC_KEY_ENTER};
    for (size_t k = 0; k < sizeof keys / sizeof keys[0]; ++k) {
      if (CC_KeyPressed(keys[k]) && cc__datepicker_key(keys[k], date))
        picked = true;
    }
    CC_Date h = cc__date_highlight;
    int days = cc__days_in_month(h.year, h.month);
    int first = cc__weekday(h.year, h.month, 1);

    CC_Scope head = CC_OpenElement(
        CC_StrIntern(CC_IdF("%s.head", id)), CC_LEFT_TO_RIGHT,
        (CC_ElementDeclaration){
            .layout = {.sizing = {Grow(), Fit()},
                       .childAlignment = {.y = CC_ALIGN_Y_CENTER}}});
    cc__date_cell(prev, "<", side, radius, (CC_Color){0}, cfg);
    CC_Scope title = CC_OpenElement(
        CC_StrIntern(CC_IdF("%s.title", id)), CC_LEFT_TO_RIGHT,
        (CC_ElementDeclaration){
            .layout = {.sizing = {Grow(), Fixed(side)},
                       .childAlignment = {.x = CC_ALIGN_X_CENTER,
                                          .y = CC_ALIGN_Y_CENTER}}});
    CC__Text(CC_StrIntern(CC_IdF("%s %d", cc__month_names[h.month - 1],
                                 h.year)),
             cfg);
    CC_CloseScope(&title);
    cc__date_cell(next, ">", side, radius, (CC_Color){0}, cfg);
    CC_CloseScope(&head);

    CC_Scope wd_row = CC_OpenElement(CC_StrIntern(CC_IdF("%s.wdrow", id)),
                                     CC_LEFT_TO_RIGHT,
                                     (CC_ElementDeclaration){0});
    for (int w = 0; w < 7; ++w)
      cc__date_cell(CC_StrIntern(CC_IdI(CC_IdF("%s.wd", id), w)),
                    cc__weekday_names[w], side, radius, (CC_Color){0}, cfg);
    CC_CloseScope(&wd_row);

    for (int r = 0; r < 6; ++r) {
      CC_Scope week =
          CC_OpenElement(CC_StrIntern(CC_IdI(CC_IdF("%s.week", id), r)),
                         CC_LEFT_TO_RIGHT, (CC_ElementDeclaration){0});
      for (int c = 0; c < 7; ++c) {
        int slot = r * 7 + c;
        int d = slot - first + 1;
        if (d < 1 || d > days) {
          cc__date_cell(CC_StrIntern(CC_IdI(CC_IdF("%s.blank", id), slot)),
                        NULL, side, radius, (CC_Color){0}, cfg);
          continue;
        }
        CC_String day = CC_StrIntern(CC_IdI(id, d));
        if (pressed && !picked && CC_PointerOver(CC_SID(day))) {
          *date = (CC_Date){h.year, h.month, d};
          CC_PopupClose();
          picked = true;
        }
        bool is_sel =
            date->year == h.year && date->month == h.month && date->day == d;
        bool is_hl = d == h.day;
        CC_TextElementConfig day_cfg = cfg;
        day_cfg.textColor = is_sel ? sel_text : (is_hl ? hl_text : text);
        cc__date_cell(day, CC_IdF("%d", d), side, radius,
                      is_sel ? sel : (is_hl ? hl : (CC_Color){0}), day_cfg);
      }
      CC_CloseScope(&week);
    }
    CC_CloseScope(&cal);
  }
  CC_CloseScope(&row);
  return picked;
}
```

- [ ] Step 4: Create `tests/date_picker_test.c`:

```c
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
    picked = DatePicker("Day", &date, .color = TRIGGER, .popupColor = POPUP,
                        .highlightColor = HIGHLIGHT,
                        .highlightTextColor = HL_TEXT,
                        .selectedColor = SELECTED,
                        .selectedTextColor = SEL_TEXT);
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
```

- [ ] Step 5: In `CMakeLists.txt`, after `    ccompose_add_test(ccompose_popup_test         tests/popup_test.c)`, add `    ccompose_add_test(ccompose_date_picker_test   tests/date_picker_test.c)`.
- [ ] Step 6: Run `clang-format -i include/ccompose/popup.h src/popup.c src/internal.h tests/date_picker_test.c`.
- [ ] Step 7: Run the verify clause.
- [ ] Step 8: Commit.
