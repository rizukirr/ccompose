/* Headless test of per-frame text storage.
 *
 * Invariants:
 *   1. Text that changes every frame holds a bounded amount of frame text and
 *      adds nothing to the intern table.
 *   2. A string of different content but equal length is measured again.
 *   3. Text in an exiting element keeps its characters until the exit ends,
 *      also when the app calls Clay_EndLayout instead of CC_End.
 *   4. Text typed into a field adds nothing to the intern table, and a
 *      recycled chunk no longer holds it.
 * */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "../src/internal.h"

static void err_handler(CC_ErrorData err) {
  fprintf(stderr, "clay error: %.*s\n", (int)err.errorText.length,
          err.errorText.chars);
  assert(!"clay error");
}

/* The text command drawing exactly s, or NULL. */
static CC_RenderCommand *text_of(CC_RenderCommandArray cmds, const char *s) {
  for (int32_t i = 0; i < cmds.length; ++i) {
    CC_RenderCommand *c = CC_RenderCommandArray_Get(&cmds, i);
    if (c && c->commandType == CLAY_RENDER_COMMAND_TYPE_TEXT) {
      Clay_StringSlice t = c->renderData.text.stringContents;
      if ((size_t)t.length == strlen(s) && memcmp(t.chars, s, strlen(s)) == 0)
        return c;
    }
  }
  return NULL;
}

/* 20 labels, each built in a buffer that is overwritten right after. */
static void labels(int frame) {
  char buf[64];
  for (int i = 0; i < 20; ++i) {
    snprintf(buf, sizeof buf, "frame %06d label %02d", frame, i);
    Text(buf);
    memset(buf, '?', sizeof buf - 1);
  }
}

static void test_bounded(void) {
  size_t interned = 0;
  for (int f = 0; f < 3600; ++f) {
    CC_Begin();
    Column("labels") { labels(f); }
    CC_RenderCommandArray cmds = CC_End();
    char want[64];
    snprintf(want, sizeof want, "frame %06d label %02d", f, 19);
    assert(text_of(cmds, want));
    assert(cc__frame_text_bytes() <= 64 * 1024);
    if (f == 9)
      interned = cc__intern_size();
  }
  assert(cc__intern_size() == interned);
}

/* A string past the chunk size that grows every frame must not pile up. */
static void test_long_strings(void) {
  static char big[20000];
  for (int f = 0; f < 500; ++f) {
    size_t n = 8000 + (size_t)f * 10;
    memset(big, 'a', n);
    big[n] = '\0';
    CC_Begin();
    Column("big") { Text(big, .wrapMode = CC_TEXT_WRAP_NONE); }
    CC_End();
    assert(cc__frame_text_bytes() <= 64 * 1024);
  }
}

/* Width is the sum of the bytes, so it depends on the content. */
static Clay_Dimensions measure_sum(Clay_StringSlice text,
                                   Clay_TextElementConfig *config, void *user) {
  (void)user;
  float width = 0;
  for (int32_t i = 0; i < text.length; ++i)
    width += (float)(unsigned char)text.chars[i];
  return (Clay_Dimensions){width, (float)config->fontSize};
}

static void test_equal_length(void) {
  Clay_SetMeasureTextFunction(measure_sum, NULL);
  for (int f = 0; f < 100; ++f) {
    char buf[5];
    memset(buf, 'A' + f % 26, 4);
    buf[4] = '\0';
    CC_Begin();
    Column("same_length") { Text(buf); }
    CC_RenderCommandArray cmds = CC_End();
    CC_RenderCommand *c = text_of(cmds, buf);
    assert(c);
    assert(c->boundingBox.width == 4.0f * (float)('A' + f % 26));
  }
}

#define EXIT_FRAMES 20
static int exit_calls = 0;

/* Headless frames have no frame time, so the exit ends after a set number of
 * handler calls. */
static bool count_handler(CC_TransitionArgs args) {
  return args.transitionState == CC_TRANSITION_STATE_EXITING &&
         ++exit_calls >= EXIT_FRAMES;
}

static CC_TransitionData same_state(CC_TransitionData data,
                                    CC_TransitionProperty properties) {
  (void)properties;
  return data;
}

static void test_exiting(bool manual_end) {
  exit_calls = 0;
  static const char *const original = "exiting text keeps its characters";
  static const char *const toggled = "a toggle label in the same subtree";
  const CC_TransitionElementConfig leave = {
      .handler = count_handler,
      .duration = 1.0f,
      .properties = CC_TRANSITION_PROPERTY_BACKGROUND_COLOR,
      .exit = {.setFinalState = same_state}};
  for (int f = 0; f < 2 * EXIT_FRAMES + 10; ++f) {
    CC_Begin();
    Column("root", .layout = {.sizing = {Grow(), Grow()}}) {
      labels(f);
      if (f < 5) {
        Column("leaving", .transition = leave) {
          Row("inner") {
            char buf[64];
            strcpy(buf, original);
            Text(buf);
            const char *const options[] = {toggled};
            int selected = 0;
            Segmented("seg", options, 1, &selected);
          }
        }
      }
    }
    CC_RenderCommandArray cmds = manual_end ? Clay_EndLayout(0.0f) : CC_End();
    bool shown = text_of(cmds, original) != NULL;
    assert(shown == (text_of(cmds, toggled) != NULL));
    /* The exit starts on frame 5, and Clay drops the element on the frame the
     * handler reports done. */
    assert(shown == (f < 5 + EXIT_FRAMES - 1) && "exiting text lost");
  }
  assert(exit_calls == EXIT_FRAMES);
}

static void test_typed_text(void) {
  CC_TextEdit edit = {0};
  char typed[201] = {0};
  const char *chars = NULL;
  size_t interned = 0;
  for (int i = 0; i <= 200; ++i) {
    if (i > 0) {
      char key[2] = {(char)('a' + i % 26), '\0'};
      typed[i - 1] = key[0];
      assert(CC_TextEditApply(&edit, CC_EDIT_INSERT, key));
    }
    CC_Begin();
    TextInput("secret", &edit);
    CC_RenderCommandArray cmds = CC_End();
    if (i == 0)
      interned = cc__intern_size();
    else {
      CC_RenderCommand *c = text_of(cmds, typed);
      assert(c);
      chars = c->renderData.text.stringContents.chars;
    }
  }
  assert(cc__intern_size() == interned);
  assert(chars != NULL);

  /* The first CC_Begin keeps the set holding chars readable and the second
   * recycles it. Nothing is drawn, so the chunk is held and unwritten. */
  CC_Begin();
  CC_End();
  assert(memcmp(chars, typed, 200) == 0);
  CC_Begin();
  CC_End();
  for (int i = 0; i < 200; ++i)
    assert(chars[i] == '\0');
}

int main(void) {
  CC_SetViewport(800.0f, 2000.0f);
  CC_SetErrorHandler(err_handler);
  CC_Init();
  test_bounded();
  test_typed_text();
  test_exiting(false);
  test_exiting(true);
  test_long_strings();
  test_equal_length();

  CC_Shutdown();
  assert(cc__frame_text_bytes() == 0);
  return 0;
}
