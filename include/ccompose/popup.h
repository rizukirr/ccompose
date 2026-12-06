/* ccompose/popup.h: Popup, a floating block that closes on an outside
 * click or Escape, and Dropdown, a choice list built on it.
 * Part of ccompose, include "ccompose.h" for the whole API. */

#ifndef CCOMPOSE_POPUP_H
#define CCOMPOSE_POPUP_H

#include "ccompose/element.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Popup - a scoped block that emits its children only while that popup
 * is open. It floats above the layout, attached by default to the
 * element it is declared in, its top left on that element's bottom
 * left, at zIndex 100 and without the parent's clipping.
 *
 *     if (CC_Clicked("Menu")) CC_PopupToggle("Menu.popup");
 *     Button("Menu", ...) {
 *         Text("Menu");
 *         Popup("Menu.popup", .backgroundColor = Color(255, 255, 255, 255),
 *               .layout = {.padding = PadAll(8)}) {
 *             Text("Item");
 *         }
 *     }
 *
 * One popup is open at a time; opening one closes any other. An open
 * popup closes on a pointer press outside it, but not on the press that
 * opened it, and on Escape. Its children stack top to bottom. Set
 * .floating.attachTo to place it elsewhere, then .floating.attachPoints
 * is yours too. */
void CC_PopupOpen(const char *id);
void CC_PopupClose(void);
void CC_PopupToggle(const char *id);
bool CC_PopupIsOpen(const char *id);

/* The runtime hook the Popup macro expands into. Returns an inactive
 * scope when the popup is closed or closes this frame. */
CC_Scope CC_OpenPopup(CC_String id, CC_ElementDeclaration decl);

#define CC_POPUP_IMPL_(scope, id_string, ...)                                  \
  for (CC_Scope scope =                                                        \
           CC_OpenPopup((id_string), (CC_ElementDeclaration){__VA_ARGS__});    \
       scope.active; CC_CloseScope(&scope))

#define Popup(id_literal, ...)                                                 \
  CC_POPUP_IMPL_(CC_SCOPE_NAME_(__COUNTER__), CC__Str(id_literal), __VA_ARGS__)

/* Dropdown - shows labels[*selected] and opens a list of every label
 * below it on a press. A press on an option sets *selected, closes the
 * list and makes CC_Dropdown return true on that frame.
 *
 *     static const char *const sizes[] = {"Small", "Medium", "Large"};
 *     static int size = 0;
 *     if (Dropdown("Size", sizes, 3, &size)) apply_size(size);
 *     Dropdown("Size", sizes, 3, &size, .popupColor = COLOR_SURFACE);
 *
 * The trigger's id is id, the list is the popup CC_IdF("%s.popup", id)
 * and option i is CC_IdI(id, i), for CC_Hovered and CC_ElementDataOf.
 * The list is at least as wide as the trigger.
 *
 * While the list is open, Up and Down move the highlight, Home and End
 * jump to the ends, Enter picks the highlighted option and Escape
 * closes. The highlight starts at the current selection. There is no
 * keyboard focus, so the keyboard cannot open the list.
 *
 * Every field is optional, zero means the default noted beside it. An
 * out of range *selected shows an empty label. Presses come from Clay's
 * pointer state, so headless tests drive it with Clay_SetPointerState. */
typedef struct {
  CC_Sizing sizing;            /* Fit() width, Fixed(32) height. */
  uint16_t fontId;             /* global font. */
  uint16_t fontSize;           /* global font size. */
  uint16_t padding;            /* left and right padding. Default 10. */
  float cornerRadius;          /* trigger and list. Default 6. */
  CC_Color color;              /* trigger background. Transparent. */
  CC_Color textColor;          /* global font color. */
  CC_Color popupColor;         /* list background. White. */
  CC_Color highlightColor;     /* textColor at 15% of its alpha. */
  CC_Color highlightTextColor; /* textColor. */
} CC_DropdownOpts;

bool CC_Dropdown(const char *id, const char *const *labels, int count,
                 int *selected, CC_DropdownOpts opts);

#define Dropdown(id, labels, count, selected, ...)                             \
  CC_Dropdown((id), (labels), (count), (selected),                             \
              (CC_DropdownOpts){__VA_ARGS__})

#ifdef __cplusplus
}
#endif

#endif /* CCOMPOSE_POPUP_H */
