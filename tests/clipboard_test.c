/* Raylib backend test - copy, cut and paste in a text field.
 *
 * It replaces the clipboard, so it runs only where the CI variable is set.
 *
 * Invariants:
 *   1. Ctrl+C and Ctrl+X do nothing while no text is selected.
 *   2. Ctrl+C copies select-all text and leaves the field unchanged.
 *   3. Ctrl+X copies select-all text, empties the field and reports a change.
 *   4. Ctrl+V puts the cut text back.
 * */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ccompose.h"

#define SKIPPED 77

static CC_TextEdit edit;

static int frame(void) {
  CC_Begin();
  int events = TextInput("field", &edit);
  CC_End();
  return events;
}

/* Press Ctrl and key for one frame. Returns that frame's events. */
static int press(int key) {
  /* raylib's own numbers for a recorded key up and key down. */
  enum { KEY_WENT_UP = 1, KEY_WENT_DOWN = 2 };
  AutomationEvent ctrl = {.type = KEY_WENT_DOWN, .params = {KEY_LEFT_CONTROL}};
  AutomationEvent down = {.type = KEY_WENT_DOWN, .params = {key}};
  PlayAutomationEvent(ctrl);
  PlayAutomationEvent(down);
  assert(IsKeyPressed(key));
  int events = frame();
  ctrl.type = down.type = KEY_WENT_UP;
  PlayAutomationEvent(ctrl);
  PlayAutomationEvent(down);
  frame();
  return events;
}

int main(void) {
  if (getenv("CI") == NULL) {
    puts("CI is not set, skipped to keep your clipboard");
    return SKIPPED;
  }
  SetTraceLogLevel(LOG_WARNING);
  CC_SetWindowFlags(FLAG_WINDOW_HIDDEN);
  CC_Init();
  CC_RequestFrames(60); /* or a slow frame leaves it waiting for input */
  CC_TextEditSet(&edit, "hello");
  CC_TextInputFocus("field");
  frame();

  SetClipboardText("before");
  int events = press(KEY_C);
  assert(!(events & CC_TEXT_INPUT_CHANGED));
  events = press(KEY_X);
  assert(!(events & CC_TEXT_INPUT_CHANGED));
  assert(strcmp(GetClipboardText(), "before") == 0);
  assert(strcmp(edit.text, "hello") == 0);

  press(KEY_A);
  events = press(KEY_C);
  assert(!(events & CC_TEXT_INPUT_CHANGED));
  assert(strcmp(GetClipboardText(), "hello") == 0);
  assert(strcmp(edit.text, "hello") == 0 && edit.all_selected);

  SetClipboardText("before");
  events = press(KEY_X);
  assert(events & CC_TEXT_INPUT_CHANGED);
  assert(strcmp(GetClipboardText(), "hello") == 0);
  assert(edit.len == 0 && edit.text[0] == '\0');

  events = press(KEY_V);
  assert(events & CC_TEXT_INPUT_CHANGED);
  assert(strcmp(edit.text, "hello") == 0);
  CC_Shutdown();
  return 0;
}
