/* Touches the lifecycle, a container, text, a button and an image so the
 * linker has to resolve ccompose, the bundled raylib and the system
 * libraries raylib needs. Linking is the check; CI never runs it. */
#include "ccompose.h"

int main(void) {
  CC_SetWindow(320, 240, "sdk consumer");
  CC_Init();
  Texture2D tex = CC_LoadImage("missing.png");
  while (CC_Running()) {
    CC_Begin();
    Column("Root", .layout = {.sizing = {Grow(), Grow()}}) {
      Text("ccompose SDK", .fontSize = 20);
      Button("Quit", .layout = {.padding = PadAll(8)}) { Text("Quit"); }
      Image("Tex", ImgFit(&tex), .layout = {.sizing = {Fixed(32), Fixed(32)}});
    }
    CC_End();
    if (CC_Clicked("Quit"))
      break;
  }
  CC_UnloadImage(tex);
  CC_Shutdown();
  return 0;
}
