/* Step 1 of tutorial.md. */
#include "im.h"

static void frame(ui *u, void *data) {
    if (!im_panel(u, "dice", "Dice", 252, 0, 0, 0xff5a5a)) return;
    im_label(u, IM_BELOW, IM_FILL, UI_text, "Hello!");
}

int main(void) {
    return im_run("Dice", 576, 324, frame, NULL);
}
