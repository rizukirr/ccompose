/* Headless test - text input editing and layout.
 *
 * Invariants:
 *   1. Insert, backspace and delete edit at the cursor and report changes.
 *   2. Cursor moves and deletes step over whole UTF-8 code points.
 *   3. max_len truncates on a code point boundary.
 *   4. Select-all makes the next insert or delete replace everything.
 *   5. An empty field lays out its placeholder.
 *   6. No field is focused after CC_Shutdown and CC_Init.
 * */

#include <assert.h>
#include <stdbool.h>
#include <string.h>

#include "ccompose.h"

static CC_TextEdit make(const char *s) {
  CC_TextEdit e = {0};
  CC_TextEditSet(&e, s);
  return e;
}

static bool is(const CC_TextEdit *e, const char *s) {
  return strcmp(e->text, s) == 0 && e->len == strlen(s);
}

int main(void) {
  CC_TextEdit e = make("");
  assert(CC_TextEditApply(&e, CC_EDIT_INSERT, "abc") && is(&e, "abc"));
  assert(e.cursor == 3);

  CC_TextEditApply(&e, CC_EDIT_LEFT, NULL);
  assert(CC_TextEditApply(&e, CC_EDIT_INSERT, "X") && is(&e, "abXc"));
  assert(e.cursor == 3);

  e = make("ab");
  CC_TextEditApply(&e, CC_EDIT_HOME, NULL);
  assert(!CC_TextEditApply(&e, CC_EDIT_BACKSPACE, NULL) && is(&e, "ab"));
  CC_TextEditApply(&e, CC_EDIT_END, NULL);
  assert(!CC_TextEditApply(&e, CC_EDIT_DELETE, NULL) && is(&e, "ab"));
  CC_TextEditApply(&e, CC_EDIT_HOME, NULL);
  assert(CC_TextEditApply(&e, CC_EDIT_DELETE, NULL) && is(&e, "b"));

  e = make("a\xC3\xA9"); /* a, e-acute (2 bytes) */
  assert(CC_TextEditApply(&e, CC_EDIT_BACKSPACE, NULL) && is(&e, "a"));
  e = make("a\xE2\x82\xAC"); /* a, euro (3 bytes) */
  assert(CC_TextEditApply(&e, CC_EDIT_BACKSPACE, NULL) && is(&e, "a"));
  e = make("\xE2\x82\xAC"
           "b");
  CC_TextEditApply(&e, CC_EDIT_HOME, NULL);
  assert(CC_TextEditApply(&e, CC_EDIT_DELETE, NULL) && is(&e, "b"));
  e = make("\xE2\x82\xAC");
  CC_TextEditApply(&e, CC_EDIT_LEFT, NULL);
  assert(e.cursor == 0);
  CC_TextEditApply(&e, CC_EDIT_RIGHT, NULL);
  assert(e.cursor == 3);

  e = make("");
  e.max_len = 5;
  CC_TextEditApply(&e, CC_EDIT_INSERT, "abcdefg");
  assert(is(&e, "abcde"));

  e = make("");
  e.max_len = 2;
  CC_TextEditApply(&e, CC_EDIT_INSERT, "a\xE2\x82\xAC");
  assert(is(&e, "a"));

  e = make("hello");
  CC_TextEditApply(&e, CC_EDIT_SELECT_ALL, NULL);
  assert(CC_TextEditApply(&e, CC_EDIT_INSERT, "x") && is(&e, "x"));
  e = make("hello");
  CC_TextEditApply(&e, CC_EDIT_SELECT_ALL, NULL);
  assert(CC_TextEditApply(&e, CC_EDIT_BACKSPACE, NULL) && is(&e, "") &&
         e.cursor == 0);

  e = make("");
  e.max_len = 3;
  CC_TextEditSet(&e, "abcdef");
  assert(is(&e, "abc") && e.cursor == 3);

  e = make("");
  e.max_len = 0;
  CC_TextEditSet(&e, "abcdef");
  e.max_len = 3;
  assert(!CC_TextEditApply(&e, CC_EDIT_INSERT, "0123456789") &&
         is(&e, "abcdef"));

  CC_SetViewport(400.0f, 100.0f);
  CC_Init();
  e = make("");
  CC_Begin();
  TextInput("field", &e, .placeholder = "City");
  CC_RenderCommandArray cmds = CC_End();
  bool found = false;
  for (int32_t i = 0; i < cmds.length; ++i) {
    CC_RenderCommand *c = CC_RenderCommandArray_Get(&cmds, i);
    if (c && c->commandType == CLAY_RENDER_COMMAND_TYPE_TEXT) {
      Clay_StringSlice s = c->renderData.text.stringContents;
      found = s.length == 4 && memcmp(s.chars, "City", 4) == 0;
    }
  }
  assert(found && "placeholder text command");

  assert(!CC_TextInputFocused("field"));
  CC_TextInputFocus("field");
  assert(CC_TextInputFocused("field") && !CC_TextInputFocused("other"));
  CC_TextInputBlur();
  assert(!CC_TextInputFocused("field"));

  /* A restart drops focus. The new intern table can reuse the old id's
   * address for any string, so probe a batch of ids of the same size. */
  CC_TextInputFocus("field");
  CC_Shutdown();
  CC_Init();
  assert(!CC_TextInputFocused("field"));
  for (int i = 0; i < 64; ++i)
    assert(!CC_TextInputFocused(CC_IdI("id", i)) && "focus kept after restart");
  return 0;
}
